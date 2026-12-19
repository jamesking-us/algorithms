// A CPU cache: memory is read in blocks of a few words, and the cache keeps a few blocks close to the
// processor. An address splits into a tag, a set index and an offset: the block may only go into the lines of
// its set, and when they are all taken the line least recently used is replaced. The same addresses run
// through a direct-mapped cache (one line per set), set-associative caches and a fully associative one, and
// every miss is classified: compulsory (the block was never read before), capacity (even the fully
// associative cache had evicted it) or conflict (only the set it maps to was too small).
#include "algoviz/topic.h"

enum { HITS, COMPULSORY, CAPACITY, CONFLICT };  // columns of the misses table
static const char *const states[] = {"done", "frontier", "target", "rejected"};  // how each outcome is marked
enum { TAG, WORDS, USED };  // columns of the cache table

typedef struct {
  bool hit;
  int line;     // the line that holds the block now
  int evicted;  // the tag that line held before, -1 if it was empty or the access hit
} Access;

// `lines` lines of `block` words, grouped into sets of `ways` lines. A block may only go into the set numbered
// (block number mod sets); within the set a miss replaces the line least recently used.
typedef struct {
  int ways;
  int sets;
  int block;
  int *tag;   // line w of set s is line s * ways + w; -1 while it holds nothing
  int *used;  // when each line was last used
} Cache;

static void init_cache(Cache *cache, int lines, int ways, int block) {
  cache->ways = ways;
  cache->sets = lines / ways;
  cache->block = block;
  cache->tag = AV_NEW(int, lines);
  cache->used = AV_NEW(int, lines);
  for (int k = 0; k < lines; k++) {
    cache->tag[k] = -1;
    cache->used[k] = -1;
  }
}

static int tag_of(const Cache *cache, int address) { return address / cache->block / cache->sets; }
static int set_of(const Cache *cache, int address) { return address / cache->block % cache->sets; }
static int offset_of(const Cache *cache, int address) { return address % cache->block; }

// Read the word at `address` at time `now`.
static Access access_cache(Cache *cache, int address, int now) {
  const int tag = tag_of(cache, address);
  const int first = set_of(cache, address) * cache->ways;
  int victim = first;
  for (int line = first; line < first + cache->ways; line++) {
    if (cache->tag[line] == tag) {
      cache->used[line] = now;
      return (Access){true, line, -1};
    }
    if (cache->used[line] < cache->used[victim]) {
      victim = line;  // an empty line has never been used, so it goes first
    }
  }
  const int evicted = cache->tag[victim];
  cache->tag[victim] = tag;
  cache->used[victim] = now;
  return (Access){false, victim, evicted};
}

static const char **line_names(int lines, int ways) {
  const int sets = lines / ways;
  const char **names = AV_NEW(const char *, lines > 0 ? lines : 1);
  int k = 0;
  for (int s = 0; s < sets; s++) {
    for (int w = 0; w < ways; w++) {
      if (ways == 1) {
        names[k++] = av_format("set %d", s);
      } else if (sets == 1) {
        names[k++] = av_format("way %d", w);
      } else {
        names[k++] = av_format("set %d way %d", s, w);
      }
    }
  }
  return names;
}

static int compare_ints(const void *a, const void *b) {
  const int x = *(const int *)a;
  const int y = *(const int *)b;
  return (x > y) - (x < y);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Hit");
  av_legend(t, "frontier", "Compulsory miss");
  av_legend(t, "target", "Capacity miss");
  av_legend(t, "rejected", "Conflict miss");
  const int block = (int)av_get_int(input, "block");
  const int lines = (int)av_get_int(input, "lines");
  const int shown_ways = (int)av_get_int(input, "ways");
  const AvJson *address_list = av_get(input, "addresses");
  const int *addresses = av_as_ints(address_list);
  const int count = av_len(address_list);
  AvInts associativity = {0};
  av_push(&associativity, 1);
  while (av_last(&associativity) < lines) {
    const int doubled = av_last(&associativity) * 2;
    av_push(&associativity, doubled);
  }
  const int rows = associativity.len;
  const char **names = AV_NEW(const char *, rows);
  Cache *caches = AV_NEW(Cache, rows);
  int shown = 0;  // the cache drawn line by line
  for (int k = 0; k < rows; k++) {
    const int ways = associativity.items[k];
    names[k] = ways == 1 ? "direct-mapped" : av_format("%d-way", ways);
    init_cache(&caches[k], lines, ways, block);
    if (ways == shown_ways) shown = k;
  }
  AvInts blocks = {0};  // the blocks the program touches, in order
  for (int k = 0; k < count; k++) {
    if (!av_ints_contains(&blocks, addresses[k] / block)) av_push(&blocks, addresses[k] / block);
  }
  av_sort(blocks.items, blocks.len, sizeof blocks.items[0], compare_ints);
  const char **block_names = AV_NEW(const char *, blocks.len > 0 ? blocks.len : 1);
  for (int k = 0; k < blocks.len; k++) block_names[k] = av_format("block %d", blocks.items[k]);
  const char **offsets = AV_NEW(const char *, block > 0 ? block : 1);
  for (int k = 0; k < block; k++) offsets[k] = av_format("+%d", k);
  AvGrid *memory = av_table(t, "memory", block_names, blocks.len, offsets, block);
  for (int row = 0; row < blocks.len; row++) {
    for (int k = 0; k < block; k++) av_grid_set(memory, row, k, blocks.items[row] * block + k);
  }
  const char *cache_columns[] = {"tag", "words", "last use"};
  AvGrid *table = av_table(t, "cache", line_names(lines, shown_ways), lines, cache_columns, 3);
  const char *count_columns[] = {"hits", "compulsory", "capacity", "conflict"};
  AvGrid *counts = av_table(t, "misses", names, rows, count_columns, 4);
  int (*tally)[4] = av_alloc(sizeof(int[4]) * (size_t)rows);
  for (int row = 0; row < rows; row++) {
    for (int column = 0; column < 4; column++) av_grid_set(counts, row, column, 0);
  }
  AvInts seen = {0};  // blocks read at least once
  bool explained[4] = {false, false, false, false};
  Access *results = AV_NEW(Access, rows);
  int *kinds = AV_NEW(int, rows);
  for (int now = 0; now < count; now++) {
    const int address = addresses[now];
    const Cache *view = &caches[shown];
    const int tag = tag_of(view, address);
    const int index = set_of(view, address);
    av_set(t, "address",
           av_str(av_format("%d = tag %d, set %d, offset %d", address, tag, index, offset_of(view, address))));
    const int number = address / block;
    const bool first_time = !av_ints_contains(&seen, number);
    if (first_time) av_push(&seen, number);
    for (int k = 0; k < rows; k++) results[k] = access_cache(&caches[k], address, now);
    const bool held = results[rows - 1].hit;  // did the fully associative cache, the last, still hold the block?
    for (int row = 0; row < rows; row++) {
      int kind;
      if (results[row].hit) {
        kind = HITS;
      } else if (first_time) {
        kind = COMPULSORY;
      } else if (!held) {
        kind = CAPACITY;
      } else {
        kind = CONFLICT;
      }
      kinds[row] = kind;
      tally[row][kind]++;
      av_grid_set(counts, row, kind, tally[row][kind]);
    }
    const Access result = results[shown];
    const int kind = kinds[shown];
    const char *state = states[kind];
    if (!result.hit) {
      av_grid_set(table, result.line, TAG, tag);
      av_grid_set_text(table, result.line, WORDS, av_format("%d-%d", number * block, number * block + block - 1));
    }
    av_grid_set(table, result.line, USED, now);
    av_grid_mark(table, result.line, TAG, state);
    const int block_row = av_ints_index(&blocks, number);
    av_grid_mark(memory, block_row, offset_of(view, address), state);
    if (kind != HITS && !explained[kind]) {
      explained[kind] = true;
      if (kind == COMPULSORY) {
        av_notef(t, "Block %d has never been read: a compulsory miss brings in all %d words, %d to %d", number, block,
                 number * block, number * block + block - 1);
      } else if (kind == CAPACITY) {
        av_notef(t,
                 "Block %d was read before and evicted: even a fully associative cache of %d lines would have lost it. "
                 "A capacity miss",
                 number, lines);
      } else {
        av_notef(t,
                 "Block %d was pushed out of set %d by other blocks that map to it, though a fully associative cache of "
                 "the same size still holds it: a conflict miss. It replaces tag %d",
                 number, index, result.evicted);
      }
    }
  }
  const char *summary = "";
  for (int row = 0; row < rows; row++) {
    summary = av_format("%s%s%s %d", summary, row > 0 ? ", " : "", names[row], tally[row][HITS]);
  }
  av_notef(t, "Hits out of %d: %s", count, summary);
}

ALGOVIZ_TOPIC("systems/cache-simulator", run);
