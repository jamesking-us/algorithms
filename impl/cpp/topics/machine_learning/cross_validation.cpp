// k-fold cross-validation: estimate how well a model will do on new data, using only the data you have.
//
// The points are dealt into k folds. Each fold in turn is held out: the model is fitted to the other k - 1 folds and
// its error measured on the fold it never saw. The k errors are averaged. Here this chooses a polynomial's degree,
// and the choice is then checked against points held back from the start. A second mode shows leakage: choosing
// features with all the data before splitting it lets the held-out folds influence the model they are meant to test.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double RIDGE = 1e-6;  // added to the diagonal so a fit with fewer points than coefficients still has one answer
constexpr int CURVE = 41;       // a fitted curve is drawn through this many points

using Matrix = std::vector<std::vector<double>>;

// Gaussian elimination with partial pivoting (the first of equal pivots wins).
std::vector<double> solve(const Matrix& matrix, const std::vector<double>& right) {
  const std::size_t n = right.size();
  Matrix a;
  for (std::size_t r = 0; r < n; r++) {
    std::vector<double> row = matrix[r];
    row.push_back(right[r]);
    a.push_back(row);
  }
  for (std::size_t col = 0; col < n; col++) {
    std::size_t pivot = col;
    for (std::size_t r = col + 1; r < n; r++) {
      if (std::fabs(a[r][col]) > std::fabs(a[pivot][col])) pivot = r;
    }
    std::swap(a[col], a[pivot]);
    for (std::size_t r = col + 1; r < n; r++) {
      const double factor = a[r][col] / a[col][col];
      for (std::size_t c = col; c <= n; c++) a[r][c] -= factor * a[col][c];
    }
  }
  std::vector<double> solution(n, 0.0);
  for (std::size_t r = n; r-- > 0;) {
    double total = a[r][n];
    for (std::size_t c = r + 1; c < n; c++) total -= a[r][c] * solution[c];
    solution[r] = total / a[r][r];
  }
  return solution;
}

// The coefficients minimising the squared error, from the normal equations (XᵀX + ridge·I) w = Xᵀy.
std::vector<double> least_squares(const Matrix& rows, const std::vector<double>& targets) {
  const std::size_t size = rows[0].size();
  Matrix matrix(size, std::vector<double>(size, 0.0));
  std::vector<double> right(size, 0.0);
  for (std::size_t k = 0; k < rows.size(); k++) {
    for (std::size_t i = 0; i < size; i++) {
      right[i] += rows[k][i] * targets[k];
      for (std::size_t j = 0; j < size; j++) matrix[i][j] += rows[k][i] * rows[k][j];
    }
  }
  for (std::size_t i = 0; i < size; i++) matrix[i][i] += RIDGE;
  return solve(matrix, right);
}

std::vector<double> powers(double x, int degree) {
  std::vector<double> row = {1.0};
  for (int d = 0; d < degree; d++) row.push_back(row.back() * x);
  return row;
}

// Horner's rule.
double evaluate(const std::vector<double>& coefficients, double x) {
  double total = 0.0;
  for (std::size_t k = coefficients.size(); k-- > 0;) total = total * x + coefficients[k];
  return total;
}

double square_error(const std::vector<double>& coefficients, const std::vector<double>& xs,
                    const std::vector<double>& ys, const std::vector<int>& members) {
  double total = 0.0;
  for (int k : members) {
    const double miss = evaluate(coefficients, xs[static_cast<std::size_t>(k)]) - ys[static_cast<std::size_t>(k)];
    total += miss * miss;
  }
  return total / static_cast<double>(members.size());
}

std::vector<double> fit(const std::vector<double>& xs, const std::vector<double>& ys, const std::vector<int>& members,
                        int degree) {
  Matrix rows;
  std::vector<double> targets;
  for (int k : members) {
    rows.push_back(powers(xs[static_cast<std::size_t>(k)], degree));
    targets.push_back(ys[static_cast<std::size_t>(k)]);
  }
  return least_squares(rows, targets);
}

// Shuffle the points, then deal them round the folds like cards: fold[k] is point k's fold.
std::vector<int> deal(Prng& prng, int count, int folds) {
  std::vector<int> order;
  for (int k = 0; k < count; k++) order.push_back(k);
  prng.shuffle(order);
  std::vector<int> fold(static_cast<std::size_t>(count), 0);
  for (int position = 0; position < count; position++) {
    fold[static_cast<std::size_t>(order[static_cast<std::size_t>(position)])] = position % folds;
  }
  return fold;
}

// The fitted polynomial across the plane, clipped to its height so a wild fit stays on the picture.
std::vector<std::pair<double, double>> curve(const std::vector<double>& coefficients, const TracedPlane& plane) {
  std::vector<std::pair<double, double>> line;
  for (int s = 0; s < CURVE; s++) {
    const double x = plane.x_min() + (plane.x_max() - plane.x_min()) * s / (CURVE - 1);
    const double y = evaluate(coefficients, x);
    line.emplace_back(x, y < plane.y_min() ? plane.y_min() : (y > plane.y_max() ? plane.y_max() : y));
  }
  return line;
}

std::vector<int> members_of(const std::vector<int>& training, const std::vector<int>& fold, int f, bool inside) {
  std::vector<int> members;
  for (int k : training) {
    if ((fold[static_cast<std::size_t>(k)] == f) == inside) members.push_back(k);
  }
  return members;
}

void choose_degree(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const int count = static_cast<int>(input["points"].as_int());
  const int test_count = static_cast<int>(input["test"].as_int());
  const double noise = input["noise"].as_double();
  std::vector<double> xs;
  std::vector<double> ys;
  for (int n = 0; n < count + test_count; n++) {
    const double x = prng.next_double() * 2.0 - 1.0;
    xs.push_back(x);
    const double wobble = prng.next_gaussian();
    ys.push_back(fmath::sin(3.0 * x) + noise * wobble);
  }
  std::vector<int> training;
  for (int k = 0; k < count; k++) training.push_back(k);
  std::vector<int> test;
  for (int k = count; k < count + test_count; k++) test.push_back(k);
  const int folds = static_cast<int>(input["folds"].as_int());
  const int repeats = static_cast<int>(input["repeats"].as_int());
  const int degrees = static_cast<int>(input["degrees"].as_int());
  const bool detailed = repeats == 1 && folds <= 5;
  t.legend("active", "Held-out fold");
  t.legend("done", "Chosen degree");
  t.legend("target", "Lowest test error");

  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> dots;
  for (int k : training) dots.push_back(plane.add(xs[static_cast<std::size_t>(k)], ys[static_cast<std::size_t>(k)]));
  for (int k : test) {
    const int point = plane.add(xs[static_cast<std::size_t>(k)], ys[static_cast<std::size_t>(k)], std::nullopt, "diamond");
    plane.mark(point, "visited");
  }
  std::vector<std::vector<int>> shuffles;
  for (int r = 0; r < repeats; r++) shuffles.push_back(deal(prng, count, folds));
  for (int k : training) plane.group(dots[static_cast<std::size_t>(k)], shuffles[0][static_cast<std::size_t>(k)]);
  std::vector<std::string> rows;
  for (int d = 0; d <= degrees; d++) rows.push_back("degree " + std::to_string(d));
  TracedGrid table = t.table("errors", rows, {"training", "validation", "test"});
  std::vector<std::string> names = {"training", "test"};
  for (int r = 0; r < repeats; r++) names.push_back(repeats > 1 ? "validation " + std::to_string(r + 1) : "validation");
  TracedPlot chart = t.plot("mean squared error", names, "degree", "mean squared error", {.log_y = true});
  t.set("folds", folds);

  std::vector<double> validation;
  std::vector<double> test_errors;
  for (int degree = 0; degree <= degrees; degree++) {
    const std::vector<double> everything = fit(xs, ys, training, degree);
    plane.path("fit on all points", curve(everything, plane), false, "path");
    double total = 0.0;
    for (int r = 0; r < repeats; r++) {
      double fold_total = 0.0;
      for (int f = 0; f < folds; f++) {
        const std::vector<int> held = members_of(training, shuffles[static_cast<std::size_t>(r)], f, true);
        const std::vector<int> kept = members_of(training, shuffles[static_cast<std::size_t>(r)], f, false);
        const std::vector<double> coefficients = fit(xs, ys, kept, degree);
        const double error = square_error(coefficients, xs, ys, held);
        fold_total += error;
        if (detailed) {
          std::vector<int> held_dots;
          for (int k : held) held_dots.push_back(dots[static_cast<std::size_t>(k)]);
          plane.mark_all(held_dots, "active");
          plane.path("fit without the fold", curve(coefficients, plane), false, "frontier");
          t.set("fold error", error);
          plane.mark_all(held_dots, "idle");
        }
      }
      chart.add(names[static_cast<std::size_t>(2 + r)], degree, fold_total / folds);
      total += fold_total / folds;
    }
    validation.push_back(total / repeats);
    test_errors.push_back(square_error(everything, xs, ys, test));
    const double training_error = square_error(everything, xs, ys, training);
    const auto d = static_cast<std::size_t>(degree);
    table.set_real(degree, 0, training_error);
    table.set_real(degree, 1, validation[d]);
    table.set_real(degree, 2, test_errors[d]);
    chart.add("training", degree, training_error);
    chart.add("test", degree, test_errors[d]);
  }

  int chosen = 0;
  int best = 0;
  for (int degree = 1; degree <= degrees; degree++) {
    const auto d = static_cast<std::size_t>(degree);
    if (validation[d] < validation[static_cast<std::size_t>(chosen)]) chosen = degree;
    if (test_errors[d] < test_errors[static_cast<std::size_t>(best)]) best = degree;
  }
  table.mark(chosen, 1, "done");
  table.mark(best, 2, "target");
  plane.path("fit on all points", curve(fit(xs, ys, training, chosen), plane), false, "path");
  t.set("chosen degree", chosen);
  const std::string held_back = std::to_string(test.size());
  if (chosen == best) {
    t.note("Cross-validation picks degree " + std::to_string(chosen) +
           ", which is also the degree with the lowest error on the " + held_back + " held-back points");
  } else {
    t.note("Cross-validation picks degree " + std::to_string(chosen) + "; on the " + held_back +
           " held-back points degree " + std::to_string(best) + " would have done best");
  }
  if (folds == count) {
    t.note("Leave-one-out: every model is fitted to all points but one, so the estimate is nearly free of the "
           "pessimism of smaller training sets, and no shuffle can change it");
  } else if (repeats > 1) {
    t.note("With " + std::to_string(folds) + " folds each model sees only " + std::to_string(count - count / folds) +
           " of the " + std::to_string(count) +
           " points, and each shuffle of the same points gives a different validation curve");
  }
}

// Newton's method for the square root: the same steps in every language.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int n = 0; n < 80; n++) {
    const double better = 0.5 * (guess + x / guess);
    if (better >= guess) break;
    guess = better;
  }
  return guess;
}

// Pearson's correlation over the listed rows.
double correlation(const std::vector<double>& xs, const std::vector<double>& ys, const std::vector<int>& members) {
  double mean_x = 0.0;
  double mean_y = 0.0;
  for (int k : members) {
    mean_x += xs[static_cast<std::size_t>(k)];
    mean_y += ys[static_cast<std::size_t>(k)];
  }
  mean_x /= static_cast<double>(members.size());
  mean_y /= static_cast<double>(members.size());
  double cross = 0.0;
  double square_x = 0.0;
  double square_y = 0.0;
  for (int k : members) {
    const double dx = xs[static_cast<std::size_t>(k)] - mean_x;
    const double dy = ys[static_cast<std::size_t>(k)] - mean_y;
    cross += dx * dy;
    square_x += dx * dx;
    square_y += dy * dy;
  }
  const double spread = square_root(square_x * square_y);
  return spread > 0.0 ? cross / spread : 0.0;
}

// The `count` features most correlated with the target over these rows (by size; the first on a tie). Each
// feature's correlation is written into the table and the chosen ones are marked.
std::vector<int> strongest(const std::vector<std::vector<double>>& columns, const std::vector<double>& ys,
                           const std::vector<int>& members, int count, TracedGrid& table, int column) {
  std::vector<double> scores;
  const int width = static_cast<int>(columns.size());
  for (int j = 0; j < width; j++) {
    const double r = correlation(columns[static_cast<std::size_t>(j)], ys, members);
    table.set_real(j, column, r);
    scores.push_back(r * r);
  }
  std::vector<int> chosen;
  for (int n = 0; n < count; n++) {
    int best = -1;
    for (int j = 0; j < width; j++) {
      const bool taken = std::find(chosen.begin(), chosen.end(), j) != chosen.end();
      if (!taken && (best < 0 || scores[static_cast<std::size_t>(j)] > scores[static_cast<std::size_t>(best)])) best = j;
    }
    chosen.push_back(best);
    table.mark(best, column, "target");
  }
  std::sort(chosen.begin(), chosen.end());
  return chosen;
}

// Fit y = w0 + Σ w_j·feature_j on fit_rows by least squares; the mean squared error on test_rows.
double regression_error(const std::vector<std::vector<double>>& columns, const std::vector<double>& ys,
                        const std::vector<int>& chosen, const std::vector<int>& fit_rows,
                        const std::vector<int>& test_rows) {
  Matrix rows;
  std::vector<double> targets;
  for (int k : fit_rows) {
    std::vector<double> row = {1.0};
    for (int j : chosen) row.push_back(columns[static_cast<std::size_t>(j)][static_cast<std::size_t>(k)]);
    rows.push_back(row);
    targets.push_back(ys[static_cast<std::size_t>(k)]);
  }
  const std::vector<double> weights = least_squares(rows, targets);
  double total = 0.0;
  for (int k : test_rows) {
    double guess = weights[0];
    for (std::size_t c = 0; c < chosen.size(); c++) {
      guess += weights[c + 1] * columns[static_cast<std::size_t>(chosen[c])][static_cast<std::size_t>(k)];
    }
    const double miss = guess - ys[static_cast<std::size_t>(k)];
    total += miss * miss;
  }
  return total / static_cast<double>(test_rows.size());
}

// Pure noise: no feature has anything to do with the target. Any skill an estimate reports is imagined.
void leak(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const int count = static_cast<int>(input["points"].as_int());
  const int total = count + static_cast<int>(input["test"].as_int());
  const int width = static_cast<int>(input["features"].as_int());
  std::vector<std::vector<double>> columns;
  for (int j = 0; j < width; j++) {
    std::vector<double> column;
    for (int k = 0; k < total; k++) column.push_back(prng.next_gaussian());
    columns.push_back(column);
  }
  std::vector<double> ys;
  for (int k = 0; k < total; k++) ys.push_back(prng.next_gaussian());
  std::vector<int> training;
  for (int k = 0; k < count; k++) training.push_back(k);
  std::vector<int> test;
  for (int k = count; k < total; k++) test.push_back(k);
  const int folds = static_cast<int>(input["folds"].as_int());
  const int select = static_cast<int>(input["select"].as_int());
  const std::vector<int> fold = deal(prng, count, folds);
  t.legend("target", "Selected feature");
  t.legend("rejected", "Optimistic estimate");

  std::vector<std::string> features;
  for (int j = 0; j < width; j++) features.push_back("x" + std::to_string(j + 1));
  std::vector<std::string> subsets = {"all points"};
  for (int f = 0; f < folds; f++) subsets.push_back("without fold " + std::to_string(f + 1));
  TracedGrid table = t.table("correlation with y", features, subsets);
  TracedGrid estimates =
      t.table("estimates", {"leaky CV", "honest CV", "new points", "guess the mean"}, {"mean squared error"});
  TracedPlot chart = t.plot("error per fold", {"leaky", "honest"}, "fold", "mean squared error");
  t.note(std::to_string(width) +
         " features of pure noise and a target of pure noise: no model can beat guessing the mean on new points");

  // Leaky: choose the features with every point, then cross-validate only the fitting.
  const std::vector<int> leaked = strongest(columns, ys, training, select, table, 0);
  t.note("Choose the " + std::to_string(select) + " features most correlated with y over all " +
         std::to_string(count) + " points, before any split");
  double leaky_total = 0.0;
  double honest_total = 0.0;
  for (int f = 0; f < folds; f++) {
    const std::vector<int> held = members_of(training, fold, f, true);
    const std::vector<int> kept = members_of(training, fold, f, false);
    const double leaky = regression_error(columns, ys, leaked, kept, held);
    chart.add("leaky", f + 1, leaky);
    leaky_total += leaky;
    // Honest: the choice of features is part of the model, so it is made again without the held-out fold.
    const std::vector<int> own = strongest(columns, ys, kept, select, table, f + 1);
    const double honest = regression_error(columns, ys, own, kept, held);
    chart.add("honest", f + 1, honest);
    honest_total += honest;
  }
  estimates.set_real(0, 0, leaky_total / folds);
  estimates.set_real(1, 0, honest_total / folds);
  estimates.set_real(2, 0, regression_error(columns, ys, leaked, training, test));
  double mean = 0.0;
  for (int k : training) mean += ys[static_cast<std::size_t>(k)];
  mean /= count;
  double guess = 0.0;
  for (int k : test) guess += (ys[static_cast<std::size_t>(k)] - mean) * (ys[static_cast<std::size_t>(k)] - mean);
  estimates.set_real(3, 0, guess / static_cast<double>(test.size()));
  if (leaky_total < honest_total) {
    estimates.mark(0, 0, "rejected");
    t.note("The leaky estimate is lower than the honest one: the held-out folds helped choose the features, so they "
           "were never really held out");
  } else {
    t.note("Here the leaky estimate happens not to be lower: the leak is a bias on average, not a guarantee in every "
           "draw");
  }
}

void run(const Json& input, Tracer& t) {
  if (input["mode"].as_string() == "selection") {
    leak(input, t);
  } else {
    choose_degree(input, t);
  }
}

ALGOVIZ_TOPIC("machine-learning/cross-validation", run)

}  // namespace
