//! A paged key-value cache. The cache memory is cut into fixed-size pages; each request keeps a block table
//! that maps its token positions, a page at a time, to whichever physical pages it was given, and free pages wait
//! in a free list. A request takes a new page only when its last one is full, so it wastes less than a page,
//! where a contiguous reservation sized for the longest possible text wastes the rest of that reservation.
//! Requests that start with the same tokens share the pages of that prefix: a page counts its users, and a
//! request that wants to write into a shared page first copies it (copy on write). When no page is free, the
//! request admitted last is evicted: its pages are freed and it waits to be computed again.
//!
//! The tokens are words from the input and the replies are scripted: the memory management is the real
//! mechanism, there is no model.

use algoviz::prelude::*;

type Words = Vec<String>;

fn words_of(text: &str) -> Words {
    text.split_whitespace().map(str::to_string).collect()
}

#[derive(Default)]
struct Request {
    name: String,
    arrive: i64,
    prompt: Words,
    reply: Words,
    row: usize,         // its row in the block tables
    tokens: Words,      // the tokens whose keys and values are in the cache
    written: usize,     // how many reply tokens it has produced, kept across an eviction
    blocks: Vec<usize>, // the block table: the physical page of each logical page
    told_to_wait: bool, // whether a note already said it is waiting for pages
}

/// Pages of `page_size` slots, a reference count per page, a free list and a block table per request.
struct PagedCache {
    t: Tracer,
    page_size: usize,
    pages: TracedGrid,
    blocks: TracedGrid,
    free: TracedQueue<usize>,
    refs: Vec<usize>,
    users: Vec<Vec<String>>,
}

impl PagedCache {
    fn new(t: &Tracer, page_count: usize, page_size: usize, names: &[String], max_pages: usize) -> PagedCache {
        let pages = t.table("pages", &Self::page_labels(page_count), &Self::page_columns(page_size));
        let blocks = t.table("block tables", names, &Self::block_columns(page_size, max_pages));
        let mut free = t.queue("free pages");
        for p in 0..page_count {
            free.push(p);
        }
        PagedCache {
            t: t.clone(),
            page_size,
            pages,
            blocks,
            free,
            refs: vec![0; page_count],
            users: vec![Vec::new(); page_count],
        }
    }

    fn page_count(&self) -> usize {
        self.refs.len()
    }

    /// Write one token's keys and values. The caller makes sure a page is free if one is needed.
    fn append(&mut self, request: &mut Request, token: &str) {
        let position = request.tokens.len();
        let block = position / self.page_size;
        let slot = position % self.page_size;
        if slot == 0 {
            let page = self.take(request);
            request.blocks.push(page);
            self.blocks.set(request.row, block, page);
        } else if self.refs[request.blocks[block]] > 1 {
            let shared = request.blocks[block];
            let page = self.take(request);
            for s in 0..slot {
                self.pages.set_text(page, s, &request.tokens[block * self.page_size + s]);
            }
            self.t.note(format!(
                "Copy on write: {} is about to write into page {shared}, which {} other request(s) also use, so it \
                 copies the page to page {page} first",
                request.name,
                self.refs[shared] - 1
            ));
            self.drop(request, shared);
            request.blocks[block] = page;
            self.blocks.set(request.row, block, page);
            self.blocks.mark(request.row, block, "idle");
        }
        let page = request.blocks[block];
        request.tokens.push(token.to_string());
        self.pages.set_text(page, slot, token);
    }

    /// One more user for a page that holds the same tokens the request starts with.
    fn share(&mut self, request: &mut Request, page: usize) {
        self.refs[page] += 1;
        self.users[page].push(request.name.clone());
        self.show_users(page);
        request.blocks.push(page);
        let block = request.blocks.len() - 1;
        self.blocks.set(request.row, block, page);
        self.blocks.mark(request.row, block, "visited");
    }

    /// Whether writing the request's next token needs a free page: a new one, or a private copy.
    fn needs_page(&self, request: &Request) -> bool {
        let position = request.tokens.len();
        if position.is_multiple_of(self.page_size) {
            return true;
        }
        self.refs[request.blocks[position / self.page_size]] > 1
    }

    /// Give back every page of a request that finished or was evicted.
    fn release(&mut self, request: &mut Request) {
        for block in 0..request.blocks.len() {
            self.drop(request, request.blocks[block]);
            self.blocks.clear(request.row, block);
            self.blocks.mark(request.row, block, "idle");
        }
        request.blocks.clear();
        request.tokens.clear();
    }

    fn page_labels(page_count: usize) -> Vec<String> {
        (0..page_count).map(|p| format!("page {p}")).collect()
    }

    fn page_columns(page_size: usize) -> Vec<String> {
        let mut columns: Vec<String> = (0..page_size).map(|s| (s + 1).to_string()).collect();
        columns.push("refs".to_string());
        columns.push("used by".to_string());
        columns
    }

    fn block_columns(page_size: usize, max_pages: usize) -> Vec<String> {
        (0..max_pages).map(|b| format!("{}-{}", b * page_size + 1, b * page_size + page_size)).collect()
    }

    /// Show how many requests use a page, and which.
    fn show_users(&mut self, page: usize) {
        let refs = self.refs[page];
        self.pages.set(page, self.page_size, refs);
        self.pages.mark(page, self.page_size, if refs > 1 { "visited" } else { "idle" });
        let users = &self.users[page];
        if !users.is_empty() {
            let text = users.join(",");
            self.pages.set_text(page, self.page_size + 1, &text);
        } else {
            self.pages.clear(page, self.page_size + 1);
        }
    }

    /// A page from the front of the free list, now used by `request` alone.
    fn take(&mut self, request: &Request) -> usize {
        let page = self.free.pop();
        self.refs[page] = 1;
        self.users[page] = vec![request.name.clone()];
        self.show_users(page);
        page
    }

    /// The request stops using a page; a page nobody uses goes back on the free list, emptied.
    fn drop(&mut self, request: &Request, page: usize) {
        self.refs[page] -= 1;
        let users = &mut self.users[page];
        let at = users.iter().position(|u| *u == request.name).expect("not a user of the page");
        users.remove(at);
        if self.refs[page] == 0 {
            for s in 0..self.page_size {
                self.pages.clear(page, s);
            }
            self.free.push(page);
        }
        self.show_users(page);
    }
}

/// How many tokens two token lists start with in common.
fn common_prefix(a: &[String], b: &[String]) -> usize {
    let mut n = 0;
    while n < a.len() && n < b.len() && a[n] == b[n] {
        n += 1;
    }
    n
}

/// What admitting a request takes: the running request it can share pages with (if any), how many of that
/// request's pages it shares, and how many free pages it needs.
struct Plan {
    donor: Option<usize>,
    shared: usize,
    needed: usize,
}

/// Everything the request's cache must hold: its prompt and the reply tokens written so far.
fn text_of(request: &Request) -> Words {
    let mut text = request.prompt.clone();
    text.extend_from_slice(&request.reply[..request.written]);
    text
}

/// Admits waiting requests while there are pages for them, then lets every running request write one token.
struct Server {
    t: Tracer,
    requests: Vec<Request>,
    cache: PagedCache,
    chart: TracedPlot,
    max_length: i64,
    waiting: TracedSymbolQueue,
    running: Vec<usize>, // in the order they were admitted
    peak_paged: i64,
    peak_contiguous: i64,
}

impl Server {
    fn serve(&mut self) {
        let mut finished_all = false;
        let mut step = 0;
        while !finished_all {
            self.t.set("step", step);
            for request in &self.requests {
                if request.arrive == step {
                    self.waiting.push(&request.name);
                }
            }
            self.admit();
            self.decode();
            self.measure(step);
            step += 1;
            finished_all = true;
            for request in &self.requests {
                if request.written < request.reply.len() {
                    finished_all = false;
                }
            }
        }
    }

    /// The request with this name.
    fn find(&self, name: &str) -> usize {
        self.requests.iter().position(|r| r.name == name).unwrap_or_else(|| panic!("no request named {name}"))
    }

    /// Only whole pages of a common prefix are shared, or a last page that holds nothing but common prefix.
    fn plan(&self, request: &Request) -> Plan {
        let text = text_of(request);
        let size = self.cache.page_size;
        let mut p = Plan { donor: None, shared: 0, needed: 0 };
        let mut common = 0;
        for &other in &self.running {
            let tokens = &self.requests[other].tokens;
            let n = common_prefix(&text, tokens);
            let mut pages = n / size;
            if !n.is_multiple_of(size) && n == tokens.len() {
                pages += 1;
            }
            if pages > p.shared {
                p.donor = Some(other);
                p.shared = pages;
                common = n;
            }
        }
        let length = text.len();
        p.needed = length.div_ceil(size) - p.shared;
        // The shared last page will have to be copied before the rest of the prompt is written.
        if p.shared > 0 && common % size != 0 && length > common {
            p.needed += 1;
        }
        p
    }

    /// Admit waiting requests in order while the free list holds the pages they need.
    fn admit(&mut self) {
        while !self.waiting.is_empty() {
            let r = self.find(self.waiting.front());
            let p = self.plan(&self.requests[r]);
            let free = self.cache.free.size();
            if p.needed > free {
                let request = &mut self.requests[r];
                if !request.told_to_wait {
                    self.t.note(format!(
                        "{} waits: it needs {} free page(s) and {free} are free",
                        request.name, p.needed
                    ));
                    request.told_to_wait = true;
                }
                return;
            }
            self.requests[r].told_to_wait = false;
            self.waiting.pop();
            let text = text_of(&self.requests[r]);
            if let Some(donor) = p.donor {
                for block in 0..p.shared {
                    let page = self.requests[donor].blocks[block];
                    self.cache.share(&mut self.requests[r], page);
                }
                let start = (p.shared * self.cache.page_size).min(self.requests[donor].tokens.len());
                self.requests[r].tokens = text[..start].to_vec();
                self.t.note(format!(
                    "{} starts with the same {start} tokens as {}: it shares {} page(s) instead of computing them again",
                    self.requests[r].name, self.requests[donor].name, p.shared
                ));
            }
            for word in &text[self.requests[r].tokens.len()..] {
                self.cache.append(&mut self.requests[r], word);
            }
            self.running.push(r);
        }
    }

    /// Free pages for `request` by evicting the request admitted last. Returns whether that was `request` itself.
    fn evict(&mut self, request: usize) -> bool {
        let victim = self.running.pop().expect("nothing is running");
        self.t.note(format!(
            "No page is free: {}, admitted last, is evicted; its pages are freed and it waits to be computed again",
            self.requests[victim].name
        ));
        self.cache.release(&mut self.requests[victim]);
        self.waiting.push(&self.requests[victim].name);
        victim == request
    }

    fn is_running(&self, request: usize) -> bool {
        self.running.contains(&request)
    }

    /// Every running request writes its next reply token; a request with its whole reply finishes.
    fn decode(&mut self) {
        let order = self.running.clone();
        for r in order {
            if !self.is_running(r) {
                continue; // evicted earlier in this step
            }
            let mut evicted = false;
            while !evicted && self.cache.needs_page(&self.requests[r]) && self.cache.free.is_empty() {
                evicted = self.evict(r);
            }
            if evicted {
                continue;
            }
            let request = &mut self.requests[r];
            let token = request.reply[request.written].clone();
            self.cache.append(request, &token);
            request.written += 1;
            if request.written == request.reply.len() {
                let length = request.tokens.len() as i64;
                let pages = request.blocks.len() as i64;
                self.t.note(format!(
                    "{} is done: {length} tokens in {pages} page(s), {} slot(s) unused. A contiguous reservation of \
                     {} would leave {} unused",
                    request.name,
                    pages * self.cache.page_size as i64 - length,
                    self.max_length,
                    self.max_length - length
                ));
                let at = self.running.iter().position(|&x| x == r).expect("not running");
                self.running.remove(at);
                self.cache.release(request);
            }
        }
    }

    fn measure(&mut self, step: i64) {
        let mut tokens = 0;
        for &r in &self.running {
            tokens += self.requests[r].tokens.len() as i64;
        }
        let paged = ((self.cache.page_count() - self.cache.free.size()) * self.cache.page_size) as i64;
        let contiguous = self.running.len() as i64 * self.max_length;
        self.chart.add("tokens", step, tokens);
        self.chart.add("paged", step, paged);
        self.chart.add("contiguous", step, contiguous);
        self.peak_paged = self.peak_paged.max(paged);
        self.peak_contiguous = self.peak_contiguous.max(contiguous);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Shared page");
    let page_size = input["page_size"].as_usize();
    let page_count = input["pages"].as_usize();
    let max_length = input["max_length"].as_i64();
    let specs = &input["requests"];
    let mut names = Vec::new();
    let mut requests = Vec::new();
    for i in 0..specs.len() {
        let request = Request {
            name: specs[i]["name"].as_str().to_string(),
            arrive: specs[i]["arrive"].as_i64(),
            prompt: words_of(specs[i]["prompt"].as_str()),
            reply: words_of(specs[i]["reply"].as_str()),
            row: i,
            ..Default::default()
        };
        names.push(request.name.clone());
        requests.push(request);
    }
    let max_pages = (max_length as usize).div_ceil(page_size);
    let cache = PagedCache::new(t, page_count, page_size, &names, max_pages);
    let series = ["tokens", "paged", "contiguous"];
    let chart = t.plot_with("memory", &series, "step", "slots", &PlotOptions { steps: &series, ..Default::default() });
    chart.reference("pool", page_count * page_size);
    let mut server = Server {
        t: t.clone(),
        requests,
        cache,
        chart,
        max_length,
        waiting: t.symbol_queue("waiting"),
        running: Vec::new(),
        peak_paged: 0,
        peak_contiguous: 0,
    };
    server.serve();
    t.note(format!(
        "At the peak, pages held {} slots; contiguous reservations of {max_length} would have needed {} of the {} \
         slots in the pool",
        server.peak_paged,
        server.peak_contiguous,
        page_count * page_size
    ));
}
