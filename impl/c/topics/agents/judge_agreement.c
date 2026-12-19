// Calibrating an LLM judge: compare the judge's pass/fail labels with a human's on the same items. Count
// the four combinations in a confusion matrix, then compute raw agreement (the share of items where the two
// agree) and Cohen's kappa, which asks how much of that agreement is more than two labellers with these
// pass rates would reach by chance.
#include "algoviz/topic.h"

enum { HUMAN = 0, JUDGE = 1 };  // the rows of the table of labels
enum { PASS = 0, FAIL = 1 };    // rows and columns of the confusion matrix

typedef struct {
  int c[2][2];
} Counts;

typedef struct {
  double observed;
  double expected;
  double kappa;
} Agreement;

// A stand-in for a model judging each item: it gives the human's label, except that it turns a pass into
// a fail with probability pass_to_fail percent and a fail into a pass with fail_to_pass percent.
static int *biased_judge(const int *human, int n, int pass_to_fail, int fail_to_pass, AvPrng *prng) {
  int *judge = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    const int label = human[i];
    const bool flip = av_prng_next_int(prng, 100) < (label == 1 ? pass_to_fail : fail_to_pass);
    judge[i] = flip ? 1 - label : label;
  }
  return judge;
}

// Count the items by (human label, judge label). Rows are the human's label, columns the judge's.
static Counts confusion(AvGrid *labels, AvGrid *matrix) {
  Counts counts = {{{0, 0}, {0, 0}}};
  for (int item = 0; item < av_grid_cols(labels); item++) {
    const int human = av_grid_get(labels, HUMAN, item) == 1 ? PASS : FAIL;
    const int judge = av_grid_get(labels, JUDGE, item) == 1 ? PASS : FAIL;
    counts.c[human][judge]++;
    av_grid_set(matrix, human, judge, counts.c[human][judge]);
  }
  return counts;
}

// Raw agreement, the agreement expected by chance, and Cohen's kappa. Kappa is 0 when both labellers
// always give the same single label, where the formula would divide by zero.
static Agreement agreement(const Counts *counts) {
  const int n = counts->c[0][0] + counts->c[0][1] + counts->c[1][0] + counts->c[1][1];
  const int agree = counts->c[0][0] + counts->c[1][1];
  const int human_pass = counts->c[0][0] + counts->c[0][1];
  const int judge_pass = counts->c[0][0] + counts->c[1][0];
  // By chance both say pass with probability (human_pass / n) * (judge_pass / n), and likewise for fail.
  const int chance = human_pass * judge_pass + (n - human_pass) * (n - judge_pass);  // times n * n
  const double observed = (double)agree / n;
  const double expected = (double)chance / (n * n);
  if (chance == n * n) return (Agreement){observed, expected, 0.0};
  return (Agreement){observed, expected, (double)(agree * n - chance) / (n * n - chance)};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Agree");
  av_legend(t, "rejected", "Disagree");
  const int *human = av_as_ints(av_get(input, "human"));
  const int n = av_len(av_get(input, "human"));
  const int *judge;
  if (av_has(input, "judge")) {
    judge = av_as_ints(av_get(input, "judge"));
  } else {
    AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
    judge = biased_judge(human, n, (int)av_get_int(input, "pass_to_fail"), (int)av_get_int(input, "fail_to_pass"),
                         &prng);
  }
  const char **columns = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) columns[i] = av_format("%d", i + 1);
  static const char *const rows[] = {"human", "judge"};
  AvGrid *labels = av_table(t, "labels", rows, 2, columns, n);
  for (int item = 0; item < n; item++) {
    av_grid_set(labels, HUMAN, item, human[item]);
    av_grid_set(labels, JUDGE, item, judge[item]);
    av_grid_mark(labels, JUDGE, item, judge[item] == human[item] ? "done" : "rejected");
  }
  static const char *const matrix_rows[] = {"human: pass", "human: fail"};
  static const char *const matrix_columns[] = {"judge: pass", "judge: fail"};
  AvGrid *matrix = av_table(t, "confusion matrix", matrix_rows, 2, matrix_columns, 2);
  for (int row = 0; row < 2; row++) {
    for (int column = 0; column < 2; column++) {
      av_grid_set(matrix, row, column, 0);
      av_grid_mark(matrix, row, column, row == column ? "done" : "rejected");
    }
  }
  const Counts counts = confusion(labels, matrix);
  const Agreement result = agreement(&counts);
  av_set(t, "raw agreement", av_real(result.observed));
  av_set(t, "agreement by chance", av_real(result.expected));
  av_set(t, "kappa", av_real(result.kappa));
  const int agree = counts.c[PASS][PASS] + counts.c[FAIL][FAIL];
  av_notef(t,
           "The judge agrees with the human on %d of %d items. Labellers who pass %d and %d of %d would agree on about "
           "%d by chance alone",
           agree, n, counts.c[PASS][PASS] + counts.c[PASS][FAIL], counts.c[PASS][PASS] + counts.c[FAIL][PASS], n,
           (int)(result.expected * n + 0.5));
  if (counts.c[FAIL][PASS] > counts.c[PASS][FAIL] &&
      counts.c[FAIL][PASS] * 2 >= counts.c[FAIL][PASS] + counts.c[FAIL][FAIL]) {
    av_notef(t, "The judge is lenient: it passes %d of the %d items the human failed", counts.c[FAIL][PASS],
             counts.c[FAIL][PASS] + counts.c[FAIL][FAIL]);
  }
}

ALGOVIZ_TOPIC("agents/judge-agreement", run);
