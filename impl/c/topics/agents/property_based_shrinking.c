// Property-based testing and shrinking: instead of hand-picked examples, state a property that must
// hold for every input, generate random inputs until one breaks it, then shrink that input: try smaller
// variants (drop an element, halve a number) and keep any that still fails, until no variant does. What is
// left is a small counterexample that shows the bug with nothing else in the way.
#include "algoviz/topic.h"

// Meant to return the largest element. The loop stops one short, so it never looks at the last.
static int largest_skipping_last(const AvInts *xs) {
  int best = xs->items[0];
  for (int i = 1; i + 1 < xs->len; i++) {
    if (xs->items[i] > best) best = xs->items[i];
  }
  return best;
}

// Meant to return the sum. It copies the list into a buffer with room for three numbers first, so
// anything after the third is left out.
static int sum_of_first_three(const AvInts *xs) {
  int buffer[3] = {0, 0, 0};
  for (int i = 0; i < xs->len && i < 3; i++) buffer[i] = xs->items[i];
  int total = 0;
  for (int k = 0; k < 3; k++) total += buffer[k];
  return total;
}

// Meant to sort. It builds the answer by inserting each new value in place, and skips a value it
// has already placed, so repeated values are lost.
static AvInts sort_dropping_repeats(const AvInts *xs) {
  AvInts out = {0};
  for (int k = 0; k < xs->len; k++) {
    const int x = xs->items[k];
    int at = 0;
    while (at < out.len && out.items[at] < x) at++;
    if (at == out.len || out.items[at] != x) av_insert(&out, at, x);
  }
  return out;
}

// The property of each function under test. True if it holds for this input.
static bool holds(const char *function, const AvInts *xs) {
  if (strcmp(function, "largest") == 0) {
    const int result = largest_skipping_last(xs);
    for (int k = 0; k < xs->len; k++) {
      if (result < xs->items[k]) return false;  // the largest is at least every element
    }
    return true;
  }
  if (strcmp(function, "sum") == 0) {
    AvInts reversed = {0};
    for (int k = xs->len - 1; k >= 0; k--) av_push(&reversed, xs->items[k]);
    return sum_of_first_three(xs) == sum_of_first_three(&reversed);  // a sum does not depend on the order
  }
  return sort_dropping_repeats(xs).len == xs->len;  // sorting keeps every element
}

// A list as it is written: [3, 0, 7].
static const char *show(const AvInts *xs) {
  const char *text = "[";
  for (int i = 0; i < xs->len; i++) text = av_format("%s%s%d", text, i > 0 ? ", " : "", xs->items[i]);
  return av_format("%s]", text);
}

typedef struct {
  const char *function;
  AvTracer *t;
  AvGrid *table;
  int verdict;       // the column that says whether the property held
  int tried;
  int last_failing;  // the row of the latest candidate that failed
} Search;

static Search new_search(const char *function, int width, AvTracer *t) {
  const char **labels = AV_NEW(const char *, width + 1);
  for (int c = 0; c < width; c++) labels[c] = av_format("%d", c);
  labels[width] = "holds?";
  static const char *const no_rows[1] = {NULL};
  return (Search){function, t, av_table(t, "candidates", no_rows, 0, labels, width + 1), width, 0, -1};
}

// Mark the latest candidate that failed: nothing smaller was found.
static void mark_smallest(Search *search) { av_grid_mark(search->table, search->last_failing, search->verdict, "done"); }

// Run the property on a candidate and add it to the table. Return true if the property FAILS.
static bool fails(Search *search, const char *label, const AvInts *xs) {
  search->tried++;
  const int row = av_grid_add_row(search->table, label);
  for (int c = 0; c < xs->len; c++) av_grid_set(search->table, row, c, xs->items[c]);
  const bool ok = holds(search->function, xs);
  av_grid_set_text(search->table, row, search->verdict, ok ? "yes" : "no");
  av_grid_mark(search->table, row, search->verdict, ok ? "visited" : "target");
  if (!ok) search->last_failing = row;
  return !ok;
}

// Try random lists until one breaks the property. Return true and fill `out` with it, or return false if
// `tests` lists all pass.
static bool generate(Search *search, int tests, int max_length, int max_value, AvPrng *prng, AvInts *out) {
  for (int test = 1; test <= tests; test++) {
    const int length = 1 + av_prng_next_int(prng, max_length);
    AvInts xs = {0};
    for (int k = 0; k < length; k++) av_push(&xs, av_prng_next_int(prng, max_value + 1));
    if (fails(search, av_format("test %d", test), &xs)) {
      *out = xs;
      return true;
    }
  }
  return false;
}

// Make a failing input smaller, one accepted step at a time, until no step keeps it failing.
static AvInts shrink(Search *search, AvInts xs) {
  int step = 0;
  bool improved = true;
  while (improved) {
    improved = false;
    int i = 0;
    while (i < xs.len && xs.len > 1) {  // first try leaving each element out
      step++;
      AvInts candidate = av_ints_copy(&xs);
      av_remove(&candidate, i);
      if (fails(search, av_format("drop %d", step), &candidate)) {
        xs = candidate;
        improved = true;
        av_set(search->t, "smallest failing", av_str(show(&xs)));
      } else {
        i++;
      }
    }
    for (i = 0; i < xs.len; i++) {  // then try halving each number, for as long as that keeps failing
      while (xs.items[i] > 0) {
        step++;
        AvInts candidate = av_ints_copy(&xs);
        candidate.items[i] = xs.items[i] / 2;
        if (!fails(search, av_format("halve %d", step), &candidate)) break;
        xs = candidate;
        improved = true;
        av_set(search->t, "smallest failing", av_str(show(&xs)));
      }
    }
  }
  return xs;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Fails: kept");
  av_legend(t, "visited", "Holds: discarded");
  av_legend(t, "done", "Smallest found");
  const int max_length = (int)av_get_int(input, "max_length");
  const int tests = (int)av_get_int(input, "tests");
  Search search = new_search(av_get_str(input, "function"), max_length, t);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  AvInts failing = {0};
  if (!generate(&search, tests, max_length, (int)av_get_int(input, "max_value"), &prng, &failing)) {
    av_notef(t,
             "All %d random lists satisfy the property. That is no proof: the generator may never produce the input "
             "that breaks it",
             tests);
    return;
  }
  av_set(t, "smallest failing", av_str(show(&failing)));
  av_notef(t, "Test %d breaks the property with %s. Now shrink it: keep any smaller list that still fails", search.tried,
           show(&failing));
  const AvInts smallest = shrink(&search, av_ints_copy(&failing));
  mark_smallest(&search);
  av_notef(t, "No smaller variant of %s fails: it is the counterexample to report, after %d lists tried", show(&smallest),
           search.tried);
}

ALGOVIZ_TOPIC("agents/property-based-shrinking", run);
