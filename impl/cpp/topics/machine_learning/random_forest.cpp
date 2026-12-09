// Random forest: grow several small decision trees, each on its own resample of the data and its own random features, and let them vote.
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char* const AXES[] = {"x", "y"};

// What one node of a tree does: the test `axis < threshold`, or in a leaf (axis -1) only a prediction.
struct Rule {
  int axis;
  double threshold;
  int prediction;
};

// The part of the plane that reaches a node.
struct Box {
  double x_low;
  double x_high;
  double y_low;
  double y_high;
};

using Line = std::vector<std::pair<double, double>>;

int sum(const std::vector<int>& counts) {
  int total = 0;
  for (int count : counts) total += count;
  return total;
}

// Gini impurity: the chance that two points drawn at random from the node are of different classes.
double gini(const std::vector<int>& counts) {
  const int total = sum(counts);
  double impurity = 1.0;
  for (int count : counts) {
    const double share = static_cast<double>(count) / total;
    impurity -= share * share;
  }
  return impurity;
}

// The class with the most votes or points; the earliest of several equally common.
int majority(const std::vector<int>& counts) {
  int best = 0;
  for (int c = 0; c < static_cast<int>(counts.size()); c++) {
    if (counts[c] > counts[best]) best = c;
  }
  return best;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::floor(std::fabs(value) * 100.0 + 0.5));
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// The two ends of the line `axis = threshold` where it crosses the box.
Line boundary(int axis, double threshold, const Box& box) {
  if (axis == 0) return {{threshold, box.y_low}, {threshold, box.y_high}};
  return {{box.x_low, threshold}, {box.x_high, threshold}};
}

Line outline(const Box& box) {
  return {{box.x_low, box.y_low}, {box.x_high, box.y_low}, {box.x_high, box.y_high}, {box.x_low, box.y_high}};
}

// Classification trees over points of the plane, each grown on a bootstrap sample with one random feature per split.
class Forest {
 public:
  Forest(TracedPlane& plane, TracedNodes& nodes, Tracer& t, std::vector<int> points, std::vector<int> labels, int max_depth,
         Prng& prng)
      : plane_(plane),
        nodes_(nodes),
        t_(t),
        points_(std::move(points)),
        labels_(std::move(labels)),
        classes_(*std::max_element(labels_.begin(), labels_.end()) + 1),
        max_depth_(max_depth),
        prng_(prng) {}

  int classes() const { return classes_; }
  TracedNode* root(int k) const { return roots_[static_cast<std::size_t>(k)]; }

  // The node that gathers the trees' votes is not a test.
  void add_vote_node() { rules_.push_back({-1, 0.0, 0}); }

  // Grow one more tree on a bootstrap sample: n points drawn at random with replacement. Returns which were drawn.
  std::vector<bool> plant(TracedNode* vote, const Box& whole) {
    const int n = static_cast<int>(points_.size());
    std::vector<int> sample;
    for (int k = 0; k < n; k++) sample.push_back(prng_.next_int(n));
    std::vector<bool> drawn(points_.size(), false);
    for (int i : sample) drawn[static_cast<std::size_t>(i)] = true;
    // Points never drawn are "out of bag": this tree does not see them.
    std::vector<int> out;
    for (int i = 0; i < n; i++) {
      if (!drawn[static_cast<std::size_t>(i)]) out.push_back(points_[i]);
    }
    plane_.mark_all(points_, "idle");
    plane_.mark_all(out, "rejected");
    t_.set("out of bag", static_cast<int>(out.size()));
    lines_.clear();
    TracedNode* root = grow(sample, whole, 0, vote, "tree " + std::to_string(roots_.size() + 1));
    roots_.push_back(root);
    plane_.path("region", {});
    for (const std::string& name : lines_) plane_.path(name, {});
    return drawn;
  }

  // Walk one tree from its root to a leaf, going left whenever the node's test passes. A `name` shows the walk.
  int predict_tree(TracedNode* root, double x, double y, const std::string& name = "") {
    TracedNode* node = root;
    while (true) {
      if (!name.empty()) nodes_.pointer(name, node);
      const Rule& rule = rules_[static_cast<std::size_t>(node->id())];
      if (rule.axis < 0) return rule.prediction;
      const double value = rule.axis == 0 ? x : y;
      node = value < rule.threshold ? node->left() : node->right();
    }
  }

  // The fraction of the trees so far that vote for class 2 at (x, y).
  double share(double x, double y) {
    int votes = 0;
    for (TracedNode* root : roots_) {
      if (predict_tree(root, x, y) == 1) votes++;
    }
    return static_cast<double>(votes) / static_cast<double>(roots_.size());
  }

 private:
  double coordinate(int i, int axis) const { return axis == 0 ? plane_.x(points_[i]) : plane_.y(points_[i]); }

  // How many of the points belong to each class, counting a point drawn twice twice.
  std::vector<int> count(const std::vector<int>& members) const {
    std::vector<int> counts(static_cast<std::size_t>(classes_), 0);
    for (int i : members) counts[labels_[i]]++;
    return counts;
  }

  // The threshold on one axis, halfway between two neighbouring values, that leaves the purest two sides.
  // Of equally good thresholds the lowest wins. Nothing if every point has the same value on this axis.
  std::optional<double> best_threshold(const std::vector<int>& members, int axis) const {
    std::vector<double> values;
    for (int i : members) values.push_back(coordinate(i, axis));
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    std::optional<double> best;
    double best_impurity = 0.0;
    for (std::size_t k = 0; k + 1 < values.size(); k++) {
      const double threshold = (values[k] + values[k + 1]) / 2.0;
      std::vector<int> below;
      std::vector<int> above;
      for (int i : members) (coordinate(i, axis) < threshold ? below : above).push_back(i);
      const std::vector<int> low = count(below);
      const std::vector<int> high = count(above);
      const double impurity = (sum(low) * gini(low) + sum(high) * gini(high)) / static_cast<double>(members.size());
      if (!best || impurity < best_impurity) {
        best = threshold;
        best_impurity = impurity;
      }
    }
    return best;
  }

  TracedNode* leaf(const std::vector<int>& members, const std::vector<int>& counts, int prediction) {
    const int size = static_cast<int>(members.size());
    TracedNode* node = nodes_.create(size, std::to_string(prediction + 1));
    node->note(std::to_string(counts[prediction]) + " of " + std::to_string(size));
    node->mark("done");
    rules_.push_back({-1, 0.0, prediction});
    return node;
  }

  // Build the subtree for the sample `members`, which all lie in `box`, and hang it under `parent`.
  TracedNode* grow(const std::vector<int>& members, const Box& box, int depth, TracedNode* parent, const std::string& side) {
    const int size = static_cast<int>(members.size());
    t_.enter("grow", {{"depth", depth}, {"points", size}});
    plane_.path("region", outline(box), true, std::string("active"));
    const std::vector<int> counts = count(members);
    const int prediction = majority(counts);
    int axis = 0;
    std::optional<double> threshold;
    if (counts[prediction] < size && depth < max_depth_) {
      // The random part of a random forest: this split may only look at one feature, drawn at random.
      axis = prng_.next_int(2);
      t_.set("feature", AXES[axis]);
      threshold = best_threshold(members, axis);
    }
    if (!threshold) {
      TracedNode* node = leaf(members, counts, prediction);
      parent->set_child(side, node);
      t_.exit();
      return node;
    }

    const std::string test = std::string(AXES[axis]) + " < " + decimal(*threshold);
    TracedNode* node = nodes_.create(size, test);
    rules_.push_back({axis, *threshold, prediction});
    parent->set_child(side, node);
    const std::string name = "tree " + std::to_string(roots_.size() + 1) + ": " + test;
    lines_.push_back(name);
    plane_.path(name, boundary(axis, *threshold, box));

    std::vector<int> below;
    std::vector<int> above;
    for (int i : members) (coordinate(i, axis) < *threshold ? below : above).push_back(i);
    if (axis == 0) {
      grow(below, {box.x_low, *threshold, box.y_low, box.y_high}, depth + 1, node, "left");
      grow(above, {*threshold, box.x_high, box.y_low, box.y_high}, depth + 1, node, "right");
    } else {
      grow(below, {box.x_low, box.x_high, box.y_low, *threshold}, depth + 1, node, "left");
      grow(above, {box.x_low, box.x_high, *threshold, box.y_high}, depth + 1, node, "right");
    }
    t_.exit();
    return node;
  }

  TracedPlane& plane_;
  TracedNodes& nodes_;
  Tracer& t_;
  std::vector<int> points_;
  std::vector<int> labels_;
  int classes_;
  int max_depth_;
  Prng& prng_;
  std::vector<Rule> rules_;  // indexed by node id
  std::vector<TracedNode*> roots_;
  std::vector<std::string> lines_;  // the split lines of the tree being grown
};

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  std::vector<int> labels;
  for (const Json& item : input["points"].as_array()) {
    const int label = static_cast<int>(item[2].as_int());
    const int point = plane.add(item[0].as_double(), item[1].as_double());
    plane.group(point, label);
    points.push_back(point);
    labels.push_back(label);
  }
  const int trees = static_cast<int>(input["trees"].as_int());
  TracedNodes nodes = t.nodes("forest", "tree");
  const Json::Array& queries = input["queries"].as_array();
  std::vector<std::string> rows;
  for (std::size_t q = 0; q < queries.size(); q++) rows.push_back("query " + std::to_string(q + 1));
  std::vector<std::string> columns;
  for (int k = 0; k < trees; k++) columns.push_back("tree " + std::to_string(k + 1));
  columns.emplace_back("forest");
  TracedGrid votes = t.table("votes", rows, columns);
  const int max_depth = static_cast<int>(input["max_depth"].as_int());
  t.set("depth limit", max_depth);

  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Forest forest(plane, nodes, t, points, labels, max_depth, prng);
  TracedNode* vote = nodes.create(trees, "vote");
  forest.add_vote_node();
  const Box whole{plane.x_min(), plane.x_max(), plane.y_min(), plane.y_max()};
  std::vector<std::vector<bool>> in_bag;
  for (int k = 0; k < trees; k++) {
    t.set("tree", k + 1);
    in_bag.push_back(forest.plant(vote, whole));
    plane.set_field(21, 21, [&forest](double x, double y) { return forest.share(x, y); });
  }
  plane.mark_all(points, "idle");
  t.set("feature", Json());

  // Each point is judged by the trees that never saw it: an honest estimate of the error on new data.
  int wrong = 0;
  int judged = 0;
  for (int i = 0; i < static_cast<int>(points.size()); i++) {
    std::vector<int> ballot(static_cast<std::size_t>(forest.classes()), 0);
    for (int k = 0; k < trees; k++) {
      if (!in_bag[static_cast<std::size_t>(k)][static_cast<std::size_t>(i)]) {
        ballot[forest.predict_tree(forest.root(k), plane.x(points[i]), plane.y(points[i]))]++;
      }
    }
    if (sum(ballot) > 0) {
      judged++;
      if (majority(ballot) != labels[i]) wrong++;
    }
  }
  t.set("out of bag", Json());
  t.set("out-of-bag errors", std::to_string(wrong) + " of " + std::to_string(judged));

  for (int q = 0; q < static_cast<int>(queries.size()); q++) {
    const double x = queries[static_cast<std::size_t>(q)][0].as_double();
    const double y = queries[static_cast<std::size_t>(q)][1].as_double();
    const int query = plane.add(x, y, "query " + std::to_string(q + 1), "diamond");
    std::vector<int> ballot(static_cast<std::size_t>(forest.classes()), 0);
    for (int k = 0; k < trees; k++) {
      const int choice = forest.predict_tree(forest.root(k), x, y, "query");
      votes.set(q, k, choice + 1);
      ballot[choice]++;
    }
    const int winner = majority(ballot);
    votes.set(q, trees, winner + 1);
    votes.mark(q, trees, "done");
    plane.group(query, winner);
  }
  if (!queries.empty()) nodes.drop("query");
}

ALGOVIZ_TOPIC("machine-learning/random-forest", run)

}  // namespace
