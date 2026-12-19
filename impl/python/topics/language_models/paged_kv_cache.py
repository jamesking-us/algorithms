"""A paged key-value cache. The cache memory is cut into fixed-size pages; each request keeps a block table
that maps its token positions, a page at a time, to whichever physical pages it was given, and free pages wait
in a free list. A request takes a new page only when its last one is full, so it wastes less than a page,
where a contiguous reservation sized for the longest possible text wastes the rest of that reservation.
Requests that start with the same tokens share the pages of that prefix: a page counts its users, and a
request that wants to write into a shared page first copies it (copy on write). When no page is free, the
request admitted last is evicted: its pages are freed and it waits to be computed again.

The tokens are words from the input and the replies are scripted: the memory management is the real
mechanism, there is no model."""

from algoviz import TracedGrid, TracedPlot, TracedQueue, Tracer


class Request:
    def __init__(self, spec: dict, row: int) -> None:
        self.name: str = spec["name"]
        self.arrive: int = spec["arrive"]
        self.prompt: list[str] = spec["prompt"].split()
        self.reply: list[str] = spec["reply"].split()
        self.row = row  # its row in the block tables
        self.tokens: list[str] = []  # the tokens whose keys and values are in the cache
        self.written = 0  # how many reply tokens it has produced, kept across an eviction
        self.blocks: list[int] = []  # the block table: the physical page of each logical page
        self.told_to_wait = False  # whether a note already said it is waiting for pages


class PagedCache:
    """Pages of `page_size` slots, a reference count per page, a free list and a block table per request."""

    def __init__(self, t: Tracer, page_count: int, page_size: int, names: list[str], max_pages: int) -> None:
        self.t = t
        self.page_size = page_size
        self.pages = t.table("pages", [f"page {p}" for p in range(page_count)],
                             [str(s + 1) for s in range(page_size)] + ["refs", "used by"])
        self.blocks = t.table("block tables", names, [f"{b * page_size + 1}-{b * page_size + page_size}"
                                                      for b in range(max_pages)])
        self.free: TracedQueue = t.queue("free pages")
        self.refs = [0] * page_count
        self.users: list[list[str]] = [[] for _ in range(page_count)]
        for p in range(page_count):
            self.free.push(p)
        self.refs_col = page_size
        self.users_col = page_size + 1

    def show_users(self, page: int) -> None:
        """Show how many requests use a page, and which."""
        self.pages.set(page, self.refs_col, self.refs[page])
        self.pages.mark(page, self.refs_col, "visited" if self.refs[page] > 1 else "idle")
        if self.users[page]:
            self.pages.set_text(page, self.users_col, ",".join(self.users[page]))
        else:
            self.pages.clear(page, self.users_col)

    def take(self, request: Request) -> int:
        """A page from the front of the free list, now used by `request` alone."""
        page = self.free.pop()
        self.refs[page] = 1
        self.users[page] = [request.name]
        self.show_users(page)
        return page

    def share(self, request: Request, page: int) -> None:
        """One more user for a page that holds the same tokens the request starts with."""
        self.refs[page] += 1
        self.users[page].append(request.name)
        self.show_users(page)
        request.blocks.append(page)
        self.blocks.set(request.row, len(request.blocks) - 1, page)
        self.blocks.mark(request.row, len(request.blocks) - 1, "visited")

    def drop(self, request: Request, page: int) -> None:
        """The request stops using a page; a page nobody uses goes back on the free list, emptied."""
        self.refs[page] -= 1
        self.users[page].remove(request.name)
        if self.refs[page] == 0:
            for s in range(self.page_size):
                self.pages.clear(page, s)
            self.free.push(page)
        self.show_users(page)

    def needs_page(self, request: Request) -> bool:
        """Whether writing the request's next token needs a free page: a new one, or a private copy."""
        position = len(request.tokens)
        return position % self.page_size == 0 or self.refs[request.blocks[position // self.page_size]] > 1

    def append(self, request: Request, token: str) -> None:
        """Write one token's keys and values. The caller makes sure a page is free if one is needed."""
        position = len(request.tokens)
        block, slot = position // self.page_size, position % self.page_size
        if slot == 0:
            page = self.take(request)
            request.blocks.append(page)
            self.blocks.set(request.row, block, page)
        elif self.refs[request.blocks[block]] > 1:
            shared = request.blocks[block]
            page = self.take(request)
            for s in range(slot):
                self.pages.set_text(page, s, request.tokens[block * self.page_size + s])
            self.t.note(f"Copy on write: {request.name} is about to write into page {shared}, which "
                        f"{self.refs[shared] - 1} other request(s) also use, so it copies the page to page {page} first")
            self.drop(request, shared)
            request.blocks[block] = page
            self.blocks.set(request.row, block, page)
            self.blocks.mark(request.row, block, "idle")
        page = request.blocks[block]
        request.tokens.append(token)
        self.pages.set_text(page, slot, token)

    def release(self, request: Request) -> None:
        """Give back every page of a request that finished or was evicted."""
        for block in range(len(request.blocks)):
            self.drop(request, request.blocks[block])
            self.blocks.clear(request.row, block)
            self.blocks.mark(request.row, block, "idle")
        request.blocks = []
        request.tokens = []


def common_prefix(a: list[str], b: list[str]) -> int:
    """How many tokens two token lists start with in common."""
    n = 0
    while n < len(a) and n < len(b) and a[n] == b[n]:
        n += 1
    return n


class Server:
    """Admits waiting requests while there are pages for them, then lets every running request write one token."""

    def __init__(self, t: Tracer, cache: PagedCache, chart: TracedPlot, max_length: int, requests: list[Request]) -> None:
        self.t = t
        self.requests = requests
        self.cache = cache
        self.chart = chart
        self.max_length = max_length
        self.waiting = t.symbol_queue("waiting")
        self.running: list[Request] = []  # in the order they were admitted
        self.peak_paged = 0
        self.peak_contiguous = 0

    def find(self, name: str) -> Request:
        """The request with this name."""
        for request in self.requests:
            if request.name == name:
                return request
        raise KeyError(name)

    def text_of(self, request: Request) -> list[str]:
        """Everything the request's cache must hold: its prompt and the reply tokens written so far."""
        return request.prompt + request.reply[: request.written]

    def plan(self, request: Request) -> tuple[Request | None, int, int]:
        """The running request it can share pages with, how many of that request's pages it shares, and how
        many free pages its admission takes. Only whole pages of a common prefix are shared, or a last page
        that holds nothing but common prefix."""
        text = self.text_of(request)
        size = self.cache.page_size
        donor, shared, common = None, 0, 0
        for other in self.running:
            n = common_prefix(text, other.tokens)
            pages = n // size
            if n % size != 0 and n == len(other.tokens):
                pages += 1
            if pages > shared:
                donor, shared, common = other, pages, n
        needed = (len(text) + size - 1) // size - shared
        if shared > 0 and common % size != 0 and len(text) > common:
            needed += 1  # the shared last page will have to be copied before the rest of the prompt is written
        return donor, shared, needed

    def admit(self) -> None:
        """Admit waiting requests in order while the free list holds the pages they need."""
        while not self.waiting.empty():
            request = self.find(self.waiting.front())
            donor, shared, needed = self.plan(request)
            if needed > self.cache.free.size():
                if not request.told_to_wait:
                    self.t.note(f"{request.name} waits: it needs {needed} free page(s) and {self.cache.free.size()} are free")
                    request.told_to_wait = True
                return
            request.told_to_wait = False
            self.waiting.pop()
            text = self.text_of(request)
            for block in range(shared):
                self.cache.share(request, donor.blocks[block])
            if shared > 0:
                start = min(shared * self.cache.page_size, len(donor.tokens))
                request.tokens = text[:start]
                self.t.note(f"{request.name} starts with the same {start} tokens as {donor.name}: it shares "
                            f"{shared} page(s) instead of computing them again")
            for token in text[len(request.tokens):]:
                self.cache.append(request, token)
            self.running.append(request)

    def evict(self, request: Request) -> bool:
        """Free pages for `request` by evicting the request admitted last. Returns whether that was `request` itself."""
        victim = self.running.pop()
        self.t.note(f"No page is free: {victim.name}, admitted last, is evicted; its pages are freed and it "
                    "waits to be computed again")
        self.cache.release(victim)
        self.waiting.push(victim.name)
        return victim is request

    def decode(self) -> None:
        """Every running request writes its next reply token; a request with its whole reply finishes."""
        for request in list(self.running):
            if request not in self.running:
                continue  # evicted earlier in this step
            evicted = False
            while not evicted and self.cache.needs_page(request) and self.cache.free.empty():
                evicted = self.evict(request)
            if evicted:
                continue
            self.cache.append(request, request.reply[request.written])
            request.written += 1
            if request.written == len(request.reply):
                length = len(request.tokens)
                pages = len(request.blocks)
                self.t.note(f"{request.name} is done: {length} tokens in {pages} page(s), "
                            f"{pages * self.cache.page_size - length} slot(s) unused. A contiguous reservation of "
                            f"{self.max_length} would leave {self.max_length - length} unused")
                self.running.remove(request)
                self.cache.release(request)

    def measure(self, step: int) -> None:
        tokens = 0
        for request in self.running:
            tokens += len(request.tokens)
        paged = (len(self.cache.refs) - self.cache.free.size()) * self.cache.page_size
        contiguous = len(self.running) * self.max_length
        self.chart.add("tokens", step, tokens)
        self.chart.add("paged", step, paged)
        self.chart.add("contiguous", step, contiguous)
        self.peak_paged = max(self.peak_paged, paged)
        self.peak_contiguous = max(self.peak_contiguous, contiguous)

    def serve(self) -> None:
        requests = self.requests
        finished_all = False
        step = 0
        while not finished_all:
            self.t.set("step", step)
            for request in requests:
                if request.arrive == step:
                    self.waiting.push(request.name)
            self.admit()
            self.decode()
            self.measure(step)
            step += 1
            finished_all = True
            for request in requests:
                if request.written < len(request.reply):
                    finished_all = False


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Shared page")
    page_size: int = input["page_size"]
    page_count: int = input["pages"]
    max_length: int = input["max_length"]
    specs = input["requests"]
    names = [spec["name"] for spec in specs]
    requests = [Request(specs[i], i) for i in range(len(specs))]
    max_pages = (max_length + page_size - 1) // page_size
    cache = PagedCache(t, page_count, page_size, names, max_pages)
    chart = t.plot("memory", ["tokens", "paged", "contiguous"], "step", "slots",
                   steps=["tokens", "paged", "contiguous"])
    chart.reference("pool", page_count * page_size)
    server = Server(t, cache, chart, max_length, requests)
    server.serve()
    t.note(f"At the peak, pages held {server.peak_paged} slots; contiguous reservations of {max_length} would "
           f"have needed {server.peak_contiguous} of the {page_count * page_size} slots in the pool")
