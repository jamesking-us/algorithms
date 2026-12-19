// Incremental build: after an edit, rebuild only what the edit can have changed. Each target's inputs
// are its own source and the outputs of the targets it depends on. Walk the targets in dependency order;
// if the hash of a target's inputs is the one recorded at the last build, its old output is still right (a
// cache hit), otherwise it is rebuilt. A rebuilt target whose output comes out the same as before changes
// nothing for the targets after it: the early cut-off. The compiler is a stand-in that hashes the source
// without its comments.
#include <stdint.h>

#include "algoviz/topic.h"

enum { KEY_WAS = 0, KEY_IS = 1, OUTPUT_WAS = 2, OUTPUT_IS = 3 };  // the columns of the table of hashes

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
static uint32_t fnv1a(const char *text) {
  uint32_t h = 2166136261u;
  for (const char *p = text; *p != '\0'; p++) {
    h ^= (unsigned char)*p;
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
static int fold16(uint32_t h) { return (int)((h >> 16) ^ (h % 65536)); }

// A 16-bit hash as four hexadecimal digits.
static const char *hex4(int h) {
  const char *digits = "0123456789abcdef";
  char out[5];
  int n = 0;
  for (int shift = 12; shift >= 0; shift -= 4) {
    out[n++] = digits[(h >> shift) % 16];
  }
  out[n] = '\0';
  return av_strdup(out);
}

// The source as the compiler sees it: without a comment that starts at "#" or the spaces before it.
static const char *without_comment(const char *source) {
  int end = 0;
  const int size = (int)strlen(source);
  while (end < size && source[end] != '#') {
    end++;
  }
  while (end > 0 && source[end - 1] == ' ') {
    end--;
  }
  return av_format("%.*s", end, source);
}

// The hash of everything a target is built from: its source, byte for byte, and its inputs' outputs.
static int input_hash(const char *source, const AvInts *inputs) {
  const char *text = source;
  for (int k = 0; k < inputs->len; k++) {
    text = av_format("%s|%s", text, hex4(inputs->items[k]));
  }
  return fold16(fnv1a(text));
}

// Stand-in for the compiler. The output, here just its hash, depends on the source without its
// comments and on the outputs of the inputs.
static int compile_target(const char *source, const AvInts *inputs) {
  const char *text = av_format("out:%s", without_comment(source));
  for (int k = 0; k < inputs->len; k++) {
    text = av_format("%s|%s", text, hex4(inputs->items[k]));
  }
  return fold16(fnv1a(text));
}

// A topological order of the targets: every target comes after the targets it depends on.
static AvInts build_order(int targets, const AvInts *needs) {
  int *waiting = AV_NEW(int, targets);  // how many of its inputs are not yet in the order
  AvInts order = {0};
  for (int v = 0; v < targets; v++) {
    waiting[v] = needs[v].len;
    if (waiting[v] == 0) {
      av_push(&order, v);
    }
  }
  int done = 0;
  while (done < order.len) {
    const int u = order.items[done];
    done++;
    for (int v = 0; v < targets; v++) {
      if (av_ints_contains(&needs[v], u)) {
        waiting[v]--;
        if (waiting[v] == 0) {
          av_push(&order, v);
        }
      }
    }
  }
  return order;
}

typedef struct {
  int *keys;     // the input hash recorded for each target
  int *outputs;  // and its output hash
} Hashes;

// Build every target.
static Hashes full_build(const AvInts *order, const AvInts *needs, const char *const *sources, int n) {
  Hashes built = {AV_NEW(int, n), AV_NEW(int, n)};
  for (int k = 0; k < order->len; k++) {
    const int v = order->items[k];
    AvInts inputs = {0};
    for (int j = 0; j < needs[v].len; j++) {
      av_push(&inputs, built.outputs[needs[v].items[j]]);
    }
    built.keys[v] = input_hash(sources[v], &inputs);
    built.outputs[v] = compile_target(sources[v], &inputs);
  }
  return built;
}

typedef struct {
  bool *rebuilt;  // which targets were rebuilt
  int *outputs;   // the output hash of each target
} Result;

// Bring every target up to date after an edit to the source of target `edited`. With `by_timestamp`
// the rule is the older one: rebuild a target if its source or any of its inputs is newer than its output.
static Result incremental_build(AvGraph *g, AvGrid *table, const AvInts *order, const AvInts *needs,
                                const char *const *sources, int n, const Hashes *old, int edited, bool by_timestamp) {
  Result result = {AV_NEW(bool, n), AV_NEW(int, n)};
  memcpy(result.outputs, old->outputs, sizeof(int) * (size_t)n);
  for (int k = 0; k < order->len; k++) {
    const int v = order->items[k];
    av_graph_mark_node(g, v, "active");
    AvInts inputs = {0};
    bool newer = v == edited;  // is something this target is built from newer than its output?
    for (int j = 0; j < needs[v].len; j++) {
      const int u = needs[v].items[j];
      av_graph_inspect(g, u, v);
      av_push(&inputs, result.outputs[u]);
      if (result.rebuilt[u]) {
        newer = true;
      }
    }
    const int key = input_hash(sources[v], &inputs);
    av_grid_set_text(table, v, KEY_IS, hex4(key));
    const bool stale = by_timestamp ? newer : key != old->keys[v];
    if (!stale) {
      av_grid_set_text(table, v, OUTPUT_IS, hex4(result.outputs[v]));
      av_graph_mark_node(g, v, "done");  // a cache hit: the output of the last build is reused
      continue;
    }
    result.rebuilt[v] = true;
    result.outputs[v] = compile_target(sources[v], &inputs);
    av_grid_set_text(table, v, OUTPUT_IS, hex4(result.outputs[v]));
    if (result.outputs[v] == old->outputs[v]) {
      av_grid_mark(table, v, OUTPUT_IS, "pivot");
      av_graph_mark_node(g, v, "pivot");  // rebuilt, but nothing after it can tell
    } else {
      av_grid_mark(table, v, OUTPUT_IS, "frontier");
      av_graph_mark_node(g, v, "frontier");
    }
  }
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Being checked");
  av_legend(t, "done", "Cache hit: not rebuilt");
  av_legend(t, "frontier", "Rebuilt");
  av_legend(t, "pivot", "Rebuilt, output unchanged");
  av_legend(t, "target", "Edited");
  AvGraph *g = av_graph(t, "targets", av_get(input, "graph"), NULL);
  const int n = av_graph_size(g);
  const char **names = AV_NEW(const char *, n + 1);
  for (int v = 0; v < n; v++) {
    names[v] = av_graph_label(g, v);
  }
  AvInts *needs = AV_NEW(AvInts, n + 1);  // the targets each target depends on
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    const AvEdge edge = av_graph_edge(g, k);
    av_push(&needs[edge.v], edge.u);
  }
  const AvJson *source_list = av_get(input, "sources");
  const char **sources = AV_NEW(const char *, n + 1);
  for (int v = 0; v < av_len(source_list); v++) {
    sources[v] = av_at_str(source_list, v);
  }
  const int *costs = av_as_ints(av_get(input, "costs"));
  const AvInts order = build_order(n, needs);
  const Hashes old = full_build(&order, needs, sources, n);
  const char *columns[] = {"inputs were", "inputs are", "output was", "output is"};
  AvGrid *table = av_table(t, "hashes", names, n, columns, 4);
  for (int v = 0; v < n; v++) {
    av_grid_set_text(table, v, KEY_WAS, hex4(old.keys[v]));
    av_grid_set_text(table, v, OUTPUT_WAS, hex4(old.outputs[v]));
  }
  const AvJson *edit = av_get(input, "edit");
  const int edited = (int)av_get_int(edit, "target");
  sources[edited] = av_get_str(edit, "source");
  av_grid_mark(table, edited, KEY_WAS, "target");
  av_notef(t, "The source of %s is edited to: %s", names[edited], sources[edited]);
  const bool by_timestamp = strcmp(av_get_str(input, "rule"), "timestamp") == 0;
  const Result result = incremental_build(g, table, &order, needs, sources, n, &old, edited, by_timestamp);
  int work = 0;
  int count = 0;
  int total = 0;
  for (int v = 0; v < n; v++) {
    total += costs[v];
    if (result.rebuilt[v]) {
      work += costs[v];
      count++;
    }
  }
  const bool unchanged = memcmp(result.outputs, old.outputs, sizeof(int) * (size_t)n) == 0;
  const char *of_n = av_format("%d of %d", count, n);
  const char *of_total = av_format("%d of %d", work, total);
  av_set(t, "targets rebuilt", av_str(of_n));
  av_set(t, "seconds of work", av_str(of_total));
  if (by_timestamp && unchanged) {
    av_notef(t, "By timestamps %s targets were rebuilt, and every output came out as it was", of_n);
  } else if (count == n) {
    av_notef(t, "Every target is built from %s, directly or through others, so all %d are rebuilt: nothing is saved",
             names[edited], n);
  } else if (count == 1 && unchanged) {
    av_notef(t, "%s was rebuilt and its output did not change, so the build stops there: 1 of %d targets, %s seconds",
             names[edited], n, of_total);
  } else {
    av_notef(t, "%s targets were rebuilt, %s seconds; the rest were cache hits", of_n, of_total);
  }
}

ALGOVIZ_TOPIC("developer-tools/incremental-build", run);
