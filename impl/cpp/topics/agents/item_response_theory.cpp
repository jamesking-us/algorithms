// Item response theory, one-parameter (Rasch) model: every system has an ability and every task a
// difficulty, on one scale, and the chance that a system passes a task is sigmoid(ability - difficulty).
// Fit both sets of numbers to a pass/fail matrix by gradient ascent on the log likelihood, then sort the
// matrix by them. A system is judged by which tasks it passed, not only by how many, so systems that ran
// different tasks can be compared. The matrix is invented; the fit is real.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int NOT_RUN = -1;  // a cell of the matrix for a task the system was not given
const double RATE = 0.2;
const int EPOCHS = 400;
const double LIMIT = 5.0;  // abilities and difficulties are kept within -LIMIT..LIMIT
const std::vector<int> SHOWN = {1, 2, 5, 10, 20, 50, 100, 200, 400};  // epochs after which the table is brought up to date
const double SURPRISE = 0.8;  // a result is surprising when the model gave it less than 1 - SURPRISE

using Matrix = std::vector<std::vector<int>>;

// The number to two decimal places, written the same way in every language.
std::string decimal(double value) {
  const int hundredths = static_cast<int>((value < 0.0 ? -value : value) * 100.0 + 0.5);
  const std::string text = std::to_string(hundredths / 100) + "." + std::to_string(hundredths % 100 / 10) +
                           std::to_string(hundredths % 10);
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

double clamp(double value) {
  if (value > LIMIT) return LIMIT;
  if (value < -LIMIT) return -LIMIT;
  return value;
}

// The log of the probability the model gives to the whole matrix: the sum, over every result, of the
// log of the probability it gave to what happened.
double log_likelihood(const Matrix& results, const std::vector<double>& ability,
                      const std::vector<double>& difficulty) {
  double total = 0.0;
  for (std::size_t s = 0; s < ability.size(); s++) {
    for (std::size_t k = 0; k < difficulty.size(); k++) {
      if (results[s][k] == NOT_RUN) continue;
      const double z = ability[s] - difficulty[k];
      const double margin = results[s][k] == 1 ? z : -z;
      total -= fmath::log(1.0 + fmath::exp(-margin));
    }
  }
  return total;
}

// One step of gradient ascent. The slope of the log likelihood in an ability is the system's passes
// minus the passes the model expected of it; in a difficulty it is the same for the task with the sign
// turned round.
void step(const Matrix& results, std::vector<double>& ability, std::vector<double>& difficulty) {
  std::vector<double> slope_ability(ability.size(), 0.0);
  std::vector<double> slope_difficulty(difficulty.size(), 0.0);
  for (std::size_t s = 0; s < ability.size(); s++) {
    for (std::size_t k = 0; k < difficulty.size(); k++) {
      if (results[s][k] == NOT_RUN) continue;
      const double error = results[s][k] - fmath::sigmoid(ability[s] - difficulty[k]);
      slope_ability[s] += error;
      slope_difficulty[k] -= error;
    }
  }
  for (std::size_t s = 0; s < ability.size(); s++) ability[s] = clamp(ability[s] + RATE * slope_ability[s]);
  for (std::size_t k = 0; k < difficulty.size(); k++) difficulty[k] = clamp(difficulty[k] + RATE * slope_difficulty[k]);
}

// The value to two decimal places, for a cell.
double rounded(double value) {
  const int hundredths = static_cast<int>((value < 0.0 ? -value : value) * 100.0 + 0.5);
  return value < 0.0 ? -hundredths / 100.0 : hundredths / 100.0;
}

struct Fitted {
  std::vector<double> ability;
  std::vector<double> difficulty;
};

// Fit abilities and difficulties, both starting at zero.
Fitted fit(const Matrix& results, TracedGrid& table, TracedPlot& chart, Tracer& t) {
  const int systems = static_cast<int>(results.size());
  const int tasks = static_cast<int>(results[0].size());
  Fitted f = {std::vector<double>(static_cast<std::size_t>(systems), 0.0),
              std::vector<double>(static_cast<std::size_t>(tasks), 0.0)};
  chart.add("log likelihood", 0, log_likelihood(results, f.ability, f.difficulty));
  std::size_t shown = 0;
  for (int epoch = 1; epoch <= EPOCHS; epoch++) {
    step(results, f.ability, f.difficulty);
    if (epoch <= 10 || epoch % 20 == 0) {
      chart.add("log likelihood", epoch, log_likelihood(results, f.ability, f.difficulty));
    }
    if (shown < SHOWN.size() && epoch == SHOWN[shown]) {
      shown++;
      t.set("epoch", epoch);
      for (int s = 0; s < systems; s++) table.set_real(s, tasks + 1, rounded(f.ability[static_cast<std::size_t>(s)]));
      for (int k = 0; k < tasks; k++) table.set_real(systems, k, rounded(f.difficulty[static_cast<std::size_t>(k)]));
    }
  }
  return f;
}

// How badly task k fits: the squared surprises of its results, divided by what the model expects them
// to add up to. About 1 is what the model predicts; well above it means the task's results go against
// the order the other tasks agree on.
double misfit(const Matrix& results, const std::vector<double>& ability, const std::vector<double>& difficulty,
              std::size_t k) {
  double surprise = 0.0;
  double expected = 0.0;
  for (std::size_t s = 0; s < ability.size(); s++) {
    if (results[s][k] == NOT_RUN) continue;
    const double p = fmath::sigmoid(ability[s] - difficulty[k]);
    surprise += (results[s][k] - p) * (results[s][k] - p);
    expected += p * (1.0 - p);
  }
  return expected > 0.0 ? surprise / expected : 0.0;
}

// Positions in order of value, largest first; of two equal ones the earlier position first.
std::vector<int> descending(const std::vector<double>& values) {
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(values.size()); i++) {
    std::size_t place = order.size();
    while (place > 0 && values[static_cast<std::size_t>(order[place - 1])] < values[static_cast<std::size_t>(i)]) place--;
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(place), i);
  }
  return order;
}

// '1' is a pass, '0' a fail and '.' a task the system was not given.
Matrix read_matrix(const Json& rows) {
  Matrix results;
  for (const Json& row : rows.as_array()) {
    std::vector<int> line;
    for (const char ch : row.as_string()) line.push_back(ch == '1' ? 1 : ch == '0' ? 0 : NOT_RUN);
    results.push_back(line);
  }
  return results;
}

// The matrix as table rows in the given order, with a spare column for the abilities and a spare row
// for the difficulties.
Json::Array cells(const Matrix& results, const std::vector<int>& system_order, const std::vector<int>& task_order) {
  Json::Array rows;
  for (const int s : system_order) {
    Json::Array row;
    for (const int k : task_order) {
      const int x = results[static_cast<std::size_t>(s)][static_cast<std::size_t>(k)];
      row.push_back(x == NOT_RUN ? Json() : Json(x));
    }
    row.push_back(Json());
    row.push_back(Json());
    rows.push_back(Json(row));
  }
  rows.push_back(Json(Json::Array(task_order.size() + 2, Json())));
  return rows;
}

std::vector<int> in_order(int count) {
  std::vector<int> order;
  for (int i = 0; i < count; i++) order.push_back(i);
  return order;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Pass");
  t.legend("target", "Surprising result");
  t.legend("frontier", "Stopped at the limit");
  t.legend("pivot", "Fits badly");
  std::vector<std::string> names;
  for (const Json& name : input["systems"].as_array()) names.push_back(name.as_string());
  const Matrix results = read_matrix(input["matrix"]);
  const int systems = static_cast<int>(results.size());
  const int tasks = static_cast<int>(results[0].size());
  std::vector<std::string> task_names;
  for (int k = 0; k < tasks; k++) task_names.push_back("t" + std::to_string(k + 1));
  std::vector<std::string> row_labels = names;
  row_labels.push_back("difficulty");
  std::vector<std::string> col_labels = task_names;
  col_labels.push_back("passed");
  col_labels.push_back("ability");
  TracedGrid table = t.grid("results", Json(Json::Object{{"values", Json(cells(results, in_order(systems), in_order(tasks)))},
                                                         {"row_labels", Json(row_labels)},
                                                         {"col_labels", Json(col_labels)}}));
  std::vector<int> passed(static_cast<std::size_t>(systems), 0);
  std::vector<int> given(static_cast<std::size_t>(systems), 0);
  for (int s = 0; s < systems; s++) {
    const std::size_t at = static_cast<std::size_t>(s);
    for (const int x : results[at]) {
      if (x != NOT_RUN) {
        given[at]++;
        passed[at] += x;
      }
    }
    table.set_text(s, tasks, std::to_string(passed[at]) + "/" + std::to_string(given[at]));
  }
  TracedPlot chart = t.plot("log likelihood", {"log likelihood"}, "epoch", "log likelihood");
  const Fitted f = fit(results, table, chart, t);
  const std::vector<double>& ability = f.ability;
  const std::vector<double>& difficulty = f.difficulty;

  // The same matrix, strongest system at the top and easiest task on the left.
  const std::vector<int> system_order = descending(ability);
  std::vector<double> ease;
  for (const double d : difficulty) ease.push_back(-d);
  const std::vector<int> task_order = descending(ease);
  Json::Array values = cells(results, system_order, task_order);
  values.push_back(Json(Json::Array(static_cast<std::size_t>(tasks + 2), Json())));
  std::vector<std::string> sorted_rows;
  for (const int s : system_order) sorted_rows.push_back(names[static_cast<std::size_t>(s)]);
  sorted_rows.push_back("difficulty");
  sorted_rows.push_back("misfit");
  std::vector<std::string> sorted_cols;
  for (const int k : task_order) sorted_cols.push_back(task_names[static_cast<std::size_t>(k)]);
  sorted_cols.push_back("passed");
  sorted_cols.push_back("ability");
  TracedGrid ordered = t.grid("sorted", Json(Json::Object{{"values", Json(values)},
                                                         {"row_labels", Json(sorted_rows)},
                                                         {"col_labels", Json(sorted_cols)}}));
  std::vector<std::string> stopped;
  for (int r = 0; r < systems; r++) {
    const std::size_t s = static_cast<std::size_t>(system_order[static_cast<std::size_t>(r)]);
    ordered.set_text(r, tasks, std::to_string(passed[s]) + "/" + std::to_string(given[s]));
    ordered.set_real(r, tasks + 1, rounded(ability[s]));
    if (ability[s] >= LIMIT || ability[s] <= -LIMIT) {
      ordered.mark(r, tasks + 1, "frontier");
      stopped.push_back(names[s]);
    }
    for (int c = 0; c < tasks; c++) {
      const std::size_t k = static_cast<std::size_t>(task_order[static_cast<std::size_t>(c)]);
      if (results[s][k] == NOT_RUN) continue;
      const double p = fmath::sigmoid(ability[s] - difficulty[k]);
      if ((results[s][k] == 1 && p < 1.0 - SURPRISE) || (results[s][k] == 0 && p > SURPRISE)) {
        ordered.mark(r, c, "target");
      } else if (results[s][k] == 1) {
        ordered.mark(r, c, "done");
      }
    }
  }
  int worst = -1;  // the column of the task that fits worst
  double worst_fit = 0.0;
  for (int c = 0; c < tasks; c++) {
    const std::size_t k = static_cast<std::size_t>(task_order[static_cast<std::size_t>(c)]);
    ordered.set_real(systems, c, rounded(difficulty[k]));
    if (difficulty[k] >= LIMIT || difficulty[k] <= -LIMIT) {
      ordered.mark(systems, c, "frontier");
      stopped.push_back(task_names[k]);
    }
    const double fit_k = misfit(results, ability, difficulty, k);
    ordered.set_real(systems + 1, c, rounded(fit_k));
    if (fit_k > worst_fit) {
      worst = c;
      worst_fit = fit_k;
    }
  }
  t.set("log likelihood", rounded(log_likelihood(results, ability, difficulty)));
  if (!stopped.empty()) {
    std::string listed;
    for (std::size_t i = 0; i < stopped.size(); i++) listed += (i > 0 ? ", " : "") + stopped[i];
    t.note("No finite value fits " + listed +
           ": every result there is the same, so the likelihood keeps rising as the estimate runs off, and the fit "
           "stops it at the limit of " +
           decimal(LIMIT));
  }
  if (worst_fit > 2.0) {
    ordered.mark(systems + 1, worst, "pivot");
    t.note(task_names[static_cast<std::size_t>(task_order[static_cast<std::size_t>(worst)])] + " fits badly (misfit " +
           decimal(worst_fit) +
           "): its passes and fails run against the order the other tasks agree on, which is what a wrong answer key "
           "or a broken grader looks like");
  }
  // Two systems with the same raw score that the model ranks furthest apart.
  int first = -1;
  int second = -1;
  double gap = 0.5;
  for (int a = 0; a < systems; a++) {
    for (int b = 0; b < systems; b++) {
      const std::size_t ia = static_cast<std::size_t>(a);
      const std::size_t ib = static_cast<std::size_t>(b);
      if (passed[ia] == passed[ib] && given[ia] == given[ib] && ability[ia] - ability[ib] > gap) {
        first = a;
        second = b;
        gap = ability[ia] - ability[ib];
      }
    }
  }
  if (first >= 0) {
    const std::size_t a = static_cast<std::size_t>(first);
    const std::size_t b = static_cast<std::size_t>(second);
    t.note(names[a] + " and " + names[b] + " both passed " + std::to_string(passed[a]) + " of " +
           std::to_string(given[a]) + " tasks, but " + names[a] + " was given harder ones: ability " +
           decimal(ability[a]) + " against " + decimal(ability[b]));
  }
}

ALGOVIZ_TOPIC("agents/item-response-theory", run)

}  // namespace
