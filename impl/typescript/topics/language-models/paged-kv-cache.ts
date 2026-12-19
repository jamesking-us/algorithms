// A paged key-value cache. The cache memory is cut into fixed-size pages; each request keeps a block table
// that maps its token positions, a page at a time, to whichever physical pages it was given, and free pages wait
// in a free list. A request takes a new page only when its last one is full, so it wastes less than a page,
// where a contiguous reservation sized for the longest possible text wastes the rest of that reservation.
// Requests that start with the same tokens share the pages of that prefix: a page counts its users, and a
// request that wants to write into a shared page first copies it (copy on write). When no page is free, the
// request admitted last is evicted: its pages are freed and it waits to be computed again.
//
// The tokens are words from the input and the replies are scripted: the memory management is the real
// mechanism, there is no model.
import type { TracedGrid, TracedPlot, TracedQueue, Tracer } from '#algoviz';

interface RequestSpec {
  name: string;
  arrive: number;
  prompt: string;
  reply: string;
}

function words(text: string): string[] {
  return text.split(/\s+/).filter((w) => w !== '');
}

class Request {
  readonly name: string;
  readonly arrive: number;
  readonly prompt: string[];
  readonly reply: string[];
  readonly row: number; // its row in the block tables
  tokens: string[] = []; // the tokens whose keys and values are in the cache
  written = 0; // how many reply tokens it has produced, kept across an eviction
  blocks: number[] = []; // the block table: the physical page of each logical page
  toldToWait = false; // whether a note already said it is waiting for pages

  constructor(spec: RequestSpec, row: number) {
    this.name = spec.name;
    this.arrive = spec.arrive;
    this.prompt = words(spec.prompt);
    this.reply = words(spec.reply);
    this.row = row;
  }
}

/** Pages of `pageSize` slots, a reference count per page, a free list and a block table per request. */
class PagedCache {
  readonly t: Tracer;
  readonly pageSize: number;
  readonly pages: TracedGrid;
  readonly blocks: TracedGrid;
  readonly free: TracedQueue<number>;
  readonly refs: number[];
  readonly users: string[][];
  readonly refsCol: number;
  readonly usersCol: number;

  constructor(t: Tracer, pageCount: number, pageSize: number, names: string[], maxPages: number) {
    this.t = t;
    this.pageSize = pageSize;
    this.pages = t.table(
      'pages',
      Array.from({ length: pageCount }, (_, p) => `page ${p}`),
      [...Array.from({ length: pageSize }, (_, s) => String(s + 1)), 'refs', 'used by'],
    );
    this.blocks = t.table(
      'block tables',
      names,
      Array.from({ length: maxPages }, (_, b) => `${b * pageSize + 1}-${b * pageSize + pageSize}`),
    );
    this.free = t.queue('free pages');
    this.refs = new Array<number>(pageCount).fill(0);
    this.users = Array.from({ length: pageCount }, () => []);
    for (let p = 0; p < pageCount; p++) {
      this.free.push(p);
    }
    this.refsCol = pageSize;
    this.usersCol = pageSize + 1;
  }

  /** Show how many requests use a page, and which. */
  showUsers(page: number): void {
    this.pages.set(page, this.refsCol, this.refs[page]);
    this.pages.mark(page, this.refsCol, this.refs[page] > 1 ? 'visited' : 'idle');
    if (this.users[page].length > 0) {
      this.pages.setText(page, this.usersCol, this.users[page].join(','));
    } else {
      this.pages.clear(page, this.usersCol);
    }
  }

  /** A page from the front of the free list, now used by `request` alone. */
  take(request: Request): number {
    const page = this.free.pop();
    this.refs[page] = 1;
    this.users[page] = [request.name];
    this.showUsers(page);
    return page;
  }

  /** One more user for a page that holds the same tokens the request starts with. */
  share(request: Request, page: number): void {
    this.refs[page] += 1;
    this.users[page].push(request.name);
    this.showUsers(page);
    request.blocks.push(page);
    this.blocks.set(request.row, request.blocks.length - 1, page);
    this.blocks.mark(request.row, request.blocks.length - 1, 'visited');
  }

  /** The request stops using a page; a page nobody uses goes back on the free list, emptied. */
  drop(request: Request, page: number): void {
    this.refs[page] -= 1;
    this.users[page].splice(this.users[page].indexOf(request.name), 1);
    if (this.refs[page] === 0) {
      for (let s = 0; s < this.pageSize; s++) {
        this.pages.clear(page, s);
      }
      this.free.push(page);
    }
    this.showUsers(page);
  }

  /** Whether writing the request's next token needs a free page: a new one, or a private copy. */
  needsPage(request: Request): boolean {
    const position = request.tokens.length;
    return position % this.pageSize === 0 || this.refs[request.blocks[Math.floor(position / this.pageSize)]] > 1;
  }

  /** Write one token's keys and values. The caller makes sure a page is free if one is needed. */
  append(request: Request, token: string): void {
    const position = request.tokens.length;
    const block = Math.floor(position / this.pageSize);
    const slot = position % this.pageSize;
    if (slot === 0) {
      const page = this.take(request);
      request.blocks.push(page);
      this.blocks.set(request.row, block, page);
    } else if (this.refs[request.blocks[block]] > 1) {
      const shared = request.blocks[block];
      const page = this.take(request);
      for (let s = 0; s < slot; s++) {
        this.pages.setText(page, s, request.tokens[block * this.pageSize + s]);
      }
      this.t.note(
        `Copy on write: ${request.name} is about to write into page ${shared}, which ` +
          `${this.refs[shared] - 1} other request(s) also use, so it copies the page to page ${page} first`,
      );
      this.drop(request, shared);
      request.blocks[block] = page;
      this.blocks.set(request.row, block, page);
      this.blocks.mark(request.row, block, 'idle');
    }
    const page = request.blocks[block];
    request.tokens.push(token);
    this.pages.setText(page, slot, token);
  }

  /** Give back every page of a request that finished or was evicted. */
  release(request: Request): void {
    for (let block = 0; block < request.blocks.length; block++) {
      this.drop(request, request.blocks[block]);
      this.blocks.clear(request.row, block);
      this.blocks.mark(request.row, block, 'idle');
    }
    request.blocks = [];
    request.tokens = [];
  }
}

/** How many tokens two token lists start with in common. */
function commonPrefix(a: string[], b: string[]): number {
  let n = 0;
  while (n < a.length && n < b.length && a[n] === b[n]) {
    n += 1;
  }
  return n;
}

/** Admits waiting requests while there are pages for them, then lets every running request write one token. */
class Server {
  readonly t: Tracer;
  readonly requests: Request[];
  readonly cache: PagedCache;
  readonly chart: TracedPlot;
  readonly maxLength: number;
  readonly waiting: TracedQueue<string>;
  readonly running: Request[] = []; // in the order they were admitted
  peakPaged = 0;
  peakContiguous = 0;

  constructor(t: Tracer, cache: PagedCache, chart: TracedPlot, maxLength: number, requests: Request[]) {
    this.t = t;
    this.requests = requests;
    this.cache = cache;
    this.chart = chart;
    this.maxLength = maxLength;
    this.waiting = t.symbolQueue('waiting');
  }

  /** The request with this name. */
  find(name: string): Request {
    for (const request of this.requests) {
      if (request.name === name) {
        return request;
      }
    }
    throw new Error(name);
  }

  /** Everything the request's cache must hold: its prompt and the reply tokens written so far. */
  textOf(request: Request): string[] {
    return [...request.prompt, ...request.reply.slice(0, request.written)];
  }

  /** The running request it can share pages with, how many of that request's pages it shares, and how
   * many free pages its admission takes. Only whole pages of a common prefix are shared, or a last page
   * that holds nothing but common prefix. */
  plan(request: Request): [Request | null, number, number] {
    const text = this.textOf(request);
    const size = this.cache.pageSize;
    let donor: Request | null = null;
    let shared = 0;
    let common = 0;
    for (const other of this.running) {
      const n = commonPrefix(text, other.tokens);
      let pages = Math.floor(n / size);
      if (n % size !== 0 && n === other.tokens.length) {
        pages += 1;
      }
      if (pages > shared) {
        donor = other;
        shared = pages;
        common = n;
      }
    }
    let needed = Math.floor((text.length + size - 1) / size) - shared;
    if (shared > 0 && common % size !== 0 && text.length > common) {
      needed += 1; // the shared last page will have to be copied before the rest of the prompt is written
    }
    return [donor, shared, needed];
  }

  /** Admit waiting requests in order while the free list holds the pages they need. */
  admit(): void {
    while (!this.waiting.empty()) {
      const request = this.find(this.waiting.front());
      const [donor, shared, needed] = this.plan(request);
      if (needed > this.cache.free.size()) {
        if (!request.toldToWait) {
          this.t.note(`${request.name} waits: it needs ${needed} free page(s) and ${this.cache.free.size()} are free`);
          request.toldToWait = true;
        }
        return;
      }
      request.toldToWait = false;
      this.waiting.pop();
      const text = this.textOf(request);
      if (donor !== null) {
        for (let block = 0; block < shared; block++) {
          this.cache.share(request, donor.blocks[block]);
        }
        if (shared > 0) {
          const start = Math.min(shared * this.cache.pageSize, donor.tokens.length);
          request.tokens = text.slice(0, start);
          this.t.note(
            `${request.name} starts with the same ${start} tokens as ${donor.name}: it shares ` +
              `${shared} page(s) instead of computing them again`,
          );
        }
      }
      for (const token of text.slice(request.tokens.length)) {
        this.cache.append(request, token);
      }
      this.running.push(request);
    }
  }

  /** Free pages for `request` by evicting the request admitted last. Returns whether that was `request` itself. */
  evict(request: Request): boolean {
    const victim = this.running.pop()!;
    this.t.note(
      `No page is free: ${victim.name}, admitted last, is evicted; its pages are freed and it ` +
        'waits to be computed again',
    );
    this.cache.release(victim);
    this.waiting.push(victim.name);
    return victim === request;
  }

  /** Every running request writes its next reply token; a request with its whole reply finishes. */
  decode(): void {
    for (const request of [...this.running]) {
      if (!this.running.includes(request)) {
        continue; // evicted earlier in this step
      }
      let evicted = false;
      while (!evicted && this.cache.needsPage(request) && this.cache.free.empty()) {
        evicted = this.evict(request);
      }
      if (evicted) {
        continue;
      }
      this.cache.append(request, request.reply[request.written]);
      request.written += 1;
      if (request.written === request.reply.length) {
        const length = request.tokens.length;
        const pages = request.blocks.length;
        this.t.note(
          `${request.name} is done: ${length} tokens in ${pages} page(s), ` +
            `${pages * this.cache.pageSize - length} slot(s) unused. A contiguous reservation of ` +
            `${this.maxLength} would leave ${this.maxLength - length} unused`,
        );
        this.running.splice(this.running.indexOf(request), 1);
        this.cache.release(request);
      }
    }
  }

  measure(step: number): void {
    let tokens = 0;
    for (const request of this.running) {
      tokens += request.tokens.length;
    }
    const paged = (this.cache.refs.length - this.cache.free.size()) * this.cache.pageSize;
    const contiguous = this.running.length * this.maxLength;
    this.chart.add('tokens', step, tokens);
    this.chart.add('paged', step, paged);
    this.chart.add('contiguous', step, contiguous);
    this.peakPaged = Math.max(this.peakPaged, paged);
    this.peakContiguous = Math.max(this.peakContiguous, contiguous);
  }

  serve(): void {
    const requests = this.requests;
    let finishedAll = false;
    let step = 0;
    while (!finishedAll) {
      this.t.set('step', step);
      for (const request of requests) {
        if (request.arrive === step) {
          this.waiting.push(request.name);
        }
      }
      this.admit();
      this.decode();
      this.measure(step);
      step += 1;
      finishedAll = true;
      for (const request of requests) {
        if (request.written < request.reply.length) {
          finishedAll = false;
        }
      }
    }
  }
}

interface Input {
  page_size: number;
  pages: number;
  max_length: number;
  requests: RequestSpec[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Shared page');
  const pageSize = input.page_size;
  const pageCount = input.pages;
  const maxLength = input.max_length;
  const specs = input.requests;
  const names = specs.map((spec) => spec.name);
  const requests = specs.map((spec, i) => new Request(spec, i));
  const maxPages = Math.floor((maxLength + pageSize - 1) / pageSize);
  const cache = new PagedCache(t, pageCount, pageSize, names, maxPages);
  const chart = t.plot('memory', ['tokens', 'paged', 'contiguous'], 'step', 'slots', {
    steps: ['tokens', 'paged', 'contiguous'],
  });
  chart.reference('pool', pageCount * pageSize);
  const server = new Server(t, cache, chart, maxLength, requests);
  server.serve();
  t.note(
    `At the peak, pages held ${server.peakPaged} slots; contiguous reservations of ${maxLength} would ` +
      `have needed ${server.peakContiguous} of the ${pageCount * pageSize} slots in the pool`,
  );
}
