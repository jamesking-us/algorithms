// Streaming quantiles with a KLL-style sketch: compactors of k items stacked in levels. Level h
// holds items that each stand for 2^h items of the stream. When a level is full it is sorted, every
// other item is kept, from a random first position, and the kept items move up a level with double
// the weight. The median or the 99th percentile is then read off the weighted items in order.
//
// Every compaction at level h moves any rank by at most 2^h, so the sum of those weights is a
// bound on the rank error that holds for every stream; the random offsets make most errors cancel.
#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Weighted {
  int value;
  int weight;
  int point;
};

// Levels of at most k items; an item at level h weighs 2^h. k is even.
class Sketch {
 public:
  Sketch(int k, TracedPlane& plane, Prng& prng, bool random_offsets, Tracer& t)
      : k_(k), plane_(&plane), prng_(&prng), random_offsets_(random_offsets), t_(&t), levels(1) {}

  int size() const {
    int count = 0;
    for (const auto& level : levels) count += static_cast<int>(level.size());
    return count;
  }

  void insert(int value) {
    int point = plane_->add(value, 0.0);
    levels[0].push_back({value, point});
    std::size_t h = 0;
    while (static_cast<int>(levels[h].size()) >= k_) {
      compact(h);
      h++;
    }
  }

  // Sort a full level, keep every other item from a random start and move those up a level.
  void compact(std::size_t h) {
    std::vector<std::pair<int, int>> items = levels[h];
    std::sort(items.begin(), items.end());  // by value, ties by point: the same order in every language
    int offset = random_offsets_ ? prng_->next_int(2) : 0;
    std::vector<std::pair<int, int>> kept;
    std::vector<int> dropped;
    for (std::size_t i = static_cast<std::size_t>(offset); i < items.size(); i += 2) kept.push_back(items[i]);
    for (std::size_t i = static_cast<std::size_t>(1 - offset); i < items.size(); i += 2) dropped.push_back(items[i].second);
    t_->set("compaction", "level " + std::to_string(h) + ": keep positions " + std::to_string(offset) + ", " +
                              std::to_string(offset + 2) + ", " + std::to_string(offset + 4) + ", ...");
    plane_->mark_all(dropped, "rejected");
    plane_->remove_all(dropped);
    if (h + 1 == levels.size()) levels.emplace_back();
    for (const auto& [value, point] : kept) plane_->move(point, value, static_cast<double>(h) + 1.0);
    levels[h].clear();
    levels[h + 1].insert(levels[h + 1].end(), kept.begin(), kept.end());
    bound += 1 << h;
    t_->set("rank error bound", bound);
  }

  // Every stored item as (value, weight, point), in order of value; ties by level, then point.
  std::vector<Weighted> weighted() const {
    std::vector<std::tuple<int, int, int>> items;
    for (std::size_t h = 0; h < levels.size(); h++) {
      for (const auto& [value, point] : levels[h]) items.emplace_back(value, static_cast<int>(h), point);
    }
    std::sort(items.begin(), items.end());
    std::vector<Weighted> out;
    for (const auto& [value, h, point] : items) out.push_back({value, 1 << h, point});
    return out;
  }

  // The estimated number of stream items at or below the value.
  int rank(int value) const {
    int total = 0;
    for (const Weighted& item : weighted()) {
      if (item.value <= value) total += item.weight;
    }
    return total;
  }

  // The first stored item whose weighted rank reaches percent% of n, and its point.
  std::pair<int, int> quantile(int percent, int n) const {
    int total = 0;
    for (const Weighted& item : weighted()) {
      total += item.weight;
      if (total * 100 >= percent * n) return {item.value, item.point};
    }
    throw std::runtime_error("the weights add up to less than n");
  }

 private:
  int k_;
  TracedPlane* plane_;
  Prng* prng_;
  bool random_offsets_;
  Tracer* t_;

 public:
  std::vector<std::vector<std::pair<int, int>>> levels;  // each item: (value, point on the plane)
  int bound = 0;  // the most any rank can be off by: the weight of every compaction so far
};

// The highest level n items can reach: level h appears once k items of weight 2^(h-1) have been seen.
int top_level(int k, int n) {
  int h = 0;
  while (k * (1 << h) <= n) h++;
  return h;
}

void run(const Json& input, Tracer& t) {
  int k = static_cast<int>(input["k"].as_int());
  std::vector<int> stream = input["stream"].as_int_vector();
  int n = static_cast<int>(stream.size());
  t.legend("rejected", "Discarded");
  t.legend("path", "Sketch answer");
  t.legend("target", "Exact answer");
  int levels = top_level(k, n);
  double top = levels + 0.5;
  TracedPlane plane = t.plane("sketch", Json(Json::Object{{"x_min", 0}, {"x_max", 1000}, {"y_min", -0.5},
                                                         {"y_max", top}, {"x_label", "value"}, {"y_label", "level"}}));
  PlotOptions options;
  options.steps = {"sketch"};
  TracedPlot memory = t.plot("memory", {"stream", "sketch"}, "items seen", "items stored", options);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Sketch sketch(k, plane, prng, input["random_offsets"].as_bool(), t);
  std::vector<int> seen;  // the whole stream, which the sketch exists to avoid keeping: for comparison only
  for (int value : stream) {
    sketch.insert(value);
    seen.push_back(value);
    int count = static_cast<int>(seen.size());
    memory.add("stream", count, count);
    memory.add("sketch", count, sketch.size());
  }

  std::vector<int> ordered = seen;
  std::sort(ordered.begin(), ordered.end());
  for (int percent : input["queries"].as_int_vector()) {
    auto [value, point] = sketch.quantile(percent, n);
    int exact = ordered[static_cast<std::size_t>((percent * n + 99) / 100 - 1)];
    double left = value;
    double right = exact;
    plane.path("sketch answer", {{left, -0.5}, {left, top}}, false, "path");
    plane.path("exact answer", {{right, -0.5}, {right, top}}, false, "target");
    plane.probe(point);
    int estimated = sketch.rank(value);
    int true_rank = 0;
    for (int v : seen) {
      if (v <= value) true_rank++;
    }
    t.note("p" + std::to_string(percent) + ": the sketch says " + std::to_string(value) + ", exactly it is " +
           std::to_string(exact) + ". Rank of " + std::to_string(value) + ": " + std::to_string(estimated) +
           " in the sketch, " + std::to_string(true_rank) + " in the stream, off by " +
           std::to_string(std::abs(estimated - true_rank)) + " (bound " + std::to_string(sketch.bound) + ")");
  }
  t.note(std::to_string(n) + " items seen, " + std::to_string(sketch.size()) + " stored");
}

ALGOVIZ_TOPIC("hashing/streaming-quantiles", run)

}  // namespace
