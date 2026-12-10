// Fractional cascading: search several sorted lists for the same value with one binary search, then a
// constant amount of work per list, by copying every second value of each list into the list above.
#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One augmented list: the native values of its own list merged with every second value of the level below.
// values[p] is the value at position p; native[p] says whether it came from this level's own list.
// first_native[p] is the index, in the level's own list, of the first native value at or after position p.
// bridge[p] is the position in the level below of the first promoted copy at or after p (or the end).
// Both have one more entry than values, for a search that runs off the end.
struct Level {
  std::vector<int> values;
  std::vector<bool> native;
  std::vector<int> source;  // where a promoted copy came from in the level below; -1 for natives
  std::vector<int> first_native;
  std::vector<int> bridge;
  int natives = 0;

  Level(const std::vector<int>& own, const Level* below) {
    std::vector<int> promoted;
    if (below != nullptr) {
      for (int s = 1; s < static_cast<int>(below->values.size()); s += 2) {
        promoted.push_back(s);
      }
    }
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < own.size() || j < promoted.size()) {
      if (j == promoted.size() || (i < own.size() && own[i] <= below->values[promoted[j]])) {
        values.push_back(own[i]);
        native.push_back(true);
        source.push_back(-1);
        ++i;
      } else {
        values.push_back(below->values[promoted[j]]);
        native.push_back(false);
        source.push_back(promoted[j]);
        ++j;
      }
    }
    int below_size = below == nullptr ? 0 : static_cast<int>(below->values.size());
    int copies = 0;
    for (std::size_t p = 0; p <= values.size(); ++p) {
      first_native.push_back(natives);
      bridge.push_back(std::min(2 * copies + 1, below_size));
      if (p < values.size()) {
        if (native[p]) {
          ++natives;
        } else {
          ++copies;
        }
      }
    }
  }

  int size() const { return static_cast<int>(values.size()); }
};

// The augmented lists, from the bottom up: the last list as it is, each one above merged with every
// second value of the one below.
std::vector<Level> build(const std::vector<std::vector<int>>& lists) {
  std::vector<Level> levels;
  levels.reserve(lists.size());
  for (int k = static_cast<int>(lists.size()) - 1; k >= 0; --k) {
    const Level* below = levels.empty() ? nullptr : &levels.back();
    levels.emplace_back(lists[k], below);
  }
  std::reverse(levels.begin(), levels.end());
  return levels;
}

// The mark a node has between queries: promoted copies stand out, native values do not.
const char* base(const Level& level, int p) { return level.native[p] ? "idle" : "frontier"; }

// The position of the first promoted copy at or after p.
int bridge_from(const Level& level, int p) {
  while (level.native[p]) {
    ++p;
  }
  return p;
}

// The position in the augmented list of the native value with this index in the level's own list.
int native_position(const Level& level, int index) {
  for (int p = 0; p < level.size(); ++p) {
    if (level.native[p]) {
      if (index == 0) {
        return p;
      }
      --index;
    }
  }
  return level.size();
}

// For each list, the index of its first value >= x (its length if there is none).
std::vector<int> search_all(const std::vector<Level>& levels, TracedGraph& g, const std::vector<int>& first,
                            TracedGrid& answers, Tracer& t, int query, int x) {
  t.set("x", x);
  std::vector<int> found;
  std::vector<std::array<int, 2>> nodes;    // {level, position} of every node whose mark changed, to put back
  std::vector<std::array<int, 2>> bridges;  // {level, position} of every bridge followed
  // One binary search, in the top augmented list only.
  const Level& top = levels[0];
  int lo = 0;
  int hi = top.size();
  while (lo < hi) {
    int mid = lo + (hi - lo) / 2;
    g.mark_node(first[0] + mid, "active");
    if (top.values[mid] < x) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
    g.mark_node(first[0] + mid, base(top, mid));
  }
  int p = lo;
  for (int k = 0; k < static_cast<int>(levels.size()); ++k) {
    const Level& level = levels[k];
    if (k > 0) {
      // Follow the bridge down: the first value >= x in this level is at d or just before it.
      const Level& above = levels[k - 1];
      int d = above.bridge[p];
      if (d < level.size()) {
        int copy = bridge_from(above, p);
        g.mark_edge(first[k - 1] + copy, first[k] + d, "path");
        bridges.push_back({k - 1, copy});
      }
      p = d;
      if (d > 0) {
        g.mark_node(first[k] + d - 1, "active");
        if (level.values[d - 1] >= x) {
          p = d - 1;  // its mark changes again just below
        } else {
          g.mark_node(first[k] + d - 1, base(level, d - 1));
        }
      }
    }
    int answer = level.first_native[p];
    found.push_back(answer);
    int at = native_position(level, answer);
    if (p < level.size() && p != at) {
      g.mark_node(first[k] + p, "pivot");
      nodes.push_back({k, p});
    }
    if (answer < level.natives) {
      g.mark_node(first[k] + at, "path");
      nodes.push_back({k, at});
      answers.set(k, query, level.values[at]);
    } else {
      answers.set_text(k, query, "none");
    }
  }
  // Put the picture back for the next query.
  for (const auto& [k, q] : bridges) {
    g.mark_edge(first[k] + q, first[k + 1] + levels[k].source[q], "tree");
  }
  for (const auto& [k, q] : nodes) {
    g.mark_node(first[k] + q, base(levels[k], q));
  }
  return found;
}

// Each augmented list as a row of nodes, top to bottom, joined left to right; each promoted copy joined
// by a bridge to the value it copies in the row below.
Json graph_spec(const std::vector<Level>& levels) {
  int widest = 0;
  for (const Level& level : levels) {
    widest = std::max(widest, level.size());
  }
  Json::Array nodes;
  Json::Array edges;
  int first = 0;
  int count = static_cast<int>(levels.size());
  for (int k = 0; k < count; ++k) {
    int size = levels[k].size();
    for (int p = 0; p < size; ++p) {
      double x = (p + 0.5 + (widest - size) / 2.0) / widest;
      double y = 0.1 + 0.8 * k / std::max(1, count - 1);
      nodes.push_back(Json(Json::Object{{"label", std::to_string(levels[k].values[p])}, {"x", x}, {"y", y}}));
      if (p > 0) {
        edges.push_back(Json(Json::Array{first + p - 1, first + p, 1}));
      }
    }
    if (k > 0) {
      int above_first = first - levels[k - 1].size();
      for (int q = 0; q < levels[k - 1].size(); ++q) {
        int source = levels[k - 1].source[q];
        if (source >= 0) {
          edges.push_back(Json(Json::Array{above_first + q, first + source, 1}));
        }
      }
    }
    first += size;
  }
  return Json(Json::Object{{"directed", false}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
}

// For each query x, the index in each list of its first value >= x.
std::vector<std::vector<int>> fractional_cascading(const std::vector<std::vector<int>>& lists,
                                                   const std::vector<int>& queries, Tracer& t) {
  std::vector<Level> levels = build(lists);
  t.legend("frontier", "Promoted copy");
  t.legend("tree", "Bridge");
  t.legend("pivot", "First value >= x");
  t.legend("path", "Answer");
  TracedGraph g = t.graph("lists", graph_spec(levels));
  std::vector<int> first;
  int total = 0;
  for (const Level& level : levels) {
    first.push_back(total);
    total += level.size();
  }
  std::vector<std::string> rows;
  for (std::size_t k = 0; k < lists.size(); ++k) {
    rows.push_back("list " + std::to_string(k + 1));
  }
  std::vector<std::string> cols;
  for (int x : queries) {
    cols.push_back("x = " + std::to_string(x));
  }
  TracedGrid answers = t.table("answers", rows, cols);
  // Show how the structure was built, bottom up.
  int count = static_cast<int>(levels.size());
  t.note("Row " + std::to_string(count) + " is list " + std::to_string(count) +
         " as it is; each row above adds copies of every second value below it");
  for (int k = count - 2; k >= 0; --k) {
    t.note("Row " + std::to_string(k + 1) + ": list " + std::to_string(k + 1) +
           " merged with every second value of row " + std::to_string(k + 2));
    for (int q = 0; q < levels[k].size(); ++q) {
      int source = levels[k].source[q];
      if (source >= 0) {
        g.mark_node(first[k] + q, "frontier");
        g.mark_edge(first[k] + q, first[k + 1] + source, "tree");
      }
    }
  }
  std::vector<std::vector<int>> results;
  for (int query = 0; query < static_cast<int>(queries.size()); ++query) {
    int x = queries[query];
    t.note("Find the first value >= " + std::to_string(x) +
           " in every list: binary search the top row, then follow bridges down");
    results.push_back(search_all(levels, g, first, answers, t, query, x));
  }
  return results;
}

void run(const Json& input, Tracer& t) {
  std::vector<std::vector<int>> lists;
  for (const Json& list : input["lists"].as_array()) {
    lists.push_back(list.as_int_vector());
  }
  fractional_cascading(lists, input["queries"].as_int_vector(), t);
}

ALGOVIZ_TOPIC("searching/fractional-cascading", run)

}  // namespace
