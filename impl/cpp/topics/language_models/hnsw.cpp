// HNSW: an index for approximate nearest-neighbour search. Every point is linked to a few near
// neighbours in layer 0, and a random few points are also linked in sparser layers above. A search
// hops greedily through the upper layers, then explores layer 0 with a small beam.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string NAMES = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

std::string name_of(int p) { return std::string(1, NAMES[p]); }

// A link's name, the same whichever end it is seen from.
std::string link_name(int a, int b) { return name_of(std::min(a, b)) + "-" + name_of(std::max(a, b)); }

// A hierarchical navigable small world graph over points in the plane.
//
// A point has at most `m` links in each upper layer and 2 x m in layer 0. Links go both ways.
class Hnsw {
 public:
  Hnsw(Tracer& t, int extent, int layers, int m, int ef_construction, Prng& prng)
      : t_(&t), m_(m), ef_construction_(ef_construction), prng_(&prng), links_(layers), dot_(layers), marker_(layers, -1) {
    // One plane for each layer, the top layer first. Each is the square from 0 to `extent`.
    for (int layer = layers - 1; layer >= 0; layer--) {
      const std::string name = "layer " + std::to_string(layer);
      const Json spec(Json::Object{{"x_min", 0}, {"x_max", extent}, {"y_min", 0}, {"y_max", extent}, {"x_label", name}});
      planes_.insert(planes_.begin(), t.plane(name, spec));
    }
  }

  int size() const { return static_cast<int>(xs_.size()); }
  int entry() const { return entry_; }
  int measured() const { return measured_; }
  double x(int p) const { return xs_[p]; }
  double y(int p) const { return ys_[p]; }
  TracedPlane& plane(int layer) { return planes_[layer]; }
  int dot(int layer, int p) const { return dot_[layer][p]; }

  // Add a point: toss for its top layer, find its nearest neighbours in each of its layers, link to them.
  int insert(double x, double y) {
    const int p = size();
    xs_.push_back(x);
    ys_.push_back(y);
    const int level = toss_level();
    for (int layer = 0; layer < static_cast<int>(planes_.size()); layer++) {
      links_[layer].emplace_back();
      dot_[layer].push_back(-1);
    }
    for (int layer = level; layer >= 0; layer--) dot_[layer][p] = planes_[layer].add(x, y, name_of(p));
    if (entry_ < 0) {
      entry_ = p;
      top_ = level;
      return p;
    }

    far_.assign(xs_.size(), -1.0);
    std::vector<int> nearest = {entry_};
    t_->pause();  // the searches of an insertion are not shown; the query at the end is shown in full
    for (int layer = top_; layer > level; layer--) nearest = search_layer(x, y, nearest, 1, layer);
    t_->resume();
    for (int layer = std::min(level, top_); layer >= 0; layer--) {
      t_->pause();
      nearest = search_layer(x, y, nearest, ef_construction_, layer);
      t_->resume();
      for (int i = 0; i < m_ && i < static_cast<int>(nearest.size()); i++) connect(p, nearest[i], layer);
    }
    if (level > top_) {
      entry_ = p;
      top_ = level;
    }
    return p;
  }

  // The up to `ef` nearest points the index finds for the query, nearest first.
  std::vector<int> search(double qx, double qy, int ef) {
    far_.assign(xs_.size(), -1.0);
    measured_ = 0;
    for (int layer = top_; layer >= 0; layer--) {
      marker_[layer] = planes_[layer].add(qx, qy, "q", "diamond");
      planes_[layer].mark(marker_[layer], "target");
    }
    std::vector<int> nearest = {entry_};
    for (int layer = top_; layer > 0; layer--) nearest = search_layer(qx, qy, nearest, 1, layer);
    return search_layer(qx, qy, nearest, ef, 0);
  }

 private:
  // The squared distance between two points of the index.
  double between(int a, int b) const {
    const double dx = xs_[a] - xs_[b];
    const double dy = ys_[a] - ys_[b];
    return dx * dx + dy * dy;
  }

  // Work out how far point p is from the query, unless this search has done so already.
  void measure(int p, double qx, double qy, int layer) {
    if (far_[p] >= 0.0) return;
    const double dx = xs_[p] - qx;
    const double dy = ys_[p] - qy;
    far_[p] = dx * dx + dy * dy;
    measured_++;
    planes_[layer].pair(marker_[layer], dot_[layer][p]);
    t_->set("distances measured", measured_);
  }

  // Is a nearer the query than b? Of two equally near, the one added first counts as nearer.
  bool nearer(int a, int b) const { return far_[a] < far_[b] || (far_[a] == far_[b] && a < b); }

  // Insert p into a list kept nearest first.
  void put_in_order(std::vector<int>& items, int p) const {
    int place = static_cast<int>(items.size());
    while (place > 0 && nearer(p, items[place - 1])) place--;
    items.insert(items.begin() + place, p);
  }

  // The up to `ef` nearest points to the query that a walk from `entries` finds in one layer, nearest first.
  //
  // `beam` holds the best found so far and `candidates` the points whose links are still to
  // be followed. With ef = 1 this is a greedy walk: move to a nearer neighbour until there is none.
  std::vector<int> search_layer(double qx, double qy, const std::vector<int>& entries, int ef, int layer) {
    TracedPlane& plane = planes_[layer];
    std::vector<bool> seen(xs_.size(), false);
    std::vector<int> beam;
    std::vector<int> candidates;
    for (int p : entries) {
      measure(p, qx, qy, layer);
      seen[p] = true;
      put_in_order(beam, p);
      put_in_order(candidates, p);
      plane.mark(dot_[layer][p], "frontier");
    }
    while (!candidates.empty()) {
      const int c = candidates.front();
      candidates.erase(candidates.begin());
      if (static_cast<int>(beam.size()) >= ef && nearer(beam.back(), c)) {
        break;  // every point still waiting is farther than the worst of the beam
      }
      plane.mark(dot_[layer][c], "active");
      for (int e : links_[layer][c]) {
        if (seen[e]) continue;
        seen[e] = true;
        measure(e, qx, qy, layer);
        if (static_cast<int>(beam.size()) < ef || nearer(e, beam.back())) {
          put_in_order(beam, e);
          put_in_order(candidates, e);
          plane.mark(dot_[layer][e], "frontier");
          if (static_cast<int>(beam.size()) > ef) {
            const int dropped = beam.back();
            beam.pop_back();
            if (dropped != c) plane.mark(dot_[layer][dropped], "visited");
          }
        } else {
          plane.mark(dot_[layer][e], "visited");
        }
      }
      const bool kept = std::find(beam.begin(), beam.end(), c) != beam.end();
      plane.mark(dot_[layer][c], kept ? "frontier" : "visited");
    }
    return beam;
  }

  // The top layer of a new point: one layer higher with probability 1/m, again and again.
  int toss_level() {
    int level = 0;
    while (level < static_cast<int>(planes_.size()) - 1 && prng_->next_int(m_) == 0) level++;
    return level;
  }

  int capacity(int layer) const { return layer == 0 ? 2 * m_ : m_; }

  void link(int a, int b, int layer) {
    links_[layer][a].push_back(b);
    links_[layer][b].push_back(a);
    planes_[layer].path(link_name(a, b), {{xs_[a], ys_[a]}, {xs_[b], ys_[b]}});
  }

  void unlink(int a, int b, int layer) {
    std::vector<int>& from_a = links_[layer][a];
    std::vector<int>& from_b = links_[layer][b];
    from_a.erase(std::find(from_a.begin(), from_a.end(), b));
    from_b.erase(std::find(from_b.begin(), from_b.end(), a));
    planes_[layer].path(link_name(a, b), {});
  }

  // Link the new point p to e. If e then has too many links, it gives up its longest one.
  void connect(int p, int e, int layer) {
    link(p, e, layer);
    if (static_cast<int>(links_[layer][e].size()) > capacity(layer)) {
      int longest = links_[layer][e][0];
      for (int other : links_[layer][e]) {
        if (between(e, other) >= between(e, longest)) longest = other;
      }
      unlink(e, longest, layer);
    }
  }

  Tracer* t_;
  int m_;
  int ef_construction_;
  Prng* prng_;
  std::vector<TracedPlane> planes_;
  std::vector<double> xs_;
  std::vector<double> ys_;
  std::vector<std::vector<std::vector<int>>> links_;  // links_[layer][p]: p's neighbours there
  std::vector<std::vector<int>> dot_;                 // dot_[layer][p]: p's number on that layer's plane
  int entry_ = -1;                                    // where every search starts: a point of the top layer in use
  int top_ = -1;                                      // the top layer in use
  std::vector<double> far_;  // squared distance from the query of the search in progress, or -1
  std::vector<int> marker_;  // the query's dot on each plane
  int measured_ = 0;
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "In the beam");
  t.legend("active", "Following its links");
  t.legend("visited", "Measured and passed over");
  t.legend("path", "Answer");
  t.legend("done", "True nearest, missed");
  t.legend("target", "Query");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Hnsw index(t, static_cast<int>(input["extent"].as_int()), static_cast<int>(input["layers"].as_int()),
             static_cast<int>(input["m"].as_int()), static_cast<int>(input["ef_construction"].as_int()), prng);
  for (const Json& point : input["points"].as_array()) index.insert(point[0].as_double(), point[1].as_double());
  t.set("points", index.size());
  if (index.entry() < 0) return;

  const double qx = input["query"][0].as_double();
  const double qy = input["query"][1].as_double();
  const int ef = static_cast<int>(input["ef"].as_int());
  t.set("ef", ef);
  const std::vector<int> found = index.search(qx, qy, ef);
  const int answer = found[0];
  index.plane(0).mark(index.dot(0, answer), "path");

  // Brute force for comparison: measure every point. Only a strictly nearer one counts as a miss.
  int truth = answer;
  for (int p = 0; p < index.size(); p++) {
    const double dp = (index.x(p) - qx) * (index.x(p) - qx) + (index.y(p) - qy) * (index.y(p) - qy);
    const double dt = (index.x(truth) - qx) * (index.x(truth) - qx) + (index.y(truth) - qy) * (index.y(truth) - qy);
    if (dp < dt) truth = p;
  }
  t.set("brute force measures", index.size());
  if (truth == answer) {
    t.note(name_of(answer) + " is the true nearest neighbour, found after measuring " + std::to_string(index.measured()) +
           " of " + std::to_string(index.size()) + " points");
  } else {
    index.plane(0).mark(index.dot(0, truth), "done");
    t.note("The search settled on " + name_of(answer) + ", but " + name_of(truth) +
           " is nearer: no link led from the beam to it");
  }
}

ALGOVIZ_TOPIC("language-models/hnsw", run)

}  // namespace
