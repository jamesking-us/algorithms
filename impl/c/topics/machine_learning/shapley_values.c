// Shapley values: sharing out one prediction among the features that produced it.
//
// The features are added to a baseline one at a time, in some order, and each is credited with the amount the
// model's output moves when it joins. That amount depends on the order, so it is averaged over every ordering
// (or, as an estimate, over a few orderings drawn at random). A feature that has not joined yet is "absent":
// the model is given its baseline value instead of its real one.
#include "algoviz/topic.h"

static const double SAME = 1e-9;  // two contributions closer than this are treated as equal

// A sum of products: output = bias + Σ weight·(the product of the inputs the term names).
typedef struct {
  double bias;
  int terms;
  double *weights;
  int **members;
  int *sizes;
} Model;

static Model new_model(const AvJson *spec) {
  const AvJson *terms = av_get(spec, "terms");
  const int count = av_len(terms);
  Model model = {av_get_real(spec, "bias"), count, AV_NEW(double, count), AV_NEW(int *, count), AV_NEW(int, count)};
  for (int k = 0; k < count; k++) {
    const AvJson *term = av_at(terms, k);
    model.weights[k] = av_get_real(term, "weight");
    model.members[k] = av_as_ints(av_get(term, "of"));
    model.sizes[k] = av_len(av_get(term, "of"));
  }
  return model;
}

static double output_of(const Model *model, const double *x) {
  double total = model->bias;
  for (int k = 0; k < model->terms; k++) {
    double product = model->weights[k];
    for (int m = 0; m < model->sizes[k]; m++) product *= x[model->members[k][m]];
    total += product;
  }
  return total;
}

static bool holds(int coalition, int feature) { return ((coalition >> feature) & 1) == 1; }

// The model's output with the coalition's features at their real values and the rest at the baseline.
//
// A coalition is a set of features, held as a bit mask: bit i is set when feature i has joined.
static double coalition_output(const Model *model, const double *point, const double *baseline, int count,
                               int coalition) {
  double *mixed = AV_NEW(double, count);
  for (int i = 0; i < count; i++) mixed[i] = holds(coalition, i) ? point[i] : baseline[i];
  return output_of(model, mixed);
}

static const char *coalition_name(const char *const *names, int count, int coalition) {
  const char *text = "";
  for (int i = 0; i < count; i++) {
    if (!holds(coalition, i)) continue;
    text = av_format("%s%s%s", text, text[0] ? "+" : "", names[i]);
  }
  return text[0] ? text : "none";
}

static const char *ordering_name(const char *const *names, const int *order, int count) {
  const char *text = "";
  for (int k = 0; k < count; k++) text = av_format("%s%s%s", text, text[0] ? ", " : "", names[order[k]]);
  return text;
}

static int *first_ordering(int count) {
  int *order = AV_NEW(int, count > 0 ? count : 1);
  for (int i = 0; i < count; i++) order[i] = i;
  return order;
}

// Rearranges `order` into the next ordering in dictionary order; false if it was the last one.
static bool next_ordering(int *order, int count) {
  int i = count - 2;
  while (i >= 0 && order[i] > order[i + 1]) i--;
  if (i < 0) return false;
  int j = count - 1;
  while (order[j] < order[i]) j--;
  int swap = order[i];
  order[i] = order[j];
  order[j] = swap;
  int lo = i + 1;
  int hi = count - 1;
  while (lo < hi) {
    swap = order[lo];
    order[lo] = order[hi];
    order[hi] = swap;
    lo++;
    hi--;
  }
  return true;
}

// What each feature adds when the features join in this order, indexed by feature.
static double *contributions(const double *outputs, const int *order, int count) {
  double *gains = AV_NEW(double, count > 0 ? count : 1);
  int coalition = 0;
  for (int k = 0; k < count; k++) {
    const int feature = order[k];
    const int joined = coalition | (1 << feature);
    gains[feature] = outputs[joined] - outputs[coalition];
    coalition = joined;
  }
  return gains;
}

// The Shapley values: each feature's contribution averaged over every ordering.
static double *exact_values(const double *outputs, int count) {
  double *totals = AV_NEW(double, count > 0 ? count : 1);
  int *order = first_ordering(count);
  int orderings = 0;
  do {
    const double *gains = contributions(outputs, order, count);
    for (int i = 0; i < count; i++) totals[i] += gains[i];
    orderings++;
  } while (next_ordering(order, count));
  for (int i = 0; i < count; i++) totals[i] /= orderings;
  return totals;
}

// Whether a and b always add the same amount to any coalition that holds neither of them.
static bool interchangeable(const double *outputs, int count, int a, int b) {
  for (int coalition = 0; coalition < (1 << count); coalition++) {
    if (holds(coalition, a) || holds(coalition, b)) continue;
    const double with_a = outputs[coalition | (1 << a)];
    const double with_b = outputs[coalition | (1 << b)];
    if (fabs(with_a - with_b) > SAME) return false;
  }
  return true;
}

// The traced part: orderings are walked one at a time and the running averages kept.
typedef struct {
  AvTracer *t;
  const char *const *names;
  int count;
  const double *outputs;
  AvGrid *coalitions;
  AvGrid *orderings;
  AvPlot *chart;
  double *totals;
  int seen;
  bool order_matters;
  const double *first;
} Walk;

static Walk new_walk(AvTracer *t, const char *const *names, int count, const double *outputs, AvGrid *coalitions) {
  static const char *const no_rows[1] = {NULL};
  Walk walk = {t, names, count, outputs, coalitions, NULL, NULL, AV_NEW(double, count > 0 ? count : 1), 0, false, NULL};
  walk.orderings = av_table(t, "orderings", no_rows, 0, names, count);
  walk.chart = av_plot(t, "running average", names, count, "orderings so far", "average contribution");
  return walk;
}

// Adds the features in this order, crediting each with the change in output as it joins.
static void take(Walk *walk, const int *order) {
  const int count = walk->count;
  const int row = av_grid_add_row(walk->orderings, ordering_name(walk->names, order, count));
  const double *gains = contributions(walk->outputs, order, count);
  int coalition = 0;
  for (int k = 0; k < count; k++) {
    const int feature = order[k];
    coalition |= 1 << feature;
    av_grid_mark(walk->coalitions, coalition, 0, "active");
    av_grid_set_real(walk->orderings, row, feature, gains[feature]);
  }
  coalition = 0;
  for (int k = 0; k < count; k++) {
    coalition |= 1 << order[k];
    av_grid_mark(walk->coalitions, coalition, 0, "idle");
  }
  if (walk->seen == 0) walk->first = gains;
  walk->seen++;
  for (int i = 0; i < count; i++) {
    if (fabs(gains[i] - walk->first[i]) > SAME) walk->order_matters = true;
    walk->totals[i] += gains[i];
    av_plot_add(walk->chart, walk->names[i], walk->seen, walk->totals[i] / walk->seen);
  }
  av_set(walk->t, "orderings", av_int(walk->seen));
}

static double *averages(const Walk *walk) {
  double *values = AV_NEW(double, walk->count > 0 ? walk->count : 1);
  for (int i = 0; i < walk->count; i++) values[i] = walk->totals[i] / walk->seen;
  return values;
}

static void run(const AvJson *input, AvTracer *t) {
  const int count = av_len(av_get(input, "features"));
  const char **names = av_as_strs(av_get(input, "features"));
  const double *point = av_as_reals(av_get(input, "point"));
  const double *baseline = av_as_reals(av_get(input, "baseline"));
  const Model model = new_model(av_get(input, "model"));
  const int samples = (int)av_get_int(input, "samples");
  av_legend(t, "active", "Coalitions this ordering passes through");
  av_legend(t, "done", "Interchangeable features");
  av_legend(t, "target", "Furthest from the exact value");

  static const char *const sampled_columns[] = {"value here", "baseline", "estimate", "exact"};
  static const char *const exact_columns[] = {"value here", "baseline", "Shapley value"};
  AvGrid *features = samples > 0 ? av_table(t, "features", names, count, sampled_columns, 4)
                                 : av_table(t, "features", names, count, exact_columns, 3);
  for (int i = 0; i < count; i++) {
    av_grid_set_real(features, i, 0, point[i]);
    av_grid_set_real(features, i, 1, baseline[i]);
  }

  // The model is run once for every coalition: members at their real values, the rest at the baseline.
  const int all = 1 << count;
  const char **coalition_names = AV_NEW(const char *, all);
  for (int coalition = 0; coalition < all; coalition++) coalition_names[coalition] = coalition_name(names, count, coalition);
  AvGrid *coalitions = av_table(t, "coalitions", coalition_names, all, ((const char *[]){"model output"}), 1);
  double *outputs = AV_NEW(double, all);
  for (int coalition = 0; coalition < all; coalition++) {
    outputs[coalition] = coalition_output(&model, point, baseline, count, coalition);
    av_grid_set_real(coalitions, coalition, 0, outputs[coalition]);
  }
  const double gap = outputs[all - 1] - outputs[0];
  av_set(t, "baseline output", av_real(outputs[0]));
  av_set(t, "prediction", av_real(outputs[all - 1]));
  av_set(t, "prediction - baseline output", av_real(gap));
  av_note(t, "Each ordering adds the features to the baseline one at a time; a feature is credited with the change in "
             "output when it joins");

  Walk walk = new_walk(t, names, count, outputs, coalitions);
  if (samples > 0) {
    AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
    for (int n = 0; n < samples; n++) {
      int *order = first_ordering(count);
      av_prng_shuffle(&prng, order, count);
      take(&walk, order);
    }
  } else {
    int *order = first_ordering(count);
    do {
      take(&walk, order);
    } while (next_ordering(order, count));
  }

  const double *values = averages(&walk);
  double total = 0.0;
  for (int i = 0; i < count; i++) {
    av_grid_set_real(features, i, 2, values[i]);
    total += values[i];
  }
  av_set(t, "sum of values", av_real(total));

  if (samples > 0) {
    const double *exact = exact_values(outputs, count);
    int worst = 0;
    for (int i = 0; i < count; i++) {
      av_grid_set_real(features, i, 3, exact[i]);
      if (fabs(values[i] - exact[i]) > fabs(values[worst] - exact[worst])) worst = i;
    }
    const double error = fabs(values[worst] - exact[worst]);
    av_set(t, "largest error", av_real(error));
    if (error > SAME) {
      av_grid_mark(features, worst, 2, "target");
      av_notef(t, "%d sampled orderings still add up to the gap exactly, because every single ordering does; the split "
                  "between features is what is off, most for %s",
               samples, names[worst]);
    } else {
      av_notef(t, "%d sampled orderings happen to give the exact values here", samples);
    }
    return;
  }

  bool twins = false;
  for (int a = 0; a < count; a++) {
    for (int b = a + 1; b < count; b++) {
      if (interchangeable(outputs, count, a, b) && fabs(values[a]) > SAME) {
        av_grid_mark(features, a, 2, "done");
        av_grid_mark(features, b, 2, "done");
        twins = true;
        av_notef(t, "%s and %s add the same amount to every coalition that has neither, so they get equal credit",
                 names[a], names[b]);
      }
    }
  }
  if (!walk.order_matters) {
    av_note(t, "Every ordering gives each feature the same contribution: with no interactions in the model, order does "
               "not matter");
  } else if (!twins) {
    av_notef(t, "What a feature adds depends on who joined before it; its Shapley value is the average over all %d orderings",
             walk.seen);
  }
  if (fabs(total - gap) <= SAME) {
    av_note(t, "The values add up to the prediction minus the baseline output: nothing is left over and nothing is "
               "counted twice");
  }
}

ALGOVIZ_TOPIC("machine-learning/shapley-values", run);
