// Item response theory, one-parameter (Rasch) model: every system has an ability and every task a
// difficulty, on one scale, and the chance that a system passes a task is sigmoid(ability - difficulty).
// Fit both sets of numbers to a pass/fail matrix by gradient ascent on the log likelihood, then sort the
// matrix by them. A system is judged by which tasks it passed, not only by how many, so systems that ran
// different tasks can be compared. The matrix is invented; the fit is real.
#include <string.h>

#include "algoviz/topic.h"

enum { NOT_RUN = -1 };  // a cell of the matrix for a task the system was not given
static const double RATE = 0.2;
enum { EPOCHS = 400 };
static const double LIMIT = 5.0;  // abilities and difficulties are kept within -LIMIT..LIMIT
static const int SHOWN[] = {1, 2, 5, 10, 20, 50, 100, 200, 400};  // epochs after which the table is brought up to date
enum { SHOWN_COUNT = sizeof SHOWN / sizeof SHOWN[0] };
static const double SURPRISE = 0.8;  // a result is surprising when the model gave it less than 1 - SURPRISE

typedef struct {
  int **cell;  // cell[s][k]
  int systems;
  int tasks;
} Matrix;

// The number to two decimal places, written the same way in every language.
static const char *decimal(double value) {
  const int hundredths = (int)((value < 0.0 ? -value : value) * 100.0 + 0.5);
  const char *text = av_format("%d.%d%d", hundredths / 100, hundredths % 100 / 10, hundredths % 10);
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

static double clamp(double value) {
  if (value > LIMIT) return LIMIT;
  if (value < -LIMIT) return -LIMIT;
  return value;
}

// The log of the probability the model gives to the whole matrix: the sum, over every result, of the
// log of the probability it gave to what happened.
static double log_likelihood(const Matrix *results, const double *ability, const double *difficulty) {
  double total = 0.0;
  for (int s = 0; s < results->systems; s++) {
    for (int k = 0; k < results->tasks; k++) {
      if (results->cell[s][k] == NOT_RUN) continue;
      const double z = ability[s] - difficulty[k];
      const double margin = results->cell[s][k] == 1 ? z : -z;
      total -= av_log(1.0 + av_exp(-margin));
    }
  }
  return total;
}

// One step of gradient ascent. The slope of the log likelihood in an ability is the system's passes
// minus the passes the model expected of it; in a difficulty it is the same for the task with the sign
// turned round.
static void step(const Matrix *results, double *ability, double *difficulty) {
  double *slope_ability = AV_NEW(double, results->systems);
  double *slope_difficulty = AV_NEW(double, results->tasks);
  for (int s = 0; s < results->systems; s++) {
    for (int k = 0; k < results->tasks; k++) {
      if (results->cell[s][k] == NOT_RUN) continue;
      const double error = results->cell[s][k] - av_sigmoid(ability[s] - difficulty[k]);
      slope_ability[s] += error;
      slope_difficulty[k] -= error;
    }
  }
  for (int s = 0; s < results->systems; s++) ability[s] = clamp(ability[s] + RATE * slope_ability[s]);
  for (int k = 0; k < results->tasks; k++) difficulty[k] = clamp(difficulty[k] + RATE * slope_difficulty[k]);
}

// The value to two decimal places, for a cell.
static double rounded(double value) {
  const int hundredths = (int)((value < 0.0 ? -value : value) * 100.0 + 0.5);
  return value < 0.0 ? -hundredths / 100.0 : hundredths / 100.0;
}

typedef struct {
  double *ability;
  double *difficulty;
} Fitted;

// Fit abilities and difficulties, both starting at zero.
static Fitted fit(const Matrix *results, AvGrid *table, AvPlot *chart, AvTracer *t) {
  const int systems = results->systems;
  const int tasks = results->tasks;
  Fitted f = {AV_NEW(double, systems), AV_NEW(double, tasks)};
  av_plot_add(chart, "log likelihood", 0, log_likelihood(results, f.ability, f.difficulty));
  int shown = 0;
  for (int epoch = 1; epoch <= EPOCHS; epoch++) {
    step(results, f.ability, f.difficulty);
    if (epoch <= 10 || epoch % 20 == 0) {
      av_plot_add(chart, "log likelihood", epoch, log_likelihood(results, f.ability, f.difficulty));
    }
    if (shown < SHOWN_COUNT && epoch == SHOWN[shown]) {
      shown++;
      av_set(t, "epoch", av_int(epoch));
      for (int s = 0; s < systems; s++) av_grid_set_real(table, s, tasks + 1, rounded(f.ability[s]));
      for (int k = 0; k < tasks; k++) av_grid_set_real(table, systems, k, rounded(f.difficulty[k]));
    }
  }
  return f;
}

// How badly task k fits: the squared surprises of its results, divided by what the model expects them
// to add up to. About 1 is what the model predicts; well above it means the task's results go against
// the order the other tasks agree on.
static double misfit(const Matrix *results, const double *ability, const double *difficulty, int k) {
  double surprise = 0.0;
  double expected = 0.0;
  for (int s = 0; s < results->systems; s++) {
    if (results->cell[s][k] == NOT_RUN) continue;
    const double p = av_sigmoid(ability[s] - difficulty[k]);
    surprise += (results->cell[s][k] - p) * (results->cell[s][k] - p);
    expected += p * (1.0 - p);
  }
  return expected > 0.0 ? surprise / expected : 0.0;
}

// Positions in order of value, largest first; of two equal ones the earlier position first.
static int *descending(const double *values, int count) {
  int *order = AV_NEW(int, count);
  for (int i = 0; i < count; i++) {
    int place = i;
    while (place > 0 && values[order[place - 1]] < values[i]) place--;
    for (int j = i; j > place; j--) order[j] = order[j - 1];
    order[place] = i;
  }
  return order;
}

// '1' is a pass, '0' a fail and '.' a task the system was not given.
static Matrix read_matrix(const AvJson *rows) {
  Matrix results = {NULL, av_len(rows), 0};
  if (results.systems == 0) av_fail("the matrix has no rows");
  results.tasks = (int)strlen(av_at_str(rows, 0));
  results.cell = AV_NEW(int *, results.systems);
  for (int s = 0; s < results.systems; s++) {
    const char *row = av_at_str(rows, s);
    if ((int)strlen(row) != results.tasks) av_fail("the rows of the matrix differ in length");
    results.cell[s] = AV_NEW(int, results.tasks > 0 ? results.tasks : 1);
    for (int k = 0; k < results.tasks; k++) results.cell[s][k] = row[k] == '1' ? 1 : row[k] == '0' ? 0 : NOT_RUN;
  }
  return results;
}

// The matrix as table rows in the given order, with a spare column for the abilities and a spare row
// for the difficulties.
static AvJson *cells(const Matrix *results, const int *system_order, const int *task_order) {
  AvJson *rows = av_json_array();
  for (int r = 0; r < results->systems; r++) {
    AvJson *row = av_json_push(rows, av_json(av_json_array()));
    for (int c = 0; c < results->tasks; c++) {
      const int x = results->cell[system_order[r]][task_order[c]];
      av_json_push(row, x == NOT_RUN ? av_null() : av_int(x));
    }
    av_json_push(row, av_null());
    av_json_push(row, av_null());
  }
  AvJson *spare = av_json_push(rows, av_json(av_json_array()));
  for (int c = 0; c < results->tasks + 2; c++) av_json_push(spare, av_null());
  return rows;
}

static int *in_order(int count) {
  int *order = AV_NEW(int, count > 0 ? count : 1);
  for (int i = 0; i < count; i++) order[i] = i;
  return order;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Pass");
  av_legend(t, "target", "Surprising result");
  av_legend(t, "frontier", "Stopped at the limit");
  av_legend(t, "pivot", "Fits badly");
  const char **names = av_as_strs(av_get(input, "systems"));
  const Matrix results = read_matrix(av_get(input, "matrix"));
  const int systems = results.systems;
  const int tasks = results.tasks;
  if (av_len(av_get(input, "systems")) < systems) av_fail("a row of the matrix has no system name");
  const char **task_names = AV_NEW(const char *, tasks > 0 ? tasks : 1);
  for (int k = 0; k < tasks; k++) task_names[k] = av_format("t%d", k + 1);
  AvStrs row_labels = {0};
  for (int s = 0; s < systems; s++) av_push(&row_labels, names[s]);
  av_push(&row_labels, "difficulty");
  AvStrs col_labels = {0};
  for (int k = 0; k < tasks; k++) av_push(&col_labels, task_names[k]);
  av_push(&col_labels, "passed");
  av_push(&col_labels, "ability");
  AvJson *spec = av_json_object();
  av_json_put(spec, "values", av_json(cells(&results, in_order(systems), in_order(tasks))));
  av_json_put(spec, "row_labels", av_str_list(row_labels.items, row_labels.len));
  av_json_put(spec, "col_labels", av_str_list(col_labels.items, col_labels.len));
  AvGrid *table = av_grid(t, "results", spec);
  int *passed = AV_NEW(int, systems);
  int *given = AV_NEW(int, systems);
  for (int s = 0; s < systems; s++) {
    for (int k = 0; k < tasks; k++) {
      const int x = results.cell[s][k];
      if (x != NOT_RUN) {
        given[s]++;
        passed[s] += x;
      }
    }
    av_grid_set_text(table, s, tasks, av_format("%d/%d", passed[s], given[s]));
  }
  static const char *const series[] = {"log likelihood"};
  AvPlot *chart = av_plot(t, "log likelihood", series, 1, "epoch", "log likelihood");
  const Fitted f = fit(&results, table, chart, t);
  const double *ability = f.ability;
  const double *difficulty = f.difficulty;

  // The same matrix, strongest system at the top and easiest task on the left.
  const int *system_order = descending(ability, systems);
  double *ease = AV_NEW(double, tasks > 0 ? tasks : 1);
  for (int k = 0; k < tasks; k++) ease[k] = -difficulty[k];
  const int *task_order = descending(ease, tasks);
  AvJson *values = cells(&results, system_order, task_order);
  AvJson *spare = av_json_push(values, av_json(av_json_array()));
  for (int c = 0; c < tasks + 2; c++) av_json_push(spare, av_null());
  AvStrs sorted_rows = {0};
  for (int r = 0; r < systems; r++) av_push(&sorted_rows, names[system_order[r]]);
  av_push(&sorted_rows, "difficulty");
  av_push(&sorted_rows, "misfit");
  AvStrs sorted_cols = {0};
  for (int c = 0; c < tasks; c++) av_push(&sorted_cols, task_names[task_order[c]]);
  av_push(&sorted_cols, "passed");
  av_push(&sorted_cols, "ability");
  AvJson *sorted_spec = av_json_object();
  av_json_put(sorted_spec, "values", av_json(values));
  av_json_put(sorted_spec, "row_labels", av_str_list(sorted_rows.items, sorted_rows.len));
  av_json_put(sorted_spec, "col_labels", av_str_list(sorted_cols.items, sorted_cols.len));
  AvGrid *ordered = av_grid(t, "sorted", sorted_spec);
  AvStrs stopped = {0};
  for (int r = 0; r < systems; r++) {
    const int s = system_order[r];
    av_grid_set_text(ordered, r, tasks, av_format("%d/%d", passed[s], given[s]));
    av_grid_set_real(ordered, r, tasks + 1, rounded(ability[s]));
    if (ability[s] >= LIMIT || ability[s] <= -LIMIT) {
      av_grid_mark(ordered, r, tasks + 1, "frontier");
      av_push(&stopped, names[s]);
    }
    for (int c = 0; c < tasks; c++) {
      const int k = task_order[c];
      if (results.cell[s][k] == NOT_RUN) continue;
      const double p = av_sigmoid(ability[s] - difficulty[k]);
      if ((results.cell[s][k] == 1 && p < 1.0 - SURPRISE) || (results.cell[s][k] == 0 && p > SURPRISE)) {
        av_grid_mark(ordered, r, c, "target");
      } else if (results.cell[s][k] == 1) {
        av_grid_mark(ordered, r, c, "done");
      }
    }
  }
  int worst = -1;  // the column of the task that fits worst
  double worst_fit = 0.0;
  for (int c = 0; c < tasks; c++) {
    const int k = task_order[c];
    av_grid_set_real(ordered, systems, c, rounded(difficulty[k]));
    if (difficulty[k] >= LIMIT || difficulty[k] <= -LIMIT) {
      av_grid_mark(ordered, systems, c, "frontier");
      av_push(&stopped, task_names[k]);
    }
    const double fit_k = misfit(&results, ability, difficulty, k);
    av_grid_set_real(ordered, systems + 1, c, rounded(fit_k));
    if (fit_k > worst_fit) {
      worst = c;
      worst_fit = fit_k;
    }
  }
  av_set(t, "log likelihood", av_real(rounded(log_likelihood(&results, ability, difficulty))));
  if (stopped.len > 0) {
    const char *listed = "";
    for (int i = 0; i < stopped.len; i++) listed = av_format("%s%s%s", listed, i > 0 ? ", " : "", stopped.items[i]);
    av_notef(t,
             "No finite value fits %s: every result there is the same, so the likelihood keeps rising as the estimate "
             "runs off, and the fit stops it at the limit of %s",
             listed, decimal(LIMIT));
  }
  if (worst_fit > 2.0) {
    av_grid_mark(ordered, systems + 1, worst, "pivot");
    av_notef(t,
             "%s fits badly (misfit %s): its passes and fails run against the order the other tasks agree on, which "
             "is what a wrong answer key or a broken grader looks like",
             task_names[task_order[worst]], decimal(worst_fit));
  }
  // Two systems with the same raw score that the model ranks furthest apart.
  int first = -1;
  int second = -1;
  double gap = 0.5;
  for (int a = 0; a < systems; a++) {
    for (int b = 0; b < systems; b++) {
      if (passed[a] == passed[b] && given[a] == given[b] && ability[a] - ability[b] > gap) {
        first = a;
        second = b;
        gap = ability[a] - ability[b];
      }
    }
  }
  if (first >= 0) {
    const int a = first;
    const int b = second;
    av_notef(t, "%s and %s both passed %d of %d tasks, but %s was given harder ones: ability %s against %s", names[a],
             names[b], passed[a], given[a], names[a], decimal(ability[a]), decimal(ability[b]));
  }
}

ALGOVIZ_TOPIC("agents/item-response-theory", run);
