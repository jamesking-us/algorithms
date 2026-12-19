// Prompt caching: every request of an agent session re-sends the whole prompt, block after block.
// The cache remembers the prefixes of earlier requests by their hash. The longest prefix found there
// is billed at the cheap read rate, the rest at the write rate, and the new prefix is stored for the
// next request. An entry that is not read again within the time to live expires.
//
// No language model runs here: the requests are scripted, and a block's text is a short label that
// stands for its content. The prices are illustrative.
import type { TracedGrid, Tracer } from '#algoviz';

const FNV_OFFSET = 2166136261;
const FNV_PRIME = 16777619;

const KEY = 0; // the columns of the cache table
const TOKENS = 1;
const EXPIRES = 2;
const READS = 3;
const READ = 0; // the rows of the bill
const WRITTEN = 1;
const COST = 2;
const UNCACHED = 3;

type Block = [string, string, number];

/** Carry the 32-bit FNV-1a hash `h` on over the characters of `text`. */
function fnv1a(h: number, text: string): number {
  for (const ch of text) {
    h = (h ^ ch.codePointAt(0)!) >>> 0;
    h = Math.imul(h, FNV_PRIME) >>> 0;
  }
  return h;
}

/** keys[k] is the hash of blocks 0..k together: change one block and every later key changes. */
function prefixKeys(blocks: Block[]): number[] {
  const keys: number[] = [];
  let h = FNV_OFFSET;
  for (const [name, text] of blocks) {
    h = fnv1a(h, name + ':' + text + '\n');
    keys.push(h);
  }
  return keys;
}

/** The last four hexadecimal digits of a key, to show in a cell. */
function short(key: number): string {
  return [12, 8, 4, 0].map((shift) => '0123456789abcdef'[(key >>> shift) & 15]).join('');
}

/** Stored prefixes by key. Each lives `ttl` minutes after it was last written or read. */
class PromptCache {
  ttl: number;
  entries: TracedGrid;
  rowOf = new Map<number, number>(); // key -> row of the live entry
  keys: number[] = []; // by row
  expires: number[] = []; // by row
  reads: number[] = []; // by row

  constructor(ttl: number, t: Tracer) {
    this.ttl = ttl;
    this.entries = t.table('cache', [], ['key', 'tokens', 'expires', 'reads']);
  }

  /** Drop every entry whose time has run out. */
  expire(now: number): void {
    for (let row = 0; row < this.keys.length; row++) {
      if (this.rowOf.get(this.keys[row]) === row && this.expires[row] <= now) {
        this.rowOf.delete(this.keys[row]);
        this.entries.mark(row, EXPIRES, 'rejected');
      }
    }
  }

  /** Is this prefix stored? Reading it keeps it alive for another `ttl`. */
  read(key: number, now: number): boolean {
    const row = this.rowOf.get(key);
    if (row === undefined) {
      return false;
    }
    this.expires[row] = now + this.ttl;
    this.reads[row]++;
    this.entries.set(row, EXPIRES, this.expires[row]);
    this.entries.set(row, READS, this.reads[row]);
    return true;
  }

  /** Store a new prefix. */
  write(key: number, tokens: number, now: number, label: string): void {
    const row = this.entries.addRow(label);
    this.rowOf.set(key, row);
    this.keys.push(key);
    this.expires.push(now + this.ttl);
    this.reads.push(0);
    this.entries.setText(row, KEY, short(key));
    this.entries.set(row, TOKENS, tokens);
    this.entries.set(row, EXPIRES, now + this.ttl);
    this.entries.set(row, READS, 0);
  }
}

interface Request {
  at: number;
  blocks: Block[];
}

interface Prices {
  input: number;
  cache_write: number;
  cache_read: number;
}

/** Bill every request with the cache. Return the total cost with it and without it. */
function serve(requests: Request[], prices: Prices, ttl: number, t: Tracer): [number, number] {
  let longest = requests[0].blocks;
  for (const request of requests) {
    if (request.blocks.length > longest.length) {
      longest = request.blocks;
    }
  }
  const numbers = requests.map((_, c) => String(c + 1));
  const prompt = t.table('prompt', longest.map((block, k) => `${k + 1} ${block[0]}`), numbers);
  const bill = t.table('bill', ['tokens read', 'tokens written', 'cost', 'cost uncached'], numbers);
  const cache = new PromptCache(ttl, t);
  const chart = t.plot('total cost', ['with cache', 'without cache'], 'request', 'cost');
  let total = 0;
  let totalUncached = 0;
  let tokensRead = 0;
  let tokensSent = 0;
  for (let c = 0; c < requests.length; c++) {
    const request = requests[c];
    const now = request.at;
    const blocks = request.blocks;
    t.set('minute', now);
    cache.expire(now);
    for (let k = 0; k < blocks.length; k++) {
      prompt.set(k, c, blocks[k][2]);
    }
    const keys = prefixKeys(blocks);

    // The longest stored prefix: try the whole request first, then one block fewer each time.
    let hit = blocks.length;
    while (hit > 0) {
      prompt.get(hit - 1, c);
      if (cache.read(keys[hit - 1], now)) {
        break;
      }
      hit--;
    }
    let read = 0;
    let written = 0;
    for (let k = 0; k < blocks.length; k++) {
      if (k < hit) {
        read += blocks[k][2];
        prompt.mark(k, c, 'done');
      } else {
        written += blocks[k][2];
        prompt.mark(k, c, 'frontier');
      }
    }
    if (hit < blocks.length) {
      cache.write(keys[keys.length - 1], read + written, now, `request ${c + 1}`);
    }
    if (hit === 0 && c > 0) {
      t.note(
        `Request ${c + 1}: no stored prefix matches, not even the first block alone. ` +
          `All ${written} tokens are written again`,
      );
    }

    const cost = read * prices.cache_read + written * prices.cache_write;
    const uncached = (read + written) * prices.input;
    bill.set(READ, c, read);
    bill.set(WRITTEN, c, written);
    bill.set(COST, c, cost);
    bill.set(UNCACHED, c, uncached);
    total += cost;
    totalUncached += uncached;
    tokensRead += read;
    tokensSent += read + written;
    chart.add('with cache', c + 1, total);
    chart.add('without cache', c + 1, totalUncached);
    t.set('cache hit rate', `${Math.floor((100 * tokensRead) / tokensSent)}%`);
  }
  t.set('total cost', total);
  t.set('total cost uncached', totalUncached);
  return [total, totalUncached];
}

interface Input {
  prices: Prices;
  ttl: number;
  requests: Request[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Cache read');
  t.legend('frontier', 'Cache write');
  t.legend('rejected', 'Expired');
  serve(input.requests, input.prices, input.ttl, t);
}
