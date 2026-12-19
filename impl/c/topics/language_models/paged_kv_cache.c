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
#include <ctype.h>

#include "algoviz/topic.h"

// The words of a text, separated by any whitespace.
static AvStrs words_of(const char *text) {
  AvStrs words = {0};
  const char *p = text;
  while (*p) {
    while (*p && isspace((unsigned char)*p)) p++;
    const char *begin = p;
    while (*p && !isspace((unsigned char)*p)) p++;
    if (p > begin) av_push(&words, av_format("%.*s", (int)(p - begin), begin));
  }
  return words;
}

typedef struct {
  const char *name;
  int arrive;
  AvStrs prompt;
  AvStrs reply;
  int row;            // its row in the block tables
  AvStrs tokens;      // the tokens whose keys and values are in the cache
  int written;        // how many reply tokens it has produced, kept across an eviction
  AvInts blocks;      // the block table: the physical page of each logical page
  bool told_to_wait;  // whether a note already said it is waiting for pages
} Request;

// Pages of `page_size` slots, a reference count per page, a free list and a block table per request.
typedef struct {
  AvTracer *t;
  int page_size;
  int page_count;
  AvGrid *pages;
  AvGrid *blocks;
  AvQueue *free_pages;
  int *refs;
  AvStrs *users;
} PagedCache;

// Show how many requests use a page, and which.
static void show_users(PagedCache *cache, int page) {
  const int refs = cache->refs[page];
  av_grid_set(cache->pages, page, cache->page_size, refs);
  av_grid_mark(cache->pages, page, cache->page_size, refs > 1 ? "visited" : "idle");
  const AvStrs *users = &cache->users[page];
  if (users->len > 0) {
    const char *text = "";
    for (int i = 0; i < users->len; i++) text = av_format("%s%s%s", text, i > 0 ? "," : "", users->items[i]);
    av_grid_set_text(cache->pages, page, cache->page_size + 1, text);
  } else {
    av_grid_clear(cache->pages, page, cache->page_size + 1);
  }
}

// A page from the front of the free list, now used by `request` alone.
static int take(PagedCache *cache, const Request *request) {
  const int page = av_queue_pop(cache->free_pages);
  cache->refs[page] = 1;
  cache->users[page].len = 0;
  av_push(&cache->users[page], request->name);
  show_users(cache, page);
  return page;
}

// The request stops using a page; a page nobody uses goes back on the free list, emptied.
static void drop(PagedCache *cache, const Request *request, int page) {
  cache->refs[page]--;
  AvStrs *users = &cache->users[page];
  av_remove(users, av_strs_index(users, request->name));
  if (cache->refs[page] == 0) {
    for (int s = 0; s < cache->page_size; s++) av_grid_clear(cache->pages, page, s);
    av_queue_push(cache->free_pages, page);
  }
  show_users(cache, page);
}

static PagedCache *new_cache(AvTracer *t, int page_count, int page_size, const char *const *names, int count,
                             int max_pages) {
  PagedCache *cache = AV_NEW(PagedCache, 1);
  cache->t = t;
  cache->page_size = page_size;
  cache->page_count = page_count;
  const char **page_labels = AV_NEW(const char *, page_count);
  for (int p = 0; p < page_count; p++) page_labels[p] = av_format("page %d", p);
  const char **page_columns = AV_NEW(const char *, page_size + 2);
  for (int s = 0; s < page_size; s++) page_columns[s] = av_format("%d", s + 1);
  page_columns[page_size] = "refs";
  page_columns[page_size + 1] = "used by";
  cache->pages = av_table(t, "pages", page_labels, page_count, page_columns, page_size + 2);
  const char **block_columns = AV_NEW(const char *, max_pages);
  for (int b = 0; b < max_pages; b++) block_columns[b] = av_format("%d-%d", b * page_size + 1, b * page_size + page_size);
  cache->blocks = av_table(t, "block tables", names, count, block_columns, max_pages);
  cache->free_pages = av_queue(t, "free pages", NULL);
  cache->refs = AV_NEW(int, page_count);
  cache->users = AV_NEW(AvStrs, page_count);
  for (int p = 0; p < page_count; p++) av_queue_push(cache->free_pages, p);
  return cache;
}

// Write one token's keys and values. The caller makes sure a page is free if one is needed.
static void append(PagedCache *cache, Request *request, const char *token) {
  const int position = request->tokens.len;
  const int block = position / cache->page_size;
  const int slot = position % cache->page_size;
  if (slot == 0) {
    const int page = take(cache, request);
    av_push(&request->blocks, page);
    av_grid_set(cache->blocks, request->row, block, page);
  } else if (cache->refs[request->blocks.items[block]] > 1) {
    const int shared = request->blocks.items[block];
    const int page = take(cache, request);
    for (int s = 0; s < slot; s++) {
      av_grid_set_text(cache->pages, page, s, request->tokens.items[block * cache->page_size + s]);
    }
    av_notef(cache->t,
             "Copy on write: %s is about to write into page %d, which %d other request(s) also use, so it copies the "
             "page to page %d first",
             request->name, shared, cache->refs[shared] - 1, page);
    drop(cache, request, shared);
    request->blocks.items[block] = page;
    av_grid_set(cache->blocks, request->row, block, page);
    av_grid_mark(cache->blocks, request->row, block, "idle");
  }
  const int page = request->blocks.items[block];
  av_push(&request->tokens, token);
  av_grid_set_text(cache->pages, page, slot, token);
}

// One more user for a page that holds the same tokens the request starts with.
static void share(PagedCache *cache, Request *request, int page) {
  cache->refs[page]++;
  av_push(&cache->users[page], request->name);
  show_users(cache, page);
  av_push(&request->blocks, page);
  const int block = request->blocks.len - 1;
  av_grid_set(cache->blocks, request->row, block, page);
  av_grid_mark(cache->blocks, request->row, block, "visited");
}

// Whether writing the request's next token needs a free page: a new one, or a private copy.
static bool needs_page(const PagedCache *cache, const Request *request) {
  const int position = request->tokens.len;
  if (position % cache->page_size == 0) return true;
  return cache->refs[request->blocks.items[position / cache->page_size]] > 1;
}

// Give back every page of a request that finished or was evicted.
static void release(PagedCache *cache, Request *request) {
  for (int block = 0; block < request->blocks.len; block++) {
    drop(cache, request, request->blocks.items[block]);
    av_grid_clear(cache->blocks, request->row, block);
    av_grid_mark(cache->blocks, request->row, block, "idle");
  }
  request->blocks.len = 0;
  request->tokens.len = 0;
}

// How many tokens two token lists start with in common.
static int common_prefix(const AvStrs *a, const AvStrs *b) {
  int n = 0;
  while (n < a->len && n < b->len && strcmp(a->items[n], b->items[n]) == 0) n++;
  return n;
}

// What admitting a request takes: the running request it can share pages with (or null), how many of that
// request's pages it shares, and how many free pages it needs.
typedef struct {
  Request *donor;
  int shared;
  int needed;
} Plan;

typedef AV_VEC(Request *) RequestPtrs;

// Admits waiting requests while there are pages for them, then lets every running request write one token.
typedef struct {
  AvTracer *t;
  Request *requests;
  int request_count;
  PagedCache *cache;
  AvPlot *chart;
  int max_length;
  AvSymbolQueue *waiting;
  RequestPtrs running;  // in the order they were admitted
  int peak_paged;
  int peak_contiguous;
} Server;

// The request with this name.
static Request *find_request(Server *server, const char *name) {
  for (int i = 0; i < server->request_count; i++) {
    if (strcmp(server->requests[i].name, name) == 0) return &server->requests[i];
  }
  av_fail("no request named %s", name);
}

// Everything the request's cache must hold: its prompt and the reply tokens written so far.
static AvStrs text_of(const Request *request) {
  AvStrs text = {0};
  for (int i = 0; i < request->prompt.len; i++) av_push(&text, request->prompt.items[i]);
  for (int i = 0; i < request->written; i++) av_push(&text, request->reply.items[i]);
  return text;
}

// Only whole pages of a common prefix are shared, or a last page that holds nothing but common prefix.
static Plan plan(Server *server, const Request *request) {
  const AvStrs text = text_of(request);
  const int size = server->cache->page_size;
  Plan p = {NULL, 0, 0};
  int common = 0;
  for (int k = 0; k < server->running.len; k++) {
    Request *other = server->running.items[k];
    const int n = common_prefix(&text, &other->tokens);
    int pages = n / size;
    if (n % size != 0 && n == other->tokens.len) pages++;
    if (pages > p.shared) {
      p.donor = other;
      p.shared = pages;
      common = n;
    }
  }
  const int length = text.len;
  p.needed = (length + size - 1) / size - p.shared;
  // The shared last page will have to be copied before the rest of the prompt is written.
  if (p.shared > 0 && common % size != 0 && length > common) p.needed++;
  return p;
}

// Admit waiting requests in order while the free list holds the pages they need.
static void admit(Server *server) {
  AvTracer *t = server->t;
  while (!av_symbol_queue_empty(server->waiting)) {
    Request *request = find_request(server, av_symbol_queue_front(server->waiting));
    const Plan p = plan(server, request);
    const int free_count = av_queue_size(server->cache->free_pages);
    if (p.needed > free_count) {
      if (!request->told_to_wait) {
        av_notef(t, "%s waits: it needs %d free page(s) and %d are free", request->name, p.needed, free_count);
        request->told_to_wait = true;
      }
      return;
    }
    request->told_to_wait = false;
    av_symbol_queue_pop(server->waiting);
    const AvStrs text = text_of(request);
    for (int block = 0; block < p.shared; block++) share(server->cache, request, p.donor->blocks.items[block]);
    if (p.shared > 0) {
      const int whole = p.shared * server->cache->page_size;
      const int start = whole < p.donor->tokens.len ? whole : p.donor->tokens.len;
      request->tokens.len = 0;
      for (int i = 0; i < start; i++) av_push(&request->tokens, text.items[i]);
      av_notef(t, "%s starts with the same %d tokens as %s: it shares %d page(s) instead of computing them again",
               request->name, start, p.donor->name, p.shared);
    }
    for (int i = request->tokens.len; i < text.len; i++) append(server->cache, request, text.items[i]);
    av_push(&server->running, request);
  }
}

// Free pages for `request` by evicting the request admitted last. Returns whether that was `request` itself.
static bool evict(Server *server, const Request *request) {
  Request *victim = av_last(&server->running);
  server->running.len--;
  av_notef(server->t,
           "No page is free: %s, admitted last, is evicted; its pages are freed and it waits to be computed again",
           victim->name);
  release(server->cache, victim);
  av_symbol_queue_push(server->waiting, victim->name);
  return victim == request;
}

static int running_index(const Server *server, const Request *request) {
  for (int k = 0; k < server->running.len; k++) {
    if (server->running.items[k] == request) return k;
  }
  return -1;
}

// Every running request writes its next reply token; a request with its whole reply finishes.
static void decode(Server *server) {
  const int count = server->running.len;
  Request **order = AV_NEW(Request *, count);
  for (int k = 0; k < count; k++) order[k] = server->running.items[k];
  for (int k = 0; k < count; k++) {
    Request *request = order[k];
    if (running_index(server, request) < 0) continue;  // evicted earlier in this step
    bool evicted = false;
    while (!evicted && needs_page(server->cache, request) && av_queue_empty(server->cache->free_pages)) {
      evicted = evict(server, request);
    }
    if (evicted) continue;
    append(server->cache, request, request->reply.items[request->written]);
    request->written++;
    if (request->written == request->reply.len) {
      const int length = request->tokens.len;
      const int pages = request->blocks.len;
      av_notef(server->t,
               "%s is done: %d tokens in %d page(s), %d slot(s) unused. A contiguous reservation of %d would leave %d "
               "unused",
               request->name, length, pages, pages * server->cache->page_size - length, server->max_length,
               server->max_length - length);
      av_remove(&server->running, running_index(server, request));
      release(server->cache, request);
    }
  }
}

static void measure(Server *server, int step) {
  int tokens = 0;
  for (int k = 0; k < server->running.len; k++) tokens += server->running.items[k]->tokens.len;
  const int paged = (server->cache->page_count - av_queue_size(server->cache->free_pages)) * server->cache->page_size;
  const int contiguous = server->running.len * server->max_length;
  av_plot_add(server->chart, "tokens", step, tokens);
  av_plot_add(server->chart, "paged", step, paged);
  av_plot_add(server->chart, "contiguous", step, contiguous);
  if (server->peak_paged < paged) server->peak_paged = paged;
  if (server->peak_contiguous < contiguous) server->peak_contiguous = contiguous;
}

static void serve(Server *server) {
  bool finished_all = false;
  int step = 0;
  while (!finished_all) {
    av_set(server->t, "step", av_int(step));
    for (int i = 0; i < server->request_count; i++) {
      if (server->requests[i].arrive == step) av_symbol_queue_push(server->waiting, server->requests[i].name);
    }
    admit(server);
    decode(server);
    measure(server, step);
    step++;
    finished_all = true;
    for (int i = 0; i < server->request_count; i++) {
      if (server->requests[i].written < server->requests[i].reply.len) finished_all = false;
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Shared page");
  const int page_size = (int)av_get_int(input, "page_size");
  const int page_count = (int)av_get_int(input, "pages");
  const int max_length = (int)av_get_int(input, "max_length");
  const AvJson *specs = av_get(input, "requests");
  const int count = av_len(specs);
  const char **names = AV_NEW(const char *, count);
  Request *requests = AV_NEW(Request, count);
  for (int i = 0; i < count; i++) {
    const AvJson *spec = av_at(specs, i);
    Request *request = &requests[i];
    request->name = av_get_str(spec, "name");
    request->arrive = (int)av_get_int(spec, "arrive");
    request->prompt = words_of(av_get_str(spec, "prompt"));
    request->reply = words_of(av_get_str(spec, "reply"));
    request->row = i;
    names[i] = request->name;
  }
  const int max_pages = (max_length + page_size - 1) / page_size;
  PagedCache *cache = new_cache(t, page_count, page_size, names, count, max_pages);
  static const char *const series[] = {"tokens", "paged", "contiguous"};
  AvPlot *chart = av_plot_with(t, "memory", series, 3, "step", "slots",
                               ((AvPlotOptions){.steps = series, .step_count = 3}));
  av_plot_reference(chart, "pool", page_count * page_size);
  Server server = {.t = t,
                   .requests = requests,
                   .request_count = count,
                   .cache = cache,
                   .chart = chart,
                   .max_length = max_length,
                   .waiting = av_symbol_queue(t, "waiting")};
  serve(&server);
  av_notef(t,
           "At the peak, pages held %d slots; contiguous reservations of %d would have needed %d of the %d slots in the "
           "pool",
           server.peak_paged, max_length, server.peak_contiguous, page_count * page_size);
}

ALGOVIZ_TOPIC("language-models/paged-kv-cache", run);
