// A van Emde Boas tree: a set of integers below u split into sqrt(u) clusters of sqrt(u), plus a summary of which clusters are in use, so insert and successor take O(log log u).
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// One van Emde Boas structure over the universe 0..u-1, u = 2, 4, 16, 256, ...
//
// Its box shows its minimum and maximum (one number if they are equal, none if it is empty).
// The minimum is kept only here; every other value x is also in cluster high(x), as low(x).
// The summary is a structure over 0..sqrt(u)-1 holding the numbers of the clusters in use.
// Clusters and the summary are made the first time something goes into them.
struct Veb {
  Veb(TracedNodes& nodes, int universe) : u(universe), box(nodes.create_keys({})) {
    while (root_u * root_u < u) root_u *= root_u;  // sqrt(u): u is 2 to the power of a power of two
    box->note("u=" + std::to_string(u));
    if (u > 2) clusters.resize(static_cast<std::size_t>(root_u));
  }

  bool empty() const { return box->key_count() == 0; }
  int minimum() { return box->key(0); }
  int maximum() { return box->key(box->key_count() - 1); }
  void set_min_max(int lo, int hi) { box->set_keys(lo == hi ? std::vector<int>{lo} : std::vector<int>{lo, hi}); }

  int high(int x) const { return x / root_u; }  // which cluster x belongs to
  int low(int x) const { return x % root_u; }   // where x is within its cluster
  int index(int high, int low) const { return high * root_u + low; }

  int u;
  int root_u = 2;
  TracedNode* box;
  std::unique_ptr<Veb> summary;
  std::vector<std::unique_ptr<Veb>> clusters;
};

class VanEmdeBoasTree {
 public:
  VanEmdeBoasTree(Tracer& t, int universe) : t_(t), nodes_(t.nodes("tree", "tree")) {
    root_ = std::make_unique<Veb>(nodes_, universe);
    nodes_.pointer("root", root_->box);
  }

  void insert(int x) {
    clear_marks();
    t_.note("Insert " + std::to_string(x));
    insert(*root_, x);
  }

  // The smallest value in the set that is larger than x, or nothing.
  std::optional<int> successor(int x) {
    clear_marks();
    t_.note("Successor of " + std::to_string(x));
    std::optional<int> found = successor(*root_, x);
    if (found) {
      t_.set("successor", *found);
    } else {
      t_.set("successor", "none");
    }
    return found;
  }

 private:
  void insert(Veb& v, int x) {
    visit(v);
    if (v.empty()) {
      v.set_min_max(x, x);  // an empty structure takes x as its minimum and maximum, and nothing below changes
      return;
    }
    int lo = v.minimum();
    int hi = v.maximum();
    if (x == lo || x == hi) return;  // already in the set
    if (x < lo) {
      t_.note(std::to_string(x) + " is the new minimum here; the old minimum, " + std::to_string(lo) +
              ", goes down instead");
      v.set_min_max(x, hi);
      x = lo;
    }
    if (v.u > 2) {
      int h = v.high(x);
      Veb& cluster = cluster_of(v, h);
      if (cluster.empty()) {
        // The only recursive call that does real work: the cluster's own insert is O(1).
        t_.note(std::to_string(x) + " goes to cluster " + std::to_string(h) + " as " + std::to_string(v.low(x)) +
                ". The cluster is empty: record " + std::to_string(h) + " in the summary");
        insert(summary_of(v), h);
        visit(cluster);
        cluster.set_min_max(v.low(x), v.low(x));
      } else {
        t_.note(std::to_string(x) + " goes to cluster " + std::to_string(h) + " as " + std::to_string(v.low(x)));
        insert(cluster, v.low(x));
      }
    }
    if (x > hi) {
      int lowest = v.minimum();
      v.set_min_max(lowest, x);
    }
  }

  // Cluster h of v, made now if it has never been used.
  Veb& cluster_of(Veb& v, int h) {
    std::unique_ptr<Veb>& cluster = v.clusters[static_cast<std::size_t>(h)];
    if (!cluster) {
      cluster = std::make_unique<Veb>(nodes_, v.root_u);
      v.box->set_child("c" + std::to_string(h), cluster->box);
    }
    return *cluster;
  }

  Veb& summary_of(Veb& v) {
    if (!v.summary) {
      v.summary = std::make_unique<Veb>(nodes_, v.root_u);
      v.box->set_child("summary", v.summary->box);
    }
    return *v.summary;
  }

  std::optional<int> successor(Veb& v, int x) {
    visit(v);
    if (v.empty()) return std::nullopt;
    if (v.u == 2) {
      if (x == 0 && v.maximum() == 1) return 1;
      return std::nullopt;
    }
    int lo = v.minimum();
    if (x < lo) {
      t_.note(std::to_string(x) + " is below the minimum here: the answer is the minimum, " + std::to_string(lo));
      return lo;
    }
    int h = v.high(x);
    int l = v.low(x);
    Veb* cluster = v.clusters[static_cast<std::size_t>(h)].get();
    if (cluster != nullptr && !cluster->empty()) {
      visit(*cluster);
      if (l < cluster->maximum()) {
        // The answer is in x's own cluster: one recursive call, and the summary is not needed.
        t_.note(std::to_string(x) + " is " + std::to_string(l) + " in cluster " + std::to_string(h) +
                ", below the cluster's maximum: look inside the cluster");
        std::optional<int> offset = successor(*cluster, l);
        return v.index(h, *offset);
      }
    }
    // Otherwise it is the minimum of the next cluster in use, which the summary knows.
    t_.note("Nothing after " + std::to_string(x) + " in cluster " + std::to_string(h) +
            ": ask the summary for the next cluster in use");
    if (!v.summary) return std::nullopt;
    std::optional<int> next_cluster = successor(*v.summary, h);
    if (!next_cluster) return std::nullopt;
    Veb& next = *v.clusters[static_cast<std::size_t>(*next_cluster)];
    visit(next);
    t_.note("The answer is the minimum of cluster " + std::to_string(*next_cluster));
    int offset = next.minimum();
    return v.index(*next_cluster, offset);
  }

  void visit(Veb& v) {
    if (std::find(marked_.begin(), marked_.end(), v.box) == marked_.end()) {
      v.box->mark("active");
      marked_.push_back(v.box);
    }
  }

  void clear_marks() {
    for (TracedNode* box : marked_) {
      box->mark("idle");
    }
    marked_.clear();
  }

  Tracer& t_;
  TracedNodes nodes_;
  std::unique_ptr<Veb> root_;
  std::vector<TracedNode*> marked_;  // boxes the last operation visited
};

void apply(VanEmdeBoasTree& tree, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "insert") {
    tree.insert(static_cast<int>(operation[1].as_int()));
  } else if (name == "successor") {
    tree.successor(static_cast<int>(operation[1].as_int()));
  }
}

void run(const Json& input, Tracer& t) {
  VanEmdeBoasTree tree(t, static_cast<int>(input["universe"].as_int()));
  for (const Json& operation : input["operations"].as_array()) {
    apply(tree, operation);
  }
}

ALGOVIZ_TOPIC("trees/van-emde-boas-tree", run)

}  // namespace
