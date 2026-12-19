// Integrated gradients: credit each input feature with its share of the change in a model's output.
//
// The plain gradient says how the output moves for a tiny change at the input itself, and says nothing when the
// model is saturated there. Integrated gradients walks a straight line from a baseline input to the real one, takes
// the gradient at m points along it, and credits feature i with (x_i - baseline_i) times the average gradient: a
// Riemann sum for the integral of the gradient along the path. The credits add up to f(x) - f(baseline).
#include "algoviz/topic.h"

// f(x) = link(bias + Σ weight·(the product of the inputs the term names)), with the identity or the sigmoid
// as the link. Small enough that its gradient can be written out by hand.
typedef struct {
  double bias;
  int terms;
  double *weights;
  int **members;
  int *sizes;
  bool sigmoid;
} Model;

static Model new_model(const AvJson *spec) {
  const AvJson *terms = av_get(spec, "terms");
  const int count = av_len(terms);
  Model model = {av_get_real(spec, "bias"),  count, AV_NEW(double, count), AV_NEW(int *, count), AV_NEW(int, count),
                 strcmp(av_get_str(spec, "link"), "sigmoid") == 0};
  for (int k = 0; k < count; k++) {
    const AvJson *term = av_at(terms, k);
    model.weights[k] = av_get_real(term, "weight");
    model.members[k] = av_as_ints(av_get(term, "of"));
    model.sizes[k] = av_len(av_get(term, "of"));
  }
  return model;
}

static double inner(const Model *model, const double *x) {
  double total = model->bias;
  for (int k = 0; k < model->terms; k++) {
    double product = model->weights[k];
    for (int m = 0; m < model->sizes[k]; m++) product *= x[model->members[k][m]];
    total += product;
  }
  return total;
}

static double output_of(const Model *model, const double *x) {
  const double z = inner(model, x);
  return model->sigmoid ? av_sigmoid(z) : z;
}

// ∂f/∂x_i for every feature: the chain rule through the link, then each term's other factors.
static double *gradient(const Model *model, const double *x, int n) {
  double *slopes = AV_NEW(double, n);
  for (int k = 0; k < model->terms; k++) {
    for (int m = 0; m < model->sizes[k]; m++) {
      const int i = model->members[k][m];
      double product = model->weights[k];
      for (int o = 0; o < model->sizes[k]; o++) {
        const int other = model->members[k][o];
        if (other != i) product *= x[other];
      }
      slopes[i] += product;
    }
  }
  if (model->sigmoid) {
    const double s = av_sigmoid(inner(model, x));
    for (int i = 0; i < n; i++) slopes[i] *= s * (1.0 - s);
  }
  return slopes;
}

// A non-negative number as text with three decimals, the same in every language.
static const char *three_places(double x) {
  const int thousandths = (int)(x * 1000.0 + 0.5);
  return av_format("%d.%d%d%d", thousandths / 1000, thousandths / 100 % 10, thousandths / 10 % 10,
                   thousandths % 10);
}

static long factorial(int n) {
  long result = 1;
  for (int k = 2; k <= n; k++) result *= k;
  return result;
}

// Exact Shapley values against the same baseline, by the weighted sum over coalitions, for comparison.
static double *shapley(const Model *model, const double *point, const double *baseline, int n) {
  double *outputs = AV_NEW(double, 1 << n);
  double *mixed = AV_NEW(double, n);
  for (int coalition = 0; coalition < (1 << n); coalition++) {
    for (int i = 0; i < n; i++) mixed[i] = ((coalition >> i) & 1) == 1 ? point[i] : baseline[i];
    outputs[coalition] = output_of(model, mixed);
  }
  double *values = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    for (int coalition = 0; coalition < (1 << n); coalition++) {
      if (((coalition >> i) & 1) == 1) continue;
      int size = 0;
      for (int j = 0; j < n; j++) size += (coalition >> j) & 1;
      const double share = (double)(factorial(size) * factorial(n - size - 1)) / (double)factorial(n);
      values[i] += share * (outputs[coalition | (1 << i)] - outputs[coalition]);
    }
  }
  return values;
}

// The midpoint rule: the gradient at the middle of each of m equal pieces of the path, alpha = 0.5/m, 1.5/m, ...,
// (m - 0.5)/m of the way from the baseline to the input.
static double *integrated_gradients(const Model *model, const double *point, const double *baseline, int n,
                                    int steps, const char *const *names, AvPlot *path, const char *path_series,
                                    AvPlot *so_far) {
  double *sums = AV_NEW(double, n);
  double *between = AV_NEW(double, n);
  for (int k = 1; k <= steps; k++) {
    const double alpha = (k - 0.5) / steps;
    for (int i = 0; i < n; i++) between[i] = baseline[i] + alpha * (point[i] - baseline[i]);
    const double *slopes = gradient(model, between, n);
    av_plot_add(path, path_series, alpha, output_of(model, between));
    for (int i = 0; i < n; i++) {
      sums[i] += slopes[i];
      av_plot_add(so_far, names[i], alpha, (point[i] - baseline[i]) * sums[i] / steps);
    }
  }
  double *credits = AV_NEW(double, n);
  for (int i = 0; i < n; i++) credits[i] = (point[i] - baseline[i]) * sums[i] / steps;
  return credits;
}

static double magnitude(double x) { return x >= 0.0 ? x : -x; }

static void run(const AvJson *input, AvTracer *t) {
  const char **names = av_as_strs(av_get(input, "features"));
  const int n = av_len(av_get(input, "features"));
  const Model model = new_model(av_get(input, "model"));
  const double *point = av_as_reals(av_get(input, "point"));
  const AvJson *baselines = av_get(input, "baselines");
  const int baseline_count = av_len(baselines);
  const int steps = (int)av_get_int(input, "steps");
  av_legend(t, "target", "Gradient near zero, feature still matters");

  const int column_count = 3 + 3 * baseline_count;
  const char **columns = AV_NEW(const char *, column_count);
  columns[0] = "input";
  columns[1] = "gradient";
  columns[2] = "grad x input";
  for (int c = 0; c < baseline_count; c++) {
    const char *name = av_get_str(av_at(baselines, c), "name");
    columns[3 + 3 * c] = av_format("baseline %s", name);
    columns[4 + 3 * c] = av_format("IG from %s", name);
    columns[5 + 3 * c] = av_format("Shapley from %s", name);
  }
  AvGrid *table = av_table(t, "features", names, n, columns, column_count);
  const double *slopes = gradient(&model, point, n);
  double plain = 0.0;
  for (int i = 0; i < n; i++) {
    av_grid_set_real(table, i, 0, point[i]);
    av_grid_set_real(table, i, 1, slopes[i]);
    av_grid_set_real(table, i, 2, slopes[i] * point[i]);
    plain += slopes[i] * point[i];
  }
  av_set(t, "sum of grad x input", av_real(plain));
  const double prediction = output_of(&model, point);
  av_set(t, "f(input)", av_real(prediction));

  const char **series = AV_NEW(const char *, baseline_count);
  for (int c = 0; c < baseline_count; c++) series[c] = av_format("from %s", av_get_str(av_at(baselines, c), "name"));
  AvPlot *path = av_plot(t, "along the path", series, baseline_count, "alpha", "model output");
  av_plot_reference(path, "f(input)", prediction);
  av_notef(t,
           "Gradient times input uses the slope at the input alone. Integrated gradients averages the slope at "
           "%d points on the straight path from a baseline",
           steps);

  for (int c = 0; c < baseline_count; c++) {
    const double *baseline = av_as_reals(av_get(av_at(baselines, c), "values"));
    const char *name = av_get_str(av_at(baselines, c), "name");
    const int column = 3 + 3 * c;
    for (int i = 0; i < n; i++) av_grid_set_real(table, i, column, baseline[i]);
    const double start = output_of(&model, baseline);
    av_plot_reference(path, av_format("f(%s)", name), start);
    AvPlot *so_far = av_plot(t, av_format("attribution from %s", name), names, n, "alpha", "attribution so far");
    const double *credits = integrated_gradients(&model, point, baseline, n, steps, names, path,
                                                 av_format("from %s", name), so_far);
    const double *values = shapley(&model, point, baseline, n);
    double total = 0.0;
    for (int i = 0; i < n; i++) {
      av_grid_set_real(table, i, column + 1, credits[i]);
      av_grid_set_real(table, i, column + 2, values[i]);
      total += credits[i];
    }
    const double gap = prediction - start;
    av_set(t, av_format("f(input) - f(%s)", name), av_real(gap));
    av_set(t, av_format("sum of IG from %s", name), av_real(total));
    const double error = total >= gap ? total - gap : gap - total;
    if (error <= 0.01 * magnitude(gap) + 1e-9) {
      av_notef(t, "From %s: the attributions add up to f(input) - f(%s), as completeness promises", name, name);
    } else {
      av_notef(t, "From %s: the attributions miss f(input) - f(%s) by %s: %d steps are too few for this path", name,
               name, three_places(error), steps);
    }
    int flat = 0;
    for (int i = 0; i < n; i++) {
      if (magnitude(slopes[i] * point[i]) < 0.01 && magnitude(credits[i]) >= 0.05) {
        av_grid_mark(table, i, 2, "target");
        av_grid_mark(table, i, column + 1, "target");
        flat++;
      }
    }
    const double miss = plain >= gap ? plain - gap : gap - plain;
    if (c == 0 && flat == 0 && miss > 0.01 * magnitude(gap) + 1e-9) {
      av_notef(t, "Gradient times input adds up to something else than f(input) - f(%s): it carries no such guarantee",
               name);
    }
    if (flat > 0) {
      av_notef(t,
               "The model is saturated at the input: the gradient is almost flat there, so gradient times input "
               "gives %d of the %d features almost no credit, though the path shows the output climbing as they move",
               flat, n);
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/integrated-gradients", run);
