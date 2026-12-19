// Shapley values: sharing out one prediction among the features that produced it.
//
// The features are added to a baseline one at a time, in some order, and each is credited with the amount the
// model's output moves when it joins. That amount depends on the order, so it is averaged over every ordering
// (or, as an estimate, over a few orderings drawn at random). A feature that has not joined yet is "absent":
// the model is given its baseline value instead of its real one.
#include <cmath>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Names = std::vector<std::string>;

const double SAME = 1e-9;  // two contributions closer than this are treated as equal

// A sum of products: output = bias + Σ weight·(the product of the inputs the term names).
struct Model {
  double bias;
  Vector weights;
  std::vector<std::vector<int>> members;

  explicit Model(const Json& spec) : bias(spec["bias"].as_double()) {
    for (const Json& term : spec["terms"].as_array()) {
      weights.push_back(term["weight"].as_double());
      members.push_back(term["of"].as_int_vector());
    }
  }

  double output(const Vector& x) const {
    double total = bias;
    for (std::size_t k = 0; k < weights.size(); k++) {
      double product = weights[k];
      for (int i : members[k]) product *= x[static_cast<std::size_t>(i)];
      total += product;
    }
    return total;
  }
};

bool holds(int coalition, int feature) { return ((coalition >> feature) & 1) == 1; }

// The model's output with the coalition's features at their real values and the rest at the baseline.
//
// A coalition is a set of features, held as a bit mask: bit i is set when feature i has joined.
double coalition_output(const Model& model, const Vector& point, const Vector& baseline, int coalition) {
  Vector mixed;
  for (std::size_t i = 0; i < point.size(); i++) {
    mixed.push_back(holds(coalition, static_cast<int>(i)) ? point[i] : baseline[i]);
  }
  return model.output(mixed);
}

std::string coalition_name(const Names& names, int coalition) {
  std::string text;
  for (std::size_t i = 0; i < names.size(); i++) {
    if (!holds(coalition, static_cast<int>(i))) continue;
    if (!text.empty()) text += "+";
    text += names[i];
  }
  return text.empty() ? "none" : text;
}

std::string ordering_name(const Names& names, const std::vector<int>& order) {
  std::string text;
  for (int i : order) {
    if (!text.empty()) text += ", ";
    text += names[static_cast<std::size_t>(i)];
  }
  return text;
}

std::vector<int> first_ordering(int count) {
  std::vector<int> order(static_cast<std::size_t>(count));
  std::iota(order.begin(), order.end(), 0);
  return order;
}

// Rearranges `order` into the next ordering in dictionary order; false if it was the last one.
bool next_ordering(std::vector<int>& order) {
  int i = static_cast<int>(order.size()) - 2;
  while (i >= 0 && order[static_cast<std::size_t>(i)] > order[static_cast<std::size_t>(i) + 1]) i--;
  if (i < 0) return false;
  std::size_t j = order.size() - 1;
  while (order[j] < order[static_cast<std::size_t>(i)]) j--;
  std::swap(order[static_cast<std::size_t>(i)], order[j]);
  std::size_t lo = static_cast<std::size_t>(i) + 1;
  std::size_t hi = order.size() - 1;
  while (lo < hi) {
    std::swap(order[lo], order[hi]);
    lo++;
    hi--;
  }
  return true;
}

// What each feature adds when the features join in this order, indexed by feature.
Vector contributions(const Vector& outputs, const std::vector<int>& order) {
  Vector gains(order.size(), 0.0);
  int coalition = 0;
  for (int feature : order) {
    const int joined = coalition | (1 << feature);
    gains[static_cast<std::size_t>(feature)] =
        outputs[static_cast<std::size_t>(joined)] - outputs[static_cast<std::size_t>(coalition)];
    coalition = joined;
  }
  return gains;
}

// The Shapley values: each feature's contribution averaged over every ordering.
Vector exact_values(const Vector& outputs, int count) {
  Vector totals(static_cast<std::size_t>(count), 0.0);
  std::vector<int> order = first_ordering(count);
  int orderings = 0;
  do {
    const Vector gains = contributions(outputs, order);
    for (std::size_t i = 0; i < totals.size(); i++) totals[i] += gains[i];
    orderings++;
  } while (next_ordering(order));
  for (double& total : totals) total /= orderings;
  return totals;
}

// Whether a and b always add the same amount to any coalition that holds neither of them.
bool interchangeable(const Vector& outputs, int count, int a, int b) {
  for (int coalition = 0; coalition < (1 << count); coalition++) {
    if (holds(coalition, a) || holds(coalition, b)) continue;
    const double with_a = outputs[static_cast<std::size_t>(coalition | (1 << a))];
    const double with_b = outputs[static_cast<std::size_t>(coalition | (1 << b))];
    if (std::fabs(with_a - with_b) > SAME) return false;
  }
  return true;
}

// The traced part: orderings are walked one at a time and the running averages kept.
struct Walk {
  Tracer& t;
  const Names& names;
  const Vector& outputs;
  TracedGrid& coalitions;
  TracedGrid orderings;
  TracedPlot chart;
  Vector totals;
  int seen = 0;
  bool order_matters = false;
  Vector first;

  Walk(Tracer& tracer, const Names& feature_names, const Vector& coalition_outputs, TracedGrid& coalition_table)
      : t(tracer),
        names(feature_names),
        outputs(coalition_outputs),
        coalitions(coalition_table),
        orderings(tracer.table("orderings", {}, feature_names)),
        chart(tracer.plot("running average", feature_names, "orderings so far", "average contribution")),
        totals(feature_names.size(), 0.0) {}

  // Adds the features in this order, crediting each with the change in output as it joins.
  void take(const std::vector<int>& order) {
    const int row = orderings.add_row(ordering_name(names, order));
    const Vector gains = contributions(outputs, order);
    int coalition = 0;
    for (int feature : order) {
      coalition |= 1 << feature;
      coalitions.mark(coalition, 0, "active");
      orderings.set_real(row, feature, gains[static_cast<std::size_t>(feature)]);
    }
    coalition = 0;
    for (int feature : order) {
      coalition |= 1 << feature;
      coalitions.mark(coalition, 0, "idle");
    }
    if (seen == 0) first = gains;
    seen++;
    for (std::size_t i = 0; i < names.size(); i++) {
      if (std::fabs(gains[i] - first[i]) > SAME) order_matters = true;
      totals[i] += gains[i];
      chart.add(names[i], seen, totals[i] / seen);
    }
    t.set("orderings", seen);
  }

  Vector averages() const {
    Vector values;
    for (double total : totals) values.push_back(total / seen);
    return values;
  }
};

void run(const Json& input, Tracer& t) {
  Names names;
  for (const Json& name : input["features"].as_array()) names.push_back(name.as_string());
  const int count = static_cast<int>(names.size());
  Vector point;
  for (const Json& value : input["point"].as_array()) point.push_back(value.as_double());
  Vector baseline;
  for (const Json& value : input["baseline"].as_array()) baseline.push_back(value.as_double());
  const Model model(input["model"]);
  const int samples = static_cast<int>(input["samples"].as_int());
  t.legend("active", "Coalitions this ordering passes through");
  t.legend("done", "Interchangeable features");
  t.legend("target", "Furthest from the exact value");

  const Names columns = samples > 0 ? Names{"value here", "baseline", "estimate", "exact"}
                                    : Names{"value here", "baseline", "Shapley value"};
  TracedGrid features = t.table("features", names, columns);
  for (int i = 0; i < count; i++) {
    features.set_real(i, 0, point[static_cast<std::size_t>(i)]);
    features.set_real(i, 1, baseline[static_cast<std::size_t>(i)]);
  }

  // The model is run once for every coalition: members at their real values, the rest at the baseline.
  Names coalition_names;
  for (int coalition = 0; coalition < (1 << count); coalition++) {
    coalition_names.push_back(coalition_name(names, coalition));
  }
  TracedGrid coalitions = t.table("coalitions", coalition_names, {"model output"});
  Vector outputs;
  for (int coalition = 0; coalition < (1 << count); coalition++) {
    outputs.push_back(coalition_output(model, point, baseline, coalition));
    coalitions.set_real(coalition, 0, outputs.back());
  }
  const double gap = outputs.back() - outputs[0];
  t.set("baseline output", outputs[0]);
  t.set("prediction", outputs.back());
  t.set("prediction - baseline output", gap);
  t.note("Each ordering adds the features to the baseline one at a time; a feature is credited with the change in "
         "output when it joins");

  Walk walk(t, names, outputs, coalitions);
  if (samples > 0) {
    Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
    for (int n = 0; n < samples; n++) {
      std::vector<int> order = first_ordering(count);
      prng.shuffle(order);
      walk.take(order);
    }
  } else {
    std::vector<int> order = first_ordering(count);
    do {
      walk.take(order);
    } while (next_ordering(order));
  }

  const Vector values = walk.averages();
  double total = 0.0;
  for (int i = 0; i < count; i++) {
    features.set_real(i, 2, values[static_cast<std::size_t>(i)]);
    total += values[static_cast<std::size_t>(i)];
  }
  t.set("sum of values", total);

  if (samples > 0) {
    const Vector exact = exact_values(outputs, count);
    std::size_t worst = 0;
    for (std::size_t i = 0; i < exact.size(); i++) {
      features.set_real(static_cast<int>(i), 3, exact[i]);
      if (std::fabs(values[i] - exact[i]) > std::fabs(values[worst] - exact[worst])) worst = i;
    }
    const double error = std::fabs(values[worst] - exact[worst]);
    t.set("largest error", error);
    if (error > SAME) {
      features.mark(static_cast<int>(worst), 2, "target");
      t.note(std::to_string(samples) +
             " sampled orderings still add up to the gap exactly, because every single ordering does; the split "
             "between features is what is off, most for " +
             names[worst]);
    } else {
      t.note(std::to_string(samples) + " sampled orderings happen to give the exact values here");
    }
    return;
  }

  bool twins = false;
  for (int a = 0; a < count; a++) {
    for (int b = a + 1; b < count; b++) {
      if (interchangeable(outputs, count, a, b) && std::fabs(values[static_cast<std::size_t>(a)]) > SAME) {
        features.mark(a, 2, "done");
        features.mark(b, 2, "done");
        twins = true;
        t.note(names[static_cast<std::size_t>(a)] + " and " + names[static_cast<std::size_t>(b)] +
               " add the same amount to every coalition that has neither, so they get equal credit");
      }
    }
  }
  if (!walk.order_matters) {
    t.note("Every ordering gives each feature the same contribution: with no interactions in the model, order does "
           "not matter");
  } else if (!twins) {
    t.note("What a feature adds depends on who joined before it; its Shapley value is the average over all " +
           std::to_string(walk.seen) + " orderings");
  }
  if (std::fabs(total - gap) <= SAME) {
    t.note("The values add up to the prediction minus the baseline output: nothing is left over and nothing is "
           "counted twice");
  }
}

ALGOVIZ_TOPIC("machine-learning/shapley-values", run)

}  // namespace
