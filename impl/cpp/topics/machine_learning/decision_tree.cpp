// Decision tree: classify points by asking one "is this coordinate below that threshold?" question after another.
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

// What one node of the tree does: the test `axis < threshold`, or in a leaf (axis -1) only a prediction.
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

// The class with the most points; the earliest of several equally common.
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

// A classification tree over points of the plane, grown greedily by Gini impurity.
class DecisionTree {
 public:
  DecisionTree(TracedPlane& plane, TracedNodes& tree, Tracer& t, std::vector<int> points, std::vector<int> labels,
               int max_depth)
      : plane_(plane),
        tree_(tree),
        t_(t),
        points_(std::move(points)),
        labels_(std::move(labels)),
        classes_(*std::max_element(labels_.begin(), labels_.end()) + 1),
        max_depth_(max_depth) {}

  // Build the subtree for the points `members`, which all lie in `box`, and hang it under `parent`.
  TracedNode* grow(const std::vector<int>& members, const Box& box, int depth, TracedNode* parent, const std::string& side) {
    const int size = static_cast<int>(members.size());
    t_.enter("grow", {{"depth", depth}, {"points", size}});
    plane_.path("region", outline(box), true, std::string("active"));
    const std::vector<int> counts = count(members);
    const int prediction = majority(counts);
    std::optional<Rule> split;
    if (counts[prediction] < size && depth < max_depth_) split = best_split(members, box);

    if (!split) {
      // A leaf: every point that arrives here is given the class most common among the training points.
      TracedNode* node = tree_.create(size, std::to_string(prediction + 1));
      node->note(std::to_string(counts[prediction]) + " of " + std::to_string(size));
      node->mark("done");
      rules_.push_back({-1, 0.0, prediction});
      if (parent != nullptr) parent->set_child(side, node);
      t_.exit();
      return node;
    }

    const std::string test = std::string(AXES[split->axis]) + " < " + decimal(split->threshold);
    TracedNode* node = tree_.create(size, test);
    rules_.push_back({split->axis, split->threshold, prediction});
    if (parent != nullptr) parent->set_child(side, node);
    splits_++;
    plane_.path("split " + std::to_string(splits_) + ": " + test, boundary(split->axis, split->threshold, box));

    // Points that pass the test go left, the rest go right, and each side is grown on its own.
    std::vector<int> below;
    std::vector<int> above;
    for (int i : members) (coordinate(i, split->axis) < split->threshold ? below : above).push_back(i);
    if (split->axis == 0) {
      grow(below, {box.x_low, split->threshold, box.y_low, box.y_high}, depth + 1, node, "left");
      grow(above, {split->threshold, box.x_high, box.y_low, box.y_high}, depth + 1, node, "right");
    } else {
      grow(below, {box.x_low, box.x_high, box.y_low, split->threshold}, depth + 1, node, "left");
      grow(above, {box.x_low, box.x_high, split->threshold, box.y_high}, depth + 1, node, "right");
    }
    t_.exit();
    return node;
  }

  // Walk from the root to a leaf, going left whenever the node's test passes. A `name` shows the walk.
  int predict(TracedNode* root, double x, double y, const std::string& name = "") {
    TracedNode* node = root;
    while (true) {
      if (!name.empty()) tree_.pointer(name, node);
      const Rule& rule = rules_[static_cast<std::size_t>(node->id())];
      if (rule.axis < 0) return rule.prediction;
      const double value = rule.axis == 0 ? x : y;
      node = value < rule.threshold ? node->left() : node->right();
    }
  }

  // How many of the training points the tree gets wrong.
  int training_errors(TracedNode* root) {
    int wrong = 0;
    for (int i = 0; i < static_cast<int>(points_.size()); i++) {
      if (predict(root, coordinate(i, 0), coordinate(i, 1)) != labels_[i]) wrong++;
    }
    return wrong;
  }

 private:
  double coordinate(int i, int axis) const { return axis == 0 ? plane_.x(points_[i]) : plane_.y(points_[i]); }

  // How many of the points belong to each class.
  std::vector<int> count(const std::vector<int>& members) const {
    std::vector<int> counts(static_cast<std::size_t>(classes_), 0);
    for (int i : members) counts[labels_[i]]++;
    return counts;
  }

  // Try a threshold halfway between each two neighbouring values on each axis and keep the purest split.
  //
  // The impurity of a split is the Gini impurity of its two sides, weighted by their sizes.
  // Of equally good splits the first one tried wins. Nothing if every point is in the same place.
  std::optional<Rule> best_split(const std::vector<int>& members, const Box& box) {
    std::optional<Rule> best;
    double best_impurity = 0.0;
    for (int axis = 0; axis < 2; axis++) {
      std::vector<double> values;
      for (int i : members) values.push_back(coordinate(i, axis));
      std::sort(values.begin(), values.end());
      values.erase(std::unique(values.begin(), values.end()), values.end());
      for (std::size_t k = 0; k + 1 < values.size(); k++) {
        const double threshold = (values[k] + values[k + 1]) / 2.0;
        std::vector<int> below;
        std::vector<int> above;
        for (int i : members) (coordinate(i, axis) < threshold ? below : above).push_back(i);
        const std::vector<int> low = count(below);
        const std::vector<int> high = count(above);
        const double impurity = (sum(low) * gini(low) + sum(high) * gini(high)) / static_cast<double>(members.size());
        plane_.path("candidate", boundary(axis, threshold, box));
        t_.set("impurity", impurity);
        if (!best || impurity < best_impurity) {
          best = Rule{axis, threshold, -1};
          best_impurity = impurity;
          plane_.path("best so far", boundary(axis, threshold, box), false, std::string("path"));
        }
      }
    }
    if (best) {
      plane_.path("candidate", {});
      plane_.path("best so far", {});
      t_.set("impurity", best_impurity);
    }
    return best;
  }

  TracedPlane& plane_;
  TracedNodes& tree_;
  Tracer& t_;
  std::vector<int> points_;
  std::vector<int> labels_;
  int classes_;
  int max_depth_;
  std::vector<Rule> rules_;  // indexed by node id
  int splits_ = 0;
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
  TracedNodes tree = t.nodes("tree", "tree");
  const int max_depth = static_cast<int>(input["max_depth"].as_int());
  t.set("depth limit", max_depth);

  std::vector<int> everything;
  for (int i = 0; i < static_cast<int>(points.size()); i++) everything.push_back(i);
  DecisionTree model(plane, tree, t, points, labels, max_depth);
  const Box whole{plane.x_min(), plane.x_max(), plane.y_min(), plane.y_max()};
  TracedNode* root = model.grow(everything, whole, 0, nullptr, "");
  plane.path("region", {});
  t.set("impurity", Json());
  t.set("training errors", model.training_errors(root));

  const Json& queries = input["queries"];
  for (const Json& at : queries.as_array()) {
    const int query = plane.add(at[0].as_double(), at[1].as_double(), "query", "diamond");
    const int answer = model.predict(root, at[0].as_double(), at[1].as_double(), "query");
    plane.group(query, answer);
  }
  if (queries.size() > 0) tree.drop("query");
}

ALGOVIZ_TOPIC("machine-learning/decision-tree", run)

}  // namespace
