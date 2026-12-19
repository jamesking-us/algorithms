// Naive Bayes: classify by counting how often each feature value occurs with each class, then multiplying.
#include "algoviz/topic.h"

// Where the counts live. Row 0 of the table counts the examples of each class;
// feature f's value v has the row `first_row[f] + v`, counting the examples of each class that had it.
typedef struct {
  AvInts first_row;
  AvInts choices;  // how many different values each feature can take
  int smoothing;   // added to every count, so that nothing unseen is impossible
} Layout;

// Training is only counting: add one example to the table.
static void learn(AvGrid *counts, const Layout *layout, const int *example, int features, int label) {
  av_grid_set(counts, 0, label, av_grid_value(counts, 0, label) + 1);
  for (int f = 0; f < features; f++) {
    const int row = layout->first_row.items[f] + example[f];
    av_grid_set(counts, row, label, av_grid_value(counts, row, label) + 1);
  }
}

// log P(class) plus log P(value | class) for each of the query's values, in *result. False if one of them is zero.
//
// Adding logarithms is multiplying probabilities, without the product shrinking until it underflows.
static bool log_score(AvGrid *counts, AvTracer *t, const Layout *layout, const int *query, int features, int c,
                      const char *name, double *result) {
  int examples = 0;
  for (int k = 0; k < av_grid_cols(counts); k++) examples += av_grid_value(counts, 0, k);
  const int in_class = av_grid_get(counts, 0, c);
  if (in_class == 0) return false;
  double score = av_log((double)in_class / examples);  // the prior: how common the class is
  av_set(t, name, av_real(score));
  for (int f = 0; f < features; f++) {
    const int seen = av_grid_get(counts, layout->first_row.items[f] + query[f], c);
    if (seen + layout->smoothing == 0) return false;
    const double likelihood =
        (double)(seen + layout->smoothing) / (in_class + layout->smoothing * layout->choices.items[f]);
    av_set(t, "likelihood", av_real(likelihood));
    score += av_log(likelihood);
    av_set(t, name, av_real(score));
  }
  *result = score;
  return true;
}

// Turn log scores into probabilities that add up to 1. All zero if every class was ruled out.
static double *probabilities(const double *scores, const bool *scored, int n) {
  bool has_top = false;
  double top = 0.0;
  for (int c = 0; c < n; c++) {
    if (scored[c] && (!has_top || scores[c] > top)) {
      top = scores[c];
      has_top = true;
    }
  }
  // Subtracting the largest score first keeps exp away from underflow; the ratios do not change.
  double *weights = AV_NEW(double, n);
  double total = 0.0;
  for (int c = 0; c < n; c++) {
    weights[c] = scored[c] ? av_exp(scores[c] - top) : 0.0;
    total += weights[c];
  }
  for (int c = 0; c < n; c++) weights[c] = total > 0.0 ? weights[c] / total : 0.0;
  return weights;
}

// The class with the highest score, the earlier of two equal ones, or -1 if every class is ruled out.
static int classify(AvGrid *counts, AvTracer *t, const Layout *layout, const int *query, int features,
                    const char *const *classes, int class_count) {
  double *scores = AV_NEW(double, class_count);
  bool *scored = AV_NEW(bool, class_count);
  int best = -1;
  for (int c = 0; c < class_count; c++) {
    double score = 0.0;
    const bool found =
        log_score(counts, t, layout, query, features, c, av_format("log score for %s", classes[c]), &score);
    if (!found) {
      av_set(t, av_format("log score for %s", classes[c]), av_str("ruled out by a zero"));
    } else if (best < 0 || score > scores[best]) {
      best = c;
    }
    scores[c] = score;
    scored[c] = found;
  }
  const double *shares = probabilities(scores, scored, class_count);
  for (int c = 0; c < class_count; c++) av_set(t, av_format("P(%s)", classes[c]), av_real(shares[c]));
  return best;
}

// The position of a word in a list of words.
static int index_of(const char *const *words, const char *word) {
  int at = 0;
  while (strcmp(words[at], word) != 0) at++;
  return at;
}

static const char *joined(const char *const *words, int count) {
  const char *text = "";
  for (int k = 0; k < count; k++) text = av_format("%s%s%s", text, k > 0 ? ", " : "", words[k]);
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  const char *const *classes = av_as_strs(av_get(input, "classes"));
  const int class_count = av_len(av_get(input, "classes"));
  const AvJson *features = av_get(input, "features");
  const int feature_count = av_len(features);
  const char *const **values = AV_NEW(const char *const *, feature_count);
  AvStrs row_labels = {0};
  av_push(&row_labels, "all");
  Layout layout = {{0}, {0}, (int)av_get_int(input, "smoothing")};
  for (int f = 0; f < feature_count; f++) {
    const AvJson *choices = av_get(av_at(features, f), "values");
    values[f] = av_as_strs(choices);
    av_push(&layout.first_row, row_labels.len);
    av_push(&layout.choices, av_len(choices));
    for (int v = 0; v < av_len(choices); v++) av_push(&row_labels, values[f][v]);
  }
  AvGrid *counts = av_table(t, "counts", row_labels.items, row_labels.len, classes, class_count);
  av_set(t, "smoothing", av_int(layout.smoothing));

  av_note(t, "Count the examples: how often does each value occur with each class?");
  int number = 0;
  const AvJson *examples = av_get(input, "examples");
  int *example = AV_NEW(int, feature_count);
  for (int e = 0; e < av_len(examples); e++) {
    const char *const *words = av_as_strs(av_at(examples, e));
    for (int f = 0; f < feature_count; f++) example[f] = index_of(values[f], words[f]);
    const int label = index_of(classes, words[feature_count]);
    number++;
    av_notef(t, "Example %d (%s): %s", number, classes[label], joined(words, feature_count));
    learn(counts, &layout, example, feature_count, label);
  }
  // Write down the combinations that never occurred: the zeros are what smoothing is for.
  for (int row = 0; row < av_grid_rows(counts); row++) {
    for (int c = 0; c < av_grid_cols(counts); c++) {
      if (av_grid_value(counts, row, c) == 0) av_grid_set(counts, row, c, 0);
    }
  }

  int answered = -1;
  const AvJson *queries = av_get(input, "queries");
  int *query = AV_NEW(int, feature_count);
  for (int q = 0; q < av_len(queries); q++) {
    const char *const *words = av_as_strs(av_at(queries, q));
    for (int f = 0; f < feature_count; f++) query[f] = index_of(values[f], words[f]);
    if (answered >= 0) av_grid_mark(counts, 0, answered, "idle");
    av_notef(t, "Classify: %s", joined(words, av_len(av_at(queries, q))));
    answered = classify(counts, t, &layout, query, feature_count, classes, class_count);
    av_set(t, "answer", av_str(answered >= 0 ? classes[answered] : "none"));
    if (answered >= 0) av_grid_mark(counts, 0, answered, "done");
  }
}

ALGOVIZ_TOPIC("machine-learning/naive-bayes", run);
