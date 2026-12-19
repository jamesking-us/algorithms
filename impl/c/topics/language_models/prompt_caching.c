// Prompt caching: every request of an agent session re-sends the whole prompt, block after block.
// The cache remembers the prefixes of earlier requests by their hash. The longest prefix found there
// is billed at the cheap read rate, the rest at the write rate, and the new prefix is stored for the
// next request. An entry that is not read again within the time to live expires.
//
// No language model runs here: the requests are scripted, and a block's text is a short label that
// stands for its content. The prices are illustrative.
#include "algoviz/topic.h"

static const uint32_t FNV_OFFSET = 2166136261u;
static const uint32_t FNV_PRIME = 16777619u;

enum { KEY = 0, TOKENS = 1, EXPIRES = 2, READS = 3 };        // the columns of the cache table
enum { READ = 0, WRITTEN = 1, COST = 2, UNCACHED = 3 };      // the rows of the bill

typedef struct {
  const char *name;
  const char *text;
  int tokens;
} Block;

typedef struct {
  int at;
  Block *blocks;
  int count;
} Request;

typedef struct {
  int input;
  int cache_write;
  int cache_read;
} Prices;

// Carry the 32-bit FNV-1a hash `h` on over the characters of `text`.
static uint32_t fnv1a(uint32_t h, const char *text) {
  for (const unsigned char *p = (const unsigned char *)text; *p != '\0'; p++) {
    h ^= *p;
    h *= FNV_PRIME;
  }
  return h;
}

// keys[k] is the hash of blocks 0..k together: change one block and every later key changes.
static uint32_t *prefix_keys(const Block *blocks, int count) {
  uint32_t *keys = AV_NEW(uint32_t, count);
  uint32_t h = FNV_OFFSET;
  for (int k = 0; k < count; k++) {
    h = fnv1a(h, av_format("%s:%s\n", blocks[k].name, blocks[k].text));
    keys[k] = h;
  }
  return keys;
}

// The last four hexadecimal digits of a key, to show in a cell.
static const char *short_key(uint32_t key) {
  static const char digits[] = "0123456789abcdef";
  char *text = AV_NEW(char, 5);
  int at = 0;
  for (int shift = 12; shift >= 0; shift -= 4) {
    text[at++] = digits[(key >> shift) & 15u];
  }
  return text;
}

typedef struct {
  uint32_t key;
  int row;
} LiveEntry;

// Stored prefixes by key. Each lives `ttl` minutes after it was last written or read.
typedef struct {
  int ttl;
  AvGrid *entries;
  AV_VEC(LiveEntry) row_of;  // key -> row of the live entry
  AV_VEC(uint32_t) keys;     // by row
  AvInts expires;            // by row
  AvInts reads;              // by row
} PromptCache;

static void cache_init(PromptCache *cache, int ttl, AvTracer *t) {
  memset(cache, 0, sizeof *cache);
  cache->ttl = ttl;
  const char *no_rows[1] = {NULL};
  const char *cols[] = {"key", "tokens", "expires", "reads"};
  cache->entries = av_table(t, "cache", no_rows, 0, cols, 4);
}

// The place of the key in row_of, or -1.
static int live_index(const PromptCache *cache, uint32_t key) {
  for (int k = 0; k < cache->row_of.len; k++) {
    if (cache->row_of.items[k].key == key) return k;
  }
  return -1;
}

// Drop every entry whose time has run out.
static void cache_expire(PromptCache *cache, int now) {
  for (int row = 0; row < cache->keys.len; row++) {
    const int live = live_index(cache, cache->keys.items[row]);
    if (live >= 0 && cache->row_of.items[live].row == row && cache->expires.items[row] <= now) {
      av_remove(&cache->row_of, live);
      av_grid_mark(cache->entries, row, EXPIRES, "rejected");
    }
  }
}

// Is this prefix stored? Reading it keeps it alive for another `ttl`.
static bool cache_read(PromptCache *cache, uint32_t key, int now) {
  const int found = live_index(cache, key);
  if (found < 0) return false;
  const int row = cache->row_of.items[found].row;
  cache->expires.items[row] = now + cache->ttl;
  cache->reads.items[row]++;
  av_grid_set(cache->entries, row, EXPIRES, cache->expires.items[row]);
  av_grid_set(cache->entries, row, READS, cache->reads.items[row]);
  return true;
}

// Store a new prefix.
static void cache_write(PromptCache *cache, uint32_t key, int tokens, int now, const char *label) {
  const int row = av_grid_add_row(cache->entries, label);
  const int live = live_index(cache, key);
  if (live >= 0) {
    cache->row_of.items[live].row = row;
  } else {
    av_push(&cache->row_of, (LiveEntry){key, row});
  }
  av_push(&cache->keys, key);
  av_push(&cache->expires, now + cache->ttl);
  av_push(&cache->reads, 0);
  av_grid_set_text(cache->entries, row, KEY, short_key(key));
  av_grid_set(cache->entries, row, TOKENS, tokens);
  av_grid_set(cache->entries, row, EXPIRES, now + cache->ttl);
  av_grid_set(cache->entries, row, READS, 0);
}

// Bill every request with the cache. Return the total cost with it; *uncached_out gets the total without it.
static int serve(const Request *requests, int nrequests, const Prices *prices, int ttl, AvTracer *t,
                 int *uncached_out) {
  const Request *longest = &requests[0];
  for (int c = 0; c < nrequests; c++) {
    if (requests[c].count > longest->count) longest = &requests[c];
  }
  const char **positions = AV_NEW(const char *, longest->count);
  for (int k = 0; k < longest->count; k++) {
    positions[k] = av_format("%d %s", k + 1, longest->blocks[k].name);
  }
  const char **numbers = AV_NEW(const char *, nrequests);
  for (int c = 0; c < nrequests; c++) numbers[c] = av_format("%d", c + 1);
  AvGrid *prompt = av_table(t, "prompt", positions, longest->count, numbers, nrequests);
  const char *bill_rows[] = {"tokens read", "tokens written", "cost", "cost uncached"};
  AvGrid *bill = av_table(t, "bill", bill_rows, 4, numbers, nrequests);
  PromptCache cache;
  cache_init(&cache, ttl, t);
  const char *series[] = {"with cache", "without cache"};
  AvPlot *chart = av_plot(t, "total cost", series, 2, "request", "cost");
  int total = 0;
  int total_uncached = 0;
  int tokens_read = 0;
  int tokens_sent = 0;
  for (int c = 0; c < nrequests; c++) {
    const Request *request = &requests[c];
    const int now = request->at;
    const Block *blocks = request->blocks;
    const int count = request->count;
    av_set(t, "minute", av_int(now));
    cache_expire(&cache, now);
    for (int k = 0; k < count; k++) {
      av_grid_set(prompt, k, c, blocks[k].tokens);
    }
    const uint32_t *keys = prefix_keys(blocks, count);

    // The longest stored prefix: try the whole request first, then one block fewer each time.
    int hit = count;
    while (hit > 0) {
      av_grid_get(prompt, hit - 1, c);
      if (cache_read(&cache, keys[hit - 1], now)) break;
      hit--;
    }
    int read = 0;
    int written = 0;
    for (int k = 0; k < count; k++) {
      if (k < hit) {
        read += blocks[k].tokens;
        av_grid_mark(prompt, k, c, "done");
      } else {
        written += blocks[k].tokens;
        av_grid_mark(prompt, k, c, "frontier");
      }
    }
    if (hit < count) {
      cache_write(&cache, keys[count - 1], read + written, now, av_format("request %d", c + 1));
    }
    if (hit == 0 && c > 0) {
      av_notef(t, "Request %d: no stored prefix matches, not even the first block alone. All %d tokens are written again",
               c + 1, written);
    }

    const int cost = read * prices->cache_read + written * prices->cache_write;
    const int uncached = (read + written) * prices->input;
    av_grid_set(bill, READ, c, read);
    av_grid_set(bill, WRITTEN, c, written);
    av_grid_set(bill, COST, c, cost);
    av_grid_set(bill, UNCACHED, c, uncached);
    total += cost;
    total_uncached += uncached;
    tokens_read += read;
    tokens_sent += read + written;
    av_plot_add(chart, "with cache", c + 1, total);
    av_plot_add(chart, "without cache", c + 1, total_uncached);
    av_set(t, "cache hit rate", av_str(av_format("%d%%", 100 * tokens_read / tokens_sent)));
  }
  av_set(t, "total cost", av_int(total));
  av_set(t, "total cost uncached", av_int(total_uncached));
  *uncached_out = total_uncached;
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Cache read");
  av_legend(t, "frontier", "Cache write");
  av_legend(t, "rejected", "Expired");
  const AvJson *list = av_get(input, "requests");
  const int nrequests = av_len(list);
  Request *requests = AV_NEW(Request, nrequests);
  for (int c = 0; c < nrequests; c++) {
    const AvJson *item = av_at(list, c);
    const AvJson *blocks = av_get(item, "blocks");
    requests[c].at = (int)av_get_int(item, "at");
    requests[c].count = av_len(blocks);
    requests[c].blocks = AV_NEW(Block, requests[c].count);
    for (int k = 0; k < requests[c].count; k++) {
      const AvJson *block = av_at(blocks, k);
      requests[c].blocks[k] = (Block){av_at_str(block, 0), av_at_str(block, 1), (int)av_at_int(block, 2)};
    }
  }
  const AvJson *price_spec = av_get(input, "prices");
  const Prices prices = {(int)av_get_int(price_spec, "input"), (int)av_get_int(price_spec, "cache_write"),
                         (int)av_get_int(price_spec, "cache_read")};
  int uncached;
  serve(requests, nrequests, &prices, (int)av_get_int(input, "ttl"), t, &uncached);
}

ALGOVIZ_TOPIC("language-models/prompt-caching", run);
