// Kasai's algorithm: the LCP array of a text from its suffix array in O(n), carrying the shared length from one suffix to the next.
#include "algoviz/topic.h"

enum { kSa = 0, kLcp = 1 };  // the rows of the table of sorted suffixes: one column for each place in the order

// A suffix to sort: the text from `start` on.
typedef struct {
  const char *text;
  int start;
} Suffix;

static int compare_suffixes(const void *a, const void *b) {
  const Suffix *x = a;
  const Suffix *y = b;
  return strcmp(x->text + x->start, y->text + y->start);
}

// The suffix array, by plain comparison of the suffixes: the input to Kasai's algorithm, not part of it.
static int *sorted_suffixes(const char *s) {
  int n = (int)strlen(s);
  Suffix *suffixes = AV_NEW(Suffix, n);
  for (int k = 0; k < n; k++) suffixes[k] = (Suffix){s, k};
  av_sort(suffixes, n, sizeof suffixes[0], compare_suffixes);
  int *order = AV_NEW(int, n);
  for (int k = 0; k < n; k++) order[k] = suffixes[k].start;
  return order;
}

// Fill row `lcp` of `order`: entry k is how many leading characters the suffix in place k
// shares with the suffix in place k - 1, its neighbour in sorted order. Entry 0 is 0.
//
// The suffixes are taken in the order of the text, so that each is the one before with its first
// character removed, and the shared length h carries over less one.
static int *lcp_array(AvText *text, AvGrid *order, AvGrid *rank, AvTracer *t) {
  int n = av_text_size(text);
  const char *s = av_strdup(av_text_str(text));
  AvText *suffix = av_text(t, "suffix", s);        // the suffix at i, whose first character is cut off as i moves on
  AvText *neighbour = av_text(t, "neighbour", "");  // the suffix just before it in sorted order
  av_text_align(neighbour, suffix, 0);
  av_grid_set(order, kLcp, 0, 0);  // the first suffix has nothing before it
  int h = 0;
  av_set(t, "h", av_int(h));
  int shown = 0;  // how many characters the range "first h" covers
  for (int i = 0; i < n; i++) {
    if (i > 0) {
      av_text_remove(suffix, 0, 1);  // the h - 1 characters still marked are still shared, with the new neighbour too
    }
    av_text_pointer(text, "i", i);
    int k = av_grid_get(rank, 0, i);
    int j = -1;
    if (k == 0) {
      h = 0;  // the smallest suffix has no neighbour (h is already 0: a larger h would put a suffix before it)
      av_text_pointer(text, "j", j);
      av_text_clear(neighbour);
    } else {
      j = av_grid_get(order, kSa, k - 1);
      av_text_pointer(text, "j", j);
      av_text_splice(neighbour, 0, av_text_size(neighbour), s + j);
    }
    if (h > 0 || shown > 0) {
      av_text_range(neighbour, "first h", 0, h - 1);  // known to be shared before any comparison
      shown = h;
    }
    if (k == 0) continue;
    while (i + h < n && j + h < n && av_text_equal(suffix, h, neighbour, h)) {
      av_text_mark(suffix, h, "done");
      h++;
    }
    av_grid_set(order, kLcp, k, h);
    if (h > 0) {
      h--;  // the next suffix keeps all but the first of these characters
    }
    av_set(t, "h", av_int(h));
  }
  av_text_pointer(text, "i", -1);
  av_text_pointer(text, "j", -1);
  if (shown > 0) av_text_range(neighbour, "first h", 0, -1);
  int *lcp = AV_NEW(int, n);
  for (int k = 0; k < n; k++) lcp[k] = av_grid_value(order, kLcp, k);
  return lcp;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Shared");
  const char *s = av_get_str(input, "text");
  int n = (int)strlen(s);
  AvText *text = av_text(t, "text", s);
  const char **places = AV_NEW(const char *, n);
  const char **characters = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    places[k] = av_format("%d", k);
    characters[k] = av_format("%c", s[k]);
  }
  AvGrid *order = av_table(t, "sorted", ((const char *[]){"sa", "lcp"}), 2, places, n);
  AvGrid *rank = av_table(t, "rank", ((const char *[]){"rank"}), 1, characters, n);

  // The suffix array is given; its inverse, rank, says where each suffix stands in the order.
  av_note(t, "The suffix array lists the suffixes in sorted order; rank is its inverse");
  int *sa = sorted_suffixes(s);
  for (int k = 0; k < n; k++) {
    av_grid_set(order, kSa, k, sa[k]);
  }
  for (int k = 0; k < n; k++) {
    int i = av_grid_get(order, kSa, k);
    av_grid_set(rank, 0, i, k);
  }

  int *lcp = lcp_array(text, order, rank, t);

  // Every substring is the beginning of a suffix; lcp[k] of those beginnings were already counted with the suffix before.
  int total = n * (n + 1) / 2;
  int repeated = 0;
  for (int k = 0; k < n; k++) repeated += lcp[k];
  av_set(t, "distinct substrings", av_int(total - repeated));
  av_notef(t, "%d substrings counted at every place they start, less the %d that lcp says the suffix before already began with: %d distinct",
           total, repeated, total - repeated);
}

ALGOVIZ_TOPIC("strings/kasai-lcp-array", run);
