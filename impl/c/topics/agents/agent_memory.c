// Agent memory: a store of short records, each with the time it was last used, an importance from 1 to
// 10 and a few keywords. A query scores every record on recency (which decays exponentially with the time
// since the record was last used), importance and relevance, recalls the k best, and marks them as used
// now. When the store is full, the record that scores lowest is evicted. Relevance is the share of the
// query's keywords a record has: a stand-in for the similarity of two embeddings.
#include "algoviz/topic.h"

enum { LAST_USED = 0, RECENCY = 1, IMPORTANCE = 2, RELEVANCE = 3, TOTAL = 4 };  // the columns of the table

// 100 for a record used just now, falling by a factor of e every `decay` time units.
static int recency(int age, int decay) { return (int)(100.0 * av_exp(-(double)age / decay) + 0.5); }

// A stand-in for embedding similarity: the percentage of the query's keywords the record has.
static int keyword_overlap(const AvStrs *query, const AvStrs *keywords) {
  if (query->len == 0) return 0;
  int shared = 0;
  for (int w = 0; w < query->len; w++) {
    if (av_strs_contains(keywords, query->items[w])) shared++;
  }
  return 100 * shared / query->len;
}

typedef AV_VEC(AvStrs) KeywordLists;
typedef AV_VEC(bool) Flags;

typedef struct {
  AvGrid *table;
  AvTracer *t;
  const int *weights;  // of recency, importance and relevance
  int decay;
  int capacity;
  AvStrs texts;
  AvInts last_used;
  AvInts importance;
  KeywordLists keywords;
  Flags live;       // false once a record has been evicted
  int count;        // live records
  AvInts recalled;  // the records the last query recalled
} MemoryStore;

// Fill in the three components of a record's score for this moment and query; return the total.
static int score(MemoryStore *store, int record, int now, const AvStrs *query) {
  const int recent = recency(now - store->last_used.items[record], store->decay);
  const int relevant = keyword_overlap(query, &store->keywords.items[record]);
  const int total = store->weights[0] * recent + store->weights[1] * 10 * store->importance.items[record] +
                    store->weights[2] * relevant;
  av_grid_set(store->table, record, RECENCY, recent);
  av_grid_set(store->table, record, RELEVANCE, relevant);
  av_grid_set(store->table, record, TOTAL, total);
  return total;
}

static void clear_marks(MemoryStore *store) {
  for (int k = 0; k < store->recalled.len; k++) {
    const int record = store->recalled.items[k];
    if (store->live.items[record]) av_grid_mark(store->table, record, TOTAL, "idle");
  }
  store->recalled.len = 0;
}

// Add a record, first evicting the lowest-scoring one if the store is full. Return the number of
// the evicted record, or -1.
static int store_record(MemoryStore *store, int now, const char *text, int importance, const AvStrs *keywords) {
  clear_marks(store);
  int evicted = -1;
  if (store->count == store->capacity) {
    int lowest = 0;
    const AvStrs nothing = {0};
    for (int record = 0; record < store->texts.len; record++) {
      if (!store->live.items[record]) continue;
      const int total = score(store, record, now, &nothing);  // nothing is being asked: relevance counts for nothing
      if (evicted < 0 || total < lowest) {
        evicted = record;
        lowest = total;
      }
    }
    if (evicted < 0) av_fail("the store has no room at all");
    store->live.items[evicted] = false;
    store->count--;
    for (int column = 0; column <= TOTAL; column++) av_grid_mark(store->table, evicted, column, "rejected");
    av_notef(store->t, "The store is full: \"%s\" has the lowest score (%d) and is evicted", store->texts.items[evicted],
             lowest);
  }
  const int row = av_grid_add_row(store->table, text);
  av_push(&store->texts, text);
  av_push(&store->last_used, now);
  av_push(&store->importance, importance);
  av_push(&store->keywords, *keywords);
  av_push(&store->live, true);
  store->count++;
  av_grid_set(store->table, row, LAST_USED, now);
  av_grid_set(store->table, row, IMPORTANCE, 10 * importance);
  return evicted;
}

// Score every record, return the k best (highest total first, the older record on a tie), and mark
// them as used now.
static AvInts recall(MemoryStore *store, int now, const AvStrs *query, int k) {
  clear_marks(store);
  const int records = store->texts.len;
  int *totals = AV_NEW(int, records);
  for (int record = 0; record < records; record++) {
    if (store->live.items[record]) totals[record] = score(store, record, now, query);
  }
  AvInts chosen = {0};
  while (chosen.len < k && chosen.len < store->count) {
    int best = -1;
    for (int record = 0; record < records; record++) {
      const bool taken = av_ints_contains(&chosen, record);
      if (store->live.items[record] && !taken && (best < 0 || totals[record] > totals[best])) best = record;
    }
    av_push(&chosen, best);
    av_grid_mark(store->table, best, TOTAL, "done");
  }
  for (int c = 0; c < chosen.len; c++) {  // recalling a memory refreshes it
    const int record = chosen.items[c];
    store->last_used.items[record] = now;
    av_grid_set(store->table, record, LAST_USED, now);
  }
  store->recalled = av_ints_copy(&chosen);
  return chosen;
}

static AvStrs strings(const AvJson *list) {
  AvStrs out = {0};
  for (int k = 0; k < av_len(list); k++) av_push(&out, av_at_str(list, k));
  return out;
}

static const char *join(const AvStrs *parts, const char *between) {
  const char *out = "";
  for (int i = 0; i < parts->len; i++) out = av_format("%s%s%s", out, i > 0 ? between : "", parts->items[i]);
  return out;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Recalled");
  av_legend(t, "rejected", "Evicted");
  static const char *const no_rows[1] = {NULL};
  static const char *const columns[] = {"last used", "recency", "importance", "relevance", "total"};
  AvGrid *table = av_table(t, "memory", no_rows, 0, columns, 5);
  const int *weights = av_as_ints(av_get(input, "weights"));
  MemoryStore store = {.table = table,
                       .t = t,
                       .weights = weights,
                       .decay = (int)av_get_int(input, "decay"),
                       .capacity = (int)av_get_int(input, "capacity")};
  const int k = (int)av_get_int(input, "k");
  av_set(t, "weights",
         av_str(av_format("recency x%d, importance x%d, relevance x%d", weights[0], weights[1], weights[2])));
  const AvJson *events = av_get(input, "events");
  for (int e = 0; e < av_len(events); e++) {
    const AvJson *event = av_at(events, e);
    const int now = (int)av_get_int(event, "time");
    const AvStrs keywords = strings(av_get(event, "keywords"));
    av_set(t, "time", av_int(now));
    if (strcmp(av_get_str(event, "kind"), "store") == 0) {
      store_record(&store, now, av_get_str(event, "text"), (int)av_get_int(event, "importance"), &keywords);
      continue;
    }
    av_set(t, "query", av_str(join(&keywords, " ")));
    const AvInts recalled = recall(&store, now, &keywords, k);
    AvStrs names = {0};
    for (int r = 0; r < recalled.len; r++) av_push(&names, av_format("\"%s\"", store.texts.items[recalled.items[r]]));
    av_notef(t, "Query \"%s\" at time %d recalls: %s", av_get_str(event, "text"), now,
             recalled.len == 0 ? "nothing" : join(&names, ", "));
  }
}

ALGOVIZ_TOPIC("agents/agent-memory", run);
