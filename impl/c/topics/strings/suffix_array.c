// Suffix array: the suffixes of a text in sorted order, built by prefix doubling, with Kasai's LCP array and a search.
#include "algoviz/topic.h"

enum { kRank = 0, kNext = 1 };  // the rows of the table of keys: one column for each position of the text
enum { kSa = 0, kLcp = 1 };     // the rows of the table of sorted suffixes: one column for each place in the order

typedef struct {
  AvGrid *keys;
  AvGrid *order;
} Tables;

// One column label per character.
static const char **characters(const char *s) {
  int n = (int)strlen(s);
  const char **out = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) out[i] = av_format("%c", s[i]);
  return out;
}

static int compare_chars(const void *a, const void *b) {
  return (int)*(const unsigned char *)a - (int)*(const unsigned char *)b;
}

// A suffix's sort key: its pair of ranks, then its position.
typedef struct {
  int rank;
  int next;
  int index;
} Key;

static int compare_keys(const void *a, const void *b) {
  const Key *x = a;
  const Key *y = b;
  if (x->rank != y->rank) return x->rank < y->rank ? -1 : 1;
  if (x->next != y->next) return x->next < y->next ? -1 : 1;
  return x->index < y->index ? -1 : x->index > y->index;
}

static bool same_pair(AvGrid *keys, int a, int b) {
  return av_grid_value(keys, kRank, a) == av_grid_value(keys, kRank, b) &&
         av_grid_value(keys, kNext, a) == av_grid_value(keys, kNext, b);
}

// Sort the suffixes of a non-empty text by prefix doubling.
//
// Returns two tables. Row `sa` of the second lists the starting positions of the suffixes
// in sorted order; row `rank` of the first ends as its inverse, the place of every suffix
// in that order.
static Tables suffix_array(AvText *text, AvTracer *t) {
  int n = av_text_size(text);
  const char *s = av_text_str(text);
  const char **places = AV_NEW(const char *, n);
  for (int j = 0; j < n; j++) places[j] = av_format("%d", j);
  AvGrid *keys = av_table(t, "keys", ((const char *[]){"rank", "next"}), 2, characters(s), n);
  AvGrid *order = av_table(t, "sorted", ((const char *[]){"sa", "lcp"}), 2, places, n);

  // To begin with, a suffix is ranked by its first character alone.
  av_note(t, "Rank every suffix by its first character");
  char *letters = av_strdup(s);
  av_sort(letters, n, 1, compare_chars);
  int distinct = 0;
  for (int i = 0; i < n; i++) {
    if (distinct == 0 || letters[distinct - 1] != letters[i]) letters[distinct++] = letters[i];
  }
  letters[distinct] = '\0';
  for (int i = 0; i < n; i++) {
    av_grid_set(keys, kRank, i, (int)(strchr(letters, s[i]) - letters));
  }

  bool *settled = AV_NEW(bool, n);  // by place in the order: is the suffix there in its final place?
  Key *by_pair = AV_NEW(Key, n);
  int *ranks = AV_NEW(int, n);  // by place in the order
  int k = 1;  // the ranks say how the suffixes compare on their first k characters
  while (true) {
    // The first 2k characters of a suffix are its first k, then the first k of the suffix
    // k places on. A suffix that ends before that gets -1, which sorts before every rank.
    av_notef(t, "Sort by the first %d characters: pair each rank with the rank %d to its right", 2 * k, k);
    for (int i = 0; i < n; i++) {
      av_grid_set(keys, kNext, i, i + k < n ? av_grid_value(keys, kRank, i + k) : -1);
    }
    for (int i = 0; i < n; i++) {
      by_pair[i] = (Key){av_grid_value(keys, kRank, i), av_grid_value(keys, kNext, i), i};
    }
    av_sort(by_pair, n, sizeof by_pair[0], compare_keys);
    for (int j = 0; j < n; j++) {
      av_grid_set(order, kSa, j, by_pair[j].index);
    }

    // Number the pairs in sorted order. Equal pairs are equal first 2k characters: one rank.
    ranks[0] = 0;
    for (int j = 1; j < n; j++) {
      ranks[j] = same_pair(keys, by_pair[j].index, by_pair[j - 1].index) ? ranks[j - 1] : ranks[j - 1] + 1;
    }
    for (int j = 0; j < n; j++) {
      av_grid_set(keys, kRank, by_pair[j].index, ranks[j]);
      bool alone = (j == 0 || ranks[j - 1] != ranks[j]) && (j == n - 1 || ranks[j + 1] != ranks[j]);
      if (alone && !settled[j]) {
        av_grid_mark(order, kSa, j, "done");  // no other suffix shares its rank: it will not move again
        settled[j] = true;
      }
    }
    if (ranks[n - 1] == n - 1) break;  // every suffix has a rank of its own: the order is final
    k *= 2;
  }
  return (Tables){keys, order};
}

// Kasai's algorithm: fill row `lcp`.
//
// Entry j is the number of leading characters that the suffix in place j shares with the
// suffix in place j - 1, its neighbour in sorted order.
static void lcp_array(AvText *text, AvGrid *keys, AvGrid *order) {
  int n = av_text_size(text);
  av_grid_set(order, kLcp, 0, 0);  // the first suffix has none before it
  int shared = 0;
  for (int i = 0; i < n; i++) {  // the suffixes in the order of the text: each is the one before with a character removed
    int j = av_grid_get(keys, kRank, i);
    if (j == 0) {
      shared = 0;
      continue;
    }
    int neighbour = av_grid_get(order, kSa, j - 1);
    av_text_range(text, "suffix", i, n - 1);
    av_text_range(text, "neighbour", neighbour, n - 1);
    while (i + shared < n && neighbour + shared < n && av_text_equal(text, i + shared, text, neighbour + shared)) {
      shared++;
    }
    av_grid_set(order, kLcp, j, shared);
    if (shared > 0) shared--;  // the next suffix keeps all but the first of these characters
  }
  av_text_range(text, "suffix", 0, -1);
  av_text_range(text, "neighbour", 0, -1);
}

// The longest substring that occurs at least twice: the largest entry of row `lcp`.
static const char *longest_repeat(AvText *text, AvGrid *order, AvTracer *t) {
  int best = 0;
  for (int j = 1; j < av_text_size(text); j++) {
    if (av_grid_value(order, kLcp, j) > av_grid_value(order, kLcp, best)) best = j;
  }
  int length = av_grid_value(order, kLcp, best);
  if (length == 0) {
    av_note(t, "Every entry of lcp is 0: no character occurs twice");
    return "";
  }
  int start = av_grid_value(order, kSa, best);
  av_grid_mark(order, kLcp, best, "path");
  av_text_range(text, "repeat", start, start + length - 1);
  const char *repeat = av_format("%.*s", length, av_text_str(text) + start);
  av_notef(t, "The largest entry of lcp is %d: \"%s\" is the longest substring that occurs twice", length, repeat);
  return repeat;
}

// Compare the suffix that starts at `start` with the pattern.
//
// Returns -1 if the suffix sorts before the pattern, 0 if it begins with the pattern,
// and 1 if it sorts after it.
static int compare(AvText *text, int start, AvText *pattern) {
  av_text_align(pattern, text, start);
  for (int c = 0; c < av_text_size(pattern); c++) {
    if (start + c == av_text_size(text)) {
      return -1;  // the suffix ran out first: a string sorts before any longer string it begins
    }
    if (!av_text_equal(text, start + c, pattern, c)) {
      return (unsigned char)av_text_peek(text, start + c) < (unsigned char)av_text_peek(pattern, c) ? -1 : 1;
    }
  }
  return 0;
}

static int compare_ints(const void *a, const void *b) {
  int x = *(const int *)a;
  int y = *(const int *)b;
  return x < y ? -1 : x > y;
}

// Every position at which the non-empty pattern occurs in the text, in increasing order.
static AvInts find_all(AvText *text, AvText *pattern, AvGrid *order, AvTracer *t) {
  int n = av_text_size(text);
  int m = av_text_size(pattern);
  // Binary search for the first suffix that does not sort before the pattern: its place is in lo..hi.
  int lo = 0, hi = n;
  bool begins = false;  // does the suffix in place hi begin with the pattern?
  av_set(t, "lo", av_int(lo));
  av_set(t, "hi", av_int(hi));
  while (lo < hi) {
    int mid = (lo + hi) / 2;
    int start = av_grid_get(order, kSa, mid);
    int verdict = compare(text, start, pattern);
    if (verdict < 0) {
      lo = mid + 1;
      av_set(t, "lo", av_int(lo));
    } else {
      hi = mid;
      begins = verdict == 0;
      av_set(t, "hi", av_int(hi));
    }
  }

  // The suffixes that begin with the pattern stand together in the order, and lcp says where they stop.
  AvInts found = {0};
  if (begins) {
    int j = lo;
    av_push(&found, av_grid_value(order, kSa, j));
    av_grid_mark(order, kSa, j, "path");
    j++;
    while (j < n && av_grid_get(order, kLcp, j) >= m) {
      av_push(&found, av_grid_value(order, kSa, j));
      av_grid_mark(order, kSa, j, "path");
      j++;
    }
  }
  av_sort(found.items, found.len, sizeof(int), compare_ints);
  return found;
}

static const char *joined(const AvInts *positions) {
  const char *out = "";
  for (int k = 0; k < positions->len; k++) {
    out = av_format("%s%s%d", out, out[0] != '\0' ? ", " : "", positions->items[k]);
  }
  return out;
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  AvText *pattern = NULL;
  if (av_has(input, "pattern")) pattern = av_text(t, "pattern", av_get_str(input, "pattern"));
  Tables tables = suffix_array(text, t);
  lcp_array(text, tables.keys, tables.order);
  if (pattern != NULL) {
    AvInts found = find_all(text, pattern, tables.order, t);
    if (found.len > 0) {
      av_set(t, "matches", av_str(joined(&found)));
    } else {
      av_note(t, "The pattern does not occur in the text");
    }
  } else {
    longest_repeat(text, tables.order, t);
  }
}

ALGOVIZ_TOPIC("strings/suffix-array", run);
