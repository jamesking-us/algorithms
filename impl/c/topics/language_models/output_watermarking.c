// Watermarking generated text with a green list: before each token is chosen, a hash of the token
// before it splits the vocabulary into a green and a red part, and green tokens get a bonus on their
// scores. A detector that knows the hash, but not the model, counts the green tokens of a text: far
// more of them than chance would give means the text carries the watermark.
//
// The "model" is a scripted table of scores, one column per step: no language model runs here.
#include <math.h>
#include <stdint.h>

#include "algoviz/topic.h"

static const uint32_t FNV_OFFSET = 2166136261u;
static const uint32_t FNV_PRIME = 16777619u;

enum { TOKEN = 0, GREENS = 1 };  // the rows of the text table

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)floor(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

// The 32-bit FNV-1a hash of the characters of `text`.
static uint32_t fnv1a(const char *text) {
  uint32_t h = FNV_OFFSET;
  for (const unsigned char *ch = (const unsigned char *)text; *ch; ch++) {
    h ^= *ch;
    h *= FNV_PRIME;
  }
  return h;
}

// Is `token` on the green list that follows `previous`? The hash decides, so anyone with the key can tell.
static bool is_green(const char *key, const char *previous, const char *token, int green_percent) {
  return fnv1a(av_format("%s %s %s", key, previous, token)) % 100u < (uint32_t)green_percent;
}

// Newton's method: replace a guess r by the mean of r and x / r, again and again.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  for (int i = 0; i < 40; i++) r = (r + x / r) / 2.0;
  return r;
}

// How many standard deviations the green count lies above what unmarked text would give.
static double z_score(int greens, int count, int green_percent) {
  const double share = green_percent / 100.0;
  const double expected = count * share;
  const double deviation = square_root(count * share * (1.0 - share));
  return (greens - expected) / deviation;
}

// Pick the top-scoring token at every step. With a bias, green tokens score that much more.
static const char **generate(AvGrid *scores, const char **vocabulary, int size, const char *key, const char *start,
                             int bias, int green_percent, AvGrid *shown, AvTracer *t) {
  const int steps = av_grid_cols(scores);
  const char **text = AV_NEW(const char *, steps);
  const char *previous = start;
  int changed = 0;
  for (int step = 0; step < steps; step++) {
    int best = -1;
    int best_score = 0;
    int plain = 0;
    for (int v = 0; v < size; v++) {
      int score = av_grid_value(scores, v, step);
      if (score > av_grid_value(scores, plain, step)) plain = v;
      if (bias > 0 && is_green(key, previous, vocabulary[v], green_percent)) {
        av_grid_mark(scores, v, step, "visited");
        score += bias;
      }
      if (best == -1 || score > best_score) {
        best = v;
        best_score = score;
      }
    }
    const char *chosen = vocabulary[best];
    if (bias == 0) {
      av_grid_mark(scores, best, step, "path");
    } else if (is_green(key, previous, chosen, green_percent)) {
      av_grid_mark(scores, best, step, "done");
    } else {
      av_grid_mark(scores, best, step, "rejected");
    }
    if (best != plain) {
      changed++;
      av_set(t, "choices changed by the watermark", av_int(changed));
    }
    previous = chosen;
    text[step] = previous;
    av_grid_set_text(shown, TOKEN, step, previous);
  }
  return text;
}

// Count the green tokens of a text and score the count. Needs the key and the text, not the model.
static int detect(const char **text, int count, const char *key, const char *start, int green_percent,
                  double threshold, AvGrid *shown, AvPlot *chart, AvTracer *t, double *z_out) {
  av_plot_add(chart, "threshold", 1, threshold);
  av_plot_add(chart, "threshold", count > 2 ? count : 2, threshold);
  int greens = 0;
  double z = 0.0;
  const char *previous = start;
  for (int i = 0; i < count; i++) {
    const char *token = text[i];
    const bool green = is_green(key, previous, token, green_percent);
    if (green) greens++;
    av_grid_set(shown, GREENS, i, greens);
    av_grid_mark(shown, GREENS, i, green ? "done" : "rejected");
    z = z_score(greens, i + 1, green_percent);
    av_plot_add(chart, "z-score", i + 1, z);
    previous = token;
  }
  av_set(t, "green tokens", av_int(greens));
  av_set(t, "z-score", av_str(decimal(z)));
  *z_out = z;
  return greens;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "On the green list");
  av_legend(t, "done", "Green token");
  av_legend(t, "rejected", "Red token");
  av_legend(t, "path", "Chosen, no watermark");
  av_legend(t, "frontier", "Swapped afterwards");
  AvGrid *scores = av_grid(t, "scores", av_get(input, "scores"));
  const AvJson *row_labels = av_get(av_get(input, "scores"), "row_labels");
  const char **vocabulary = av_as_strs(row_labels);
  const int size = av_len(row_labels);
  const char *key = av_get_str(input, "key");
  const char *start = av_get_str(input, "start");
  const int bias = (int)av_get_int(input, "bias");
  const int green_percent = (int)av_get_int(input, "green_percent");
  const double threshold = av_get_real(input, "threshold");
  const AvJson *col_labels = av_get(av_get(input, "scores"), "col_labels");
  const char **steps = av_as_strs(col_labels);
  static const char *const rows[] = {"token", "greens so far"};
  AvGrid *shown = av_table(t, "text", rows, 2, steps, av_len(col_labels));
  static const char *const series[] = {"z-score", "threshold"};
  AvPlot *chart = av_plot(t, "detector", series, 2, "tokens read", "z-score");
  av_set(t, "bias", av_int(bias));

  const char **text = generate(scores, vocabulary, size, key, start, bias, green_percent, shown, t);
  const int count = av_grid_cols(scores);

  // Somebody rewrites a few words before the text reaches the detector.
  const AvJson *edits = av_get(input, "edits");
  for (int e = 0; e < av_len(edits); e++) {
    const AvJson *edit = av_at(edits, e);
    const int at = (int)av_at_int(edit, 0);
    if (at < 0 || at >= count) av_fail("edit position %d out of range", at);
    text[at] = av_at_str(edit, 1);
    av_grid_set_text(shown, TOKEN, at, av_at_str(edit, 1));
    av_grid_mark(shown, TOKEN, at, "frontier");
  }

  double z = 0.0;
  const int greens = detect(text, count, key, start, green_percent, threshold, shown, chart, t, &z);
  const double most = z_score(count, count, green_percent);
  const char *found = av_format("%d of %d tokens are green: z = %s", greens, count, decimal(z));
  if (z >= threshold) {
    av_notef(t, "%s, at or above %s. Watermark detected", found, decimal(threshold));
  } else if (most < threshold) {
    av_notef(t, "%s. Too short to tell: even %d green tokens out of %d would only give z = %s", found, count, count,
             decimal(most));
  } else {
    av_notef(t, "%s, below %s. No watermark detected", found, decimal(threshold));
  }
}

ALGOVIZ_TOPIC("language-models/output-watermarking", run);
