// Fractional cascading: search several sorted lists for the same value with one binary search, then a
// constant amount of work per list, by copying every second value of each list into the list above.
#include "algoviz/topic.h"

typedef AV_VEC(bool) Bools;

// One augmented list: the native values of its own list merged with every second value of the level below.
// values[p] is the value at position p; native[p] says whether it came from this level's own list.
// first_native[p] is the index, in the level's own list, of the first native value at or after position p.
// bridge[p] is the position in the level below of the first promoted copy at or after p (or the end).
// Both have one more entry than values, for a search that runs off the end.
typedef struct {
  AvInts values;
  Bools native;
  AvInts source;  // where a promoted copy came from in the level below; -1 for natives
  AvInts first_native;
  AvInts bridge;
  int natives;
} Level;

static int min_int(int a, int b) { return a < b ? a : b; }
static int max_int(int a, int b) { return a > b ? a : b; }

static void make_level(Level *level, const int *own, int own_size, const Level *below) {
  *level = (Level){0};
  AvInts promoted = {0};
  if (below != NULL) {
    for (int s = 1; s < below->values.len; s += 2) {
      av_push(&promoted, s);
    }
  }
  int i = 0;
  int j = 0;
  while (i < own_size || j < promoted.len) {
    if (j == promoted.len || (i < own_size && own[i] <= below->values.items[promoted.items[j]])) {
      av_push(&level->values, own[i]);
      av_push(&level->native, true);
      av_push(&level->source, -1);
      ++i;
    } else {
      av_push(&level->values, below->values.items[promoted.items[j]]);
      av_push(&level->native, false);
      av_push(&level->source, promoted.items[j]);
      ++j;
    }
  }
  int below_size = below == NULL ? 0 : below->values.len;
  int copies = 0;
  for (int p = 0; p <= level->values.len; ++p) {
    av_push(&level->first_native, level->natives);
    av_push(&level->bridge, min_int(2 * copies + 1, below_size));
    if (p < level->values.len) {
      if (level->native.items[p]) {
        ++level->natives;
      } else {
        ++copies;
      }
    }
  }
}

static int level_size(const Level *level) { return level->values.len; }

// The augmented lists, from the bottom up: the last list as it is, each one above merged with every
// second value of the one below.
static Level *build(int *const *lists, const int *sizes, int count) {
  Level *levels = AV_NEW(Level, count);
  for (int k = count - 1; k >= 0; --k) {
    const Level *below = k == count - 1 ? NULL : &levels[k + 1];
    make_level(&levels[k], lists[k], sizes[k], below);
  }
  return levels;
}

// The mark a node has between queries: promoted copies stand out, native values do not.
static const char *base(const Level *level, int p) { return level->native.items[p] ? "idle" : "frontier"; }

// The position of the first promoted copy at or after p.
static int bridge_from(const Level *level, int p) {
  while (level->native.items[p]) {
    ++p;
  }
  return p;
}

// The position in the augmented list of the native value with this index in the level's own list.
static int native_position(const Level *level, int index) {
  for (int p = 0; p < level_size(level); ++p) {
    if (level->native.items[p]) {
      if (index == 0) {
        return p;
      }
      --index;
    }
  }
  return level_size(level);
}

typedef struct {
  int level;
  int position;
} Place;
typedef AV_VEC(Place) Places;

// For each list, the index of its first value >= x (its length if there is none).
static AvInts search_all(const Level *levels, int count, AvGraph *g, const int *first, AvGrid *answers, AvTracer *t,
                         int query, int x) {
  av_set(t, "x", av_int(x));
  AvInts found = {0};
  Places nodes = {0};    // {level, position} of every node whose mark changed, to put back
  Places bridges = {0};  // {level, position} of every bridge followed
  // One binary search, in the top augmented list only.
  const Level *top = &levels[0];
  int lo = 0;
  int hi = level_size(top);
  while (lo < hi) {
    int mid = lo + (hi - lo) / 2;
    av_graph_mark_node(g, first[0] + mid, "active");
    if (top->values.items[mid] < x) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
    av_graph_mark_node(g, first[0] + mid, base(top, mid));
  }
  int p = lo;
  for (int k = 0; k < count; ++k) {
    const Level *level = &levels[k];
    if (k > 0) {
      // Follow the bridge down: the first value >= x in this level is at d or just before it.
      const Level *above = &levels[k - 1];
      int d = above->bridge.items[p];
      if (d < level_size(level)) {
        int copy = bridge_from(above, p);
        av_graph_mark_edge(g, first[k - 1] + copy, first[k] + d, "path");
        av_push(&bridges, (Place){k - 1, copy});
      }
      p = d;
      if (d > 0) {
        av_graph_mark_node(g, first[k] + d - 1, "active");
        if (level->values.items[d - 1] >= x) {
          p = d - 1;  // its mark changes again just below
        } else {
          av_graph_mark_node(g, first[k] + d - 1, base(level, d - 1));
        }
      }
    }
    int answer = level->first_native.items[p];
    av_push(&found, answer);
    int at = native_position(level, answer);
    if (p < level_size(level) && p != at) {
      av_graph_mark_node(g, first[k] + p, "pivot");
      av_push(&nodes, (Place){k, p});
    }
    if (answer < level->natives) {
      av_graph_mark_node(g, first[k] + at, "path");
      av_push(&nodes, (Place){k, at});
      av_grid_set(answers, k, query, level->values.items[at]);
    } else {
      av_grid_set_text(answers, k, query, "none");
    }
  }
  // Put the picture back for the next query.
  for (int b = 0; b < bridges.len; b++) {
    int k = bridges.items[b].level;
    int q = bridges.items[b].position;
    av_graph_mark_edge(g, first[k] + q, first[k + 1] + levels[k].source.items[q], "tree");
  }
  for (int b = 0; b < nodes.len; b++) {
    int k = nodes.items[b].level;
    int q = nodes.items[b].position;
    av_graph_mark_node(g, first[k] + q, base(&levels[k], q));
  }
  return found;
}

// Each augmented list as a row of nodes, top to bottom, joined left to right; each promoted copy joined
// by a bridge to the value it copies in the row below.
static AvJson *graph_spec(const Level *levels, int count) {
  int widest = 0;
  for (int k = 0; k < count; ++k) {
    widest = max_int(widest, level_size(&levels[k]));
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(false));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  int first = 0;
  for (int k = 0; k < count; ++k) {
    int size = level_size(&levels[k]);
    for (int p = 0; p < size; ++p) {
      double x = (p + 0.5 + (widest - size) / 2.0) / widest;
      double y = 0.1 + 0.8 * k / max_int(1, count - 1);
      AvJson *node = av_json_object();
      av_json_put(node, "label", av_str(av_format("%d", levels[k].values.items[p])));
      av_json_put(node, "x", av_real(x));
      av_json_put(node, "y", av_real(y));
      av_json_push(nodes, av_json(node));
      if (p > 0) {
        av_json_push(edges, av_int_list(((int[]){first + p - 1, first + p, 1}), 3));
      }
    }
    if (k > 0) {
      int above_first = first - level_size(&levels[k - 1]);
      for (int q = 0; q < level_size(&levels[k - 1]); ++q) {
        int source = levels[k - 1].source.items[q];
        if (source >= 0) {
          av_json_push(edges, av_int_list(((int[]){above_first + q, first + source, 1}), 3));
        }
      }
    }
    first += size;
  }
  return spec;
}

// For each query x, the index in each list of its first value >= x.
static void fractional_cascading(int *const *lists, const int *sizes, int count, const int *queries, int nqueries,
                                 AvTracer *t) {
  Level *levels = build(lists, sizes, count);
  av_legend(t, "frontier", "Promoted copy");
  av_legend(t, "tree", "Bridge");
  av_legend(t, "pivot", "First value >= x");
  av_legend(t, "path", "Answer");
  AvGraph *g = av_graph(t, "lists", graph_spec(levels, count), NULL);
  int *first = AV_NEW(int, count);
  int total = 0;
  for (int k = 0; k < count; ++k) {
    first[k] = total;
    total += level_size(&levels[k]);
  }
  const char **rows = AV_NEW(const char *, count);
  for (int k = 0; k < count; ++k) {
    rows[k] = av_format("list %d", k + 1);
  }
  const char **cols = AV_NEW(const char *, nqueries);
  for (int q = 0; q < nqueries; ++q) {
    cols[q] = av_format("x = %d", queries[q]);
  }
  AvGrid *answers = av_table(t, "answers", rows, count, cols, nqueries);
  // Show how the structure was built, bottom up.
  av_notef(t, "Row %d is list %d as it is; each row above adds copies of every second value below it", count, count);
  for (int k = count - 2; k >= 0; --k) {
    av_notef(t, "Row %d: list %d merged with every second value of row %d", k + 1, k + 1, k + 2);
    for (int q = 0; q < level_size(&levels[k]); ++q) {
      int source = levels[k].source.items[q];
      if (source >= 0) {
        av_graph_mark_node(g, first[k] + q, "frontier");
        av_graph_mark_edge(g, first[k] + q, first[k + 1] + source, "tree");
      }
    }
  }
  for (int query = 0; query < nqueries; ++query) {
    int x = queries[query];
    av_notef(t, "Find the first value >= %d in every list: binary search the top row, then follow bridges down", x);
    search_all(levels, count, g, first, answers, t, query, x);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *items = av_get(input, "lists");
  int count = av_len(items);
  int **lists = AV_NEW(int *, count);
  int *sizes = AV_NEW(int, count);
  for (int k = 0; k < count; k++) {
    lists[k] = av_as_ints(av_at(items, k));
    sizes[k] = av_len(av_at(items, k));
  }
  const AvJson *queries = av_get(input, "queries");
  fractional_cascading(lists, sizes, count, av_as_ints(queries), av_len(queries), t);
}

ALGOVIZ_TOPIC("searching/fractional-cascading", run);
