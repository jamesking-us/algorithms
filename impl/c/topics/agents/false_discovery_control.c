// False discovery control: a new version is compared with the old one on many metrics at once, and each
// comparison gives a p-value. Testing every one at 0.05 finds differences that are not there; Bonferroni
// divides the threshold by the number of tests and misses real ones; Benjamini-Hochberg sorts the
// p-values and compares the k-th smallest with k times the Bonferroni threshold, which bounds the share
// of false discoveries among what it declares. The pass and fail results are illustrative, made by a
// stated rule from the shared Prng, and which metrics really changed is known only because of that.
#include "algoviz/topic.h"

static const char NAMES[] = "ABCDEFGHIJKLMNOPQRST";
// The rows of the table.
enum { REAL = 0, OLD_ONLY = 1, NEW_ONLY = 2, P_VALUE = 3, RANK = 4, PLAIN = 5, BONFERRONI = 6, HOCHBERG = 7 };

typedef struct {
  int old_only;  // tasks only the old version passed
  int new_only;
} Disagreements;

// Illustrative data, not measurements: run both versions on `tasks` tasks for one metric. A task has
// a difficulty from 0 to 99, and a version passes when its skill, moved up or down by as much as
// `luck`, is above it; the new version's skill is higher by `lift`.
static Disagreements disagreements(int tasks, int skill, int lift, int luck, AvPrng *prng) {
  int old_only = 0;
  int new_only = 0;
  for (int task = 0; task < tasks; task++) {
    const int difficulty = av_prng_next_int(prng, 100);
    const int luck_old = av_prng_next_int(prng, 2 * luck + 1) - luck;
    const int luck_new = av_prng_next_int(prng, 2 * luck + 1) - luck;
    const bool old_passes = skill + luck_old > difficulty;
    const bool new_passes = skill + lift + luck_new > difficulty;
    if (old_passes && !new_passes) {
      old_only++;
    } else if (new_passes && !old_passes) {
      new_only++;
    }
  }
  return (Disagreements){old_only, new_only};
}

// The exact two-sided sign test on the tasks where the versions disagree: if neither were better,
// each disagreement would go either way like a fair coin. The p-value is the chance that a fair coin
// splits them at least this unevenly.
static double sign_test(int old_only, int new_only) {
  const int n = old_only + new_only;
  const int larger = old_only > new_only ? old_only : new_only;
  double term = 1.0;
  for (int i = 0; i < n; i++) term *= 0.5;  // the chance of all n going one way
  double tail = 0.0;
  for (int j = n; j >= larger; j--) {
    tail += term;
    term = term * j / (n - j + 1);  // from "j go one way" to "j - 1 go one way"
  }
  return 2.0 * tail < 1.0 ? 2.0 * tail : 1.0;
}

// The metrics in order of p-value, smallest first; of two equal ones the earlier metric first.
static int *by_p_value(const double *p, int m) {
  int *order = AV_NEW(int, m > 0 ? m : 1);
  for (int i = 0; i < m; i++) {
    int place = i;
    while (place > 0 && p[order[place - 1]] > p[i]) place--;
    for (int j = i; j > place; j--) order[j] = order[j - 1];
    order[place] = i;
  }
  return order;
}

// Is p at most k times the Bonferroni threshold alpha / m? Written without the division.
static bool within(double p, int k, int m, double alpha) { return p * m <= k * alpha; }

// The Benjamini-Hochberg step-up: the largest rank k whose p-value is within k times the Bonferroni
// threshold. Every metric up to that rank is declared, including any that are above their own line.
// Returns 0 when no rank qualifies.
static int hochberg_cutoff(const double *p, int m, const int *order, double alpha, AvPlane *plane,
                           const int *points) {
  for (int k = m; k > 0; k--) {
    const int i = order[k - 1];
    av_plane_probe(plane, points[i]);
    if (within(p[i], k, m, alpha)) return k;
  }
  return 0;
}

typedef struct {
  int found;   // metrics declared
  int wrong;   // of those, the ones that did not really change
  int missed;  // real changes not declared
} Verdicts;

// Show one method's verdicts.
static Verdicts declare(AvGrid *table, int row, const bool *declared, const int *real, int m) {
  Verdicts v = {0, 0, 0};
  for (int i = 0; i < m; i++) {
    if (declared[i]) {
      v.found++;
      av_grid_set_text(table, row, i, "yes");
      if (real[i] == 1) {
        av_grid_mark(table, row, i, "done");
      } else {
        v.wrong++;
        av_grid_mark(table, row, i, "target");
      }
    } else if (real[i] == 1) {
      v.missed++;
      av_grid_set_text(table, row, i, "miss");
      av_grid_mark(table, row, i, "frontier");
    }
  }
  return v;
}

static const char *summary(Verdicts v) {
  return av_format("%d declared, %d false, %d missed", v.found, v.wrong, v.missed);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Really changed");
  av_legend(t, "done", "Declared, and real");
  av_legend(t, "target", "Declared, but nothing changed: a false discovery");
  av_legend(t, "frontier", "A real change that was missed");
  av_legend(t, "visited", "Uncorrected line");
  av_legend(t, "tree", "Bonferroni line");
  av_legend(t, "pivot", "Benjamini-Hochberg line");
  const int *real = av_as_ints(av_get(input, "real"));
  const int *given = av_as_ints(av_get(input, "given"));
  const int m = av_len(av_get(input, "real"));
  const bool has_given = av_len(av_get(input, "given")) > 0;
  const double alpha = (double)av_get_int(input, "alpha") / 100.0;
  const char **names = AV_NEW(const char *, m > 0 ? m : 1);
  for (int i = 0; i < m; i++) names[i] = av_format("%c", NAMES[i]);
  static const char *const rows[] = {"really changed", "only old passes", "only new passes", "p-value (%)", "rank",
                                     "uncorrected",    "Bonferroni",      "Benjamini-Hochberg"};
  AvGrid *table = av_table(t, "metrics", rows, 8, names, m);
  AvPlane *plane = av_plane(t, "sorted p-values", av_get(input, "plane"));
  const double top = av_plane_y_max(plane);

  // One p-value per metric.
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  double *p = AV_NEW(double, m > 0 ? m : 1);
  for (int i = 0; i < m; i++) {
    if (real[i] == 1) {
      av_grid_set_text(table, REAL, i, "yes");
      av_grid_mark(table, REAL, i, "path");
    }
    if (has_given) {
      p[i] = given[i] / 10000.0;
    } else {
      const Disagreements d = disagreements((int)av_get_int(input, "tasks"), (int)av_get_int(input, "skill"),
                                            real[i] == 1 ? (int)av_get_int(input, "lift") : 0,
                                            (int)av_get_int(input, "luck"), &prng);
      av_grid_set(table, OLD_ONLY, i, d.old_only);
      av_grid_set(table, NEW_ONLY, i, d.new_only);
      p[i] = sign_test(d.old_only, d.new_only);
    }
    const double percent = 100.0 * p[i];
    if (percent < 0.01) {
      av_grid_set_text(table, P_VALUE, i, "<.01");
    } else if (percent < 10.0) {
      av_grid_set_real(table, P_VALUE, i, (int)(percent * 100.0 + 0.5) / 100.0);  // two decimal places
    } else {
      av_grid_set(table, P_VALUE, i, (int)(percent + 0.5));
    }
  }

  // Sort them, and draw each against its rank with the three lines it may be held to.
  const int *order = by_p_value(p, m);
  const double uncorrected_line[] = {0.0, 100.0 * alpha, m + 1.0, 100.0 * alpha};
  av_plane_path(plane, "uncorrected line", uncorrected_line, 2, false, "visited");
  const double bonferroni_line[] = {0.0, 100.0 * alpha / m, m + 1.0, 100.0 * alpha / m};
  av_plane_path(plane, "Bonferroni line", bonferroni_line, 2, false, "tree");
  const double hochberg_line[] = {0.0, 0.0, (double)m, 100.0 * alpha};
  av_plane_path(plane, "Benjamini-Hochberg line", hochberg_line, 2, false, "pivot");
  int *points = AV_NEW(int, m > 0 ? m : 1);
  int above = 0;
  for (int k = 1; k <= m; k++) {
    const int i = order[k - 1];
    av_grid_set(table, RANK, i, k);
    double height = 100.0 * p[i];
    if (height > top) {
      height = top;
      above++;
    }
    points[i] = av_plane_add_labelled(plane, (double)k, height, names[i], "dot");
    if (real[i] == 1) av_plane_mark(plane, points[i], "path");
  }
  if (above > 0) {
    av_notef(t, "The %d largest p-values are above the top of the chart and sit on its upper edge", above);
  }

  bool *plain = AV_NEW(bool, m > 0 ? m : 1);
  for (int i = 0; i < m; i++) plain[i] = within(p[i], m, m, alpha);
  av_set(t, "uncorrected", av_str(summary(declare(table, PLAIN, plain, real, m))));

  bool *bonferroni = AV_NEW(bool, m > 0 ? m : 1);
  for (int i = 0; i < m; i++) bonferroni[i] = within(p[i], 1, m, alpha);
  av_set(t, "Bonferroni", av_str(summary(declare(table, BONFERRONI, bonferroni, real, m))));

  const int cutoff = hochberg_cutoff(p, m, order, alpha, plane, points);
  av_set(t, "Benjamini-Hochberg cutoff rank", av_int(cutoff));
  bool *hochberg = AV_NEW(bool, m > 0 ? m : 1);
  int rescued = 0;
  for (int k = 1; k <= cutoff; k++) {
    const int i = order[k - 1];
    hochberg[i] = true;
    if (!within(p[i], k, m, alpha)) rescued++;
  }
  av_set(t, "Benjamini-Hochberg", av_str(summary(declare(table, HOCHBERG, hochberg, real, m))));
  if (cutoff == 0) {
    av_note(t, "Walking down from the largest p-value, none is under the sloping line at its own rank: "
               "Benjamini-Hochberg declares nothing");
  } else if (rescued > 0) {
    av_notef(t,
             "The p-value at rank %d is the largest one under the sloping line, so everything up to rank %d is "
             "declared, including %d above the line at %s own rank",
             cutoff, cutoff, rescued, rescued == 1 ? "its" : "their");
  } else {
    av_notef(t, "The p-value at rank %d is the largest one under the sloping line, so the %d smallest are declared",
             cutoff, cutoff);
  }
}

ALGOVIZ_TOPIC("agents/false-discovery-control", run);
