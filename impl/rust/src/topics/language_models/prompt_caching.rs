//! Prompt caching: every request of an agent session re-sends the whole prompt, block after block.
//! The cache remembers the prefixes of earlier requests by their hash. The longest prefix found there
//! is billed at the cheap read rate, the rest at the write rate, and the new prefix is stored for the
//! next request. An entry that is not read again within the time to live expires.
//!
//! No language model runs here: the requests are scripted, and a block's text is a short label that
//! stands for its content. The prices are illustrative.

use std::collections::HashMap;

use algoviz::prelude::*;

const FNV_OFFSET: u32 = 2166136261;
const FNV_PRIME: u32 = 16777619;

// The columns of the cache table.
const KEY: usize = 0;
const TOKENS: usize = 1;
const EXPIRES: usize = 2;
const READS: usize = 3;
// The rows of the bill.
const READ: usize = 0;
const WRITTEN: usize = 1;
const COST: usize = 2;
const UNCACHED: usize = 3;

struct Block {
    name: String,
    text: String,
    tokens: i64,
}

struct Request {
    at: i64,
    blocks: Vec<Block>,
}

struct Prices {
    input: i64,
    cache_write: i64,
    cache_read: i64,
}

/// Carry the 32-bit FNV-1a hash `h` on over the characters of `text`.
fn fnv1a(mut h: u32, text: &str) -> u32 {
    for ch in text.bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(FNV_PRIME);
    }
    h
}

/// keys[k] is the hash of blocks 0..k together: change one block and every later key changes.
fn prefix_keys(blocks: &[Block]) -> Vec<u32> {
    let mut keys = Vec::new();
    let mut h = FNV_OFFSET;
    for block in blocks {
        h = fnv1a(h, &format!("{}:{}\n", block.name, block.text));
        keys.push(h);
    }
    keys
}

/// The last four hexadecimal digits of a key, to show in a cell.
fn short_key(key: u32) -> String {
    let digits = b"0123456789abcdef";
    let mut text = String::new();
    for shift in [12, 8, 4, 0] {
        text.push(digits[((key >> shift) & 15) as usize] as char);
    }
    text
}

/// Stored prefixes by key. Each lives `ttl` minutes after it was last written or read.
struct PromptCache {
    ttl: i64,
    entries: TracedGrid,
    row_of: HashMap<u32, usize>, // key -> row of the live entry
    keys: Vec<u32>,              // by row
    expires: Vec<i64>,           // by row
    reads: Vec<i64>,             // by row
}

impl PromptCache {
    fn new(ttl: i64, t: &Tracer) -> PromptCache {
        PromptCache {
            ttl,
            entries: t.table("cache", NO_LABELS, &["key", "tokens", "expires", "reads"]),
            row_of: HashMap::new(),
            keys: Vec::new(),
            expires: Vec::new(),
            reads: Vec::new(),
        }
    }

    /// Drop every entry whose time has run out.
    fn expire(&mut self, now: i64) {
        for row in 0..self.keys.len() {
            if self.row_of.get(&self.keys[row]) == Some(&row) && self.expires[row] <= now {
                self.row_of.remove(&self.keys[row]);
                self.entries.mark(row, EXPIRES, "rejected");
            }
        }
    }

    /// Is this prefix stored? Reading it keeps it alive for another `ttl`.
    fn read(&mut self, key: u32, now: i64) -> bool {
        let Some(&row) = self.row_of.get(&key) else {
            return false;
        };
        self.expires[row] = now + self.ttl;
        self.reads[row] += 1;
        self.entries.set(row, EXPIRES, self.expires[row]);
        self.entries.set(row, READS, self.reads[row]);
        true
    }

    /// Store a new prefix.
    fn write(&mut self, key: u32, tokens: i64, now: i64, label: &str) {
        let row = self.entries.add_labelled_row(label);
        self.row_of.insert(key, row);
        self.keys.push(key);
        self.expires.push(now + self.ttl);
        self.reads.push(0);
        self.entries.set_text(row, KEY, &short_key(key));
        self.entries.set(row, TOKENS, tokens);
        self.entries.set(row, EXPIRES, now + self.ttl);
        self.entries.set(row, READS, 0);
    }
}

/// Bill every request with the cache. Return the total cost with it and without it.
fn serve(requests: &[Request], prices: &Prices, ttl: i64, t: &Tracer) -> (i64, i64) {
    let mut longest = &requests[0].blocks;
    for request in requests {
        if request.blocks.len() > longest.len() {
            longest = &request.blocks;
        }
    }
    let mut positions = Vec::new();
    for (k, block) in longest.iter().enumerate() {
        positions.push(format!("{} {}", k + 1, block.name));
    }
    let mut numbers = Vec::new();
    for c in 0..requests.len() {
        numbers.push((c + 1).to_string());
    }
    let mut prompt = t.table("prompt", &positions, &numbers);
    let mut bill = t.table("bill", &["tokens read", "tokens written", "cost", "cost uncached"], &numbers);
    let mut cache = PromptCache::new(ttl, t);
    let chart = t.plot("total cost", &["with cache", "without cache"], "request", "cost");
    let mut total = 0;
    let mut total_uncached = 0;
    let mut tokens_read = 0;
    let mut tokens_sent = 0;
    for (c, request) in requests.iter().enumerate() {
        let now = request.at;
        let blocks = &request.blocks;
        let count = blocks.len();
        t.set("minute", now);
        cache.expire(now);
        for (k, block) in blocks.iter().enumerate() {
            prompt.set(k, c, block.tokens);
        }
        let keys = prefix_keys(blocks);

        // The longest stored prefix: try the whole request first, then one block fewer each time.
        let mut hit = count;
        while hit > 0 {
            prompt.get(hit - 1, c);
            if cache.read(keys[hit - 1], now) {
                break;
            }
            hit -= 1;
        }
        let mut read = 0;
        let mut written = 0;
        for (k, block) in blocks.iter().enumerate() {
            if k < hit {
                read += block.tokens;
                prompt.mark(k, c, "done");
            } else {
                written += block.tokens;
                prompt.mark(k, c, "frontier");
            }
        }
        if hit < count {
            cache.write(keys[keys.len() - 1], read + written, now, &format!("request {}", c + 1));
        }
        if hit == 0 && c > 0 {
            t.note(format!(
                "Request {}: no stored prefix matches, not even the first block alone. All {} tokens are written again",
                c + 1,
                written
            ));
        }

        let cost = read * prices.cache_read + written * prices.cache_write;
        let uncached = (read + written) * prices.input;
        bill.set(READ, c, read);
        bill.set(WRITTEN, c, written);
        bill.set(COST, c, cost);
        bill.set(UNCACHED, c, uncached);
        total += cost;
        total_uncached += uncached;
        tokens_read += read;
        tokens_sent += read + written;
        chart.add("with cache", c + 1, total);
        chart.add("without cache", c + 1, total_uncached);
        t.set("cache hit rate", format!("{}%", 100 * tokens_read / tokens_sent));
    }
    t.set("total cost", total);
    t.set("total cost uncached", total_uncached);
    (total, total_uncached)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Cache read");
    t.legend("frontier", "Cache write");
    t.legend("rejected", "Expired");
    let mut requests = Vec::new();
    for item in input["requests"].as_array() {
        let mut request = Request { at: item["at"].as_i64(), blocks: Vec::new() };
        for block in item["blocks"].as_array() {
            request.blocks.push(Block {
                name: block[0].as_str().to_string(),
                text: block[1].as_str().to_string(),
                tokens: block[2].as_i64(),
            });
        }
        requests.push(request);
    }
    let prices = Prices {
        input: input["prices"]["input"].as_i64(),
        cache_write: input["prices"]["cache_write"].as_i64(),
        cache_read: input["prices"]["cache_read"].as_i64(),
    };
    serve(&requests, &prices, input["ttl"].as_i64(), t);
}
