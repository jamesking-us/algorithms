// Catalan numbers: count the ways to write n matching pairs of brackets, from the counts for fewer pairs.
#include "algoviz/topic.h"

// Every sequence of matching brackets with this many pairs, written as "(" inside ")" after.
// They come grouped by how many pairs the first bracket encloses, as in the recurrence.
static AvStrs bracket_sequences(int pairs) {
  AvStrs found = {0};
  if (pairs == 0) {
    av_push(&found, "");
    return found;
  }
  for (int inside = 0; inside < pairs; inside++) {
    AvStrs as = bracket_sequences(inside);
    for (int x = 0; x < as.len; x++) {
      AvStrs bs = bracket_sequences(pairs - 1 - inside);
      for (int y = 0; y < bs.len; y++) {
        av_push(&found, av_format("(%s)%s", as.items[x], bs.items[y]));
      }
    }
  }
  return found;
}

// Return C(n), the number of sequences of n matching bracket pairs, and list the sequences of `listed` pairs.
static int catalan(int n, int listed, AvTracer *t) {
  const char **sizes = AV_NEW(const char *, n + 1);
  for (int m = 0; m <= n; m++) {
    sizes[m] = av_format("%d", m);
  }
  AvGrid *numbers = av_table(t, "catalan", ((const char *[]){"C"}), 1, sizes, n + 1);  // catalan[m]: C(m)
  const char **pair_labels = AV_NEW(const char *, n);
  for (int m = 1; m <= n; m++) {
    pair_labels[m - 1] = m == 1 ? "1 pair" : av_format("%d pairs", m);
  }
  AvGrid *terms = av_table(t, "terms", pair_labels, n, sizes, n);
  // terms[m - 1][i]: the sequences of m pairs whose first bracket encloses i pairs, C(i) * C(m - 1 - i)
  av_grid_set(numbers, 0, 0, 1);  // one sequence with no brackets: the empty one

  for (int m = 1; m <= n; m++) {
    int total = 0;
    for (int i = 0; i < m; i++) {
      int inside = av_grid_get(numbers, 0, i);         // what the first bracket encloses
      int after = av_grid_get(numbers, 0, m - 1 - i);  // what follows it
      av_grid_set(terms, m - 1, i, inside * after);
      total += inside * after;
    }
    av_grid_set(numbers, 0, m, total);
  }
  av_set(t, av_format("C(%d)", n), av_int(av_grid_value(numbers, 0, n)));

  // Write out the sequences of `listed` pairs, one group of the recurrence at a time.
  for (int pairs_inside = 0; pairs_inside < listed; pairs_inside++) {
    int pairs_after = listed - 1 - pairs_inside;
    const char *shape = av_format("(%d)%d", pairs_inside, pairs_after);
    AvText *group = av_text(t, shape, "");  // named after its shape: ( inside ) after
    av_grid_mark(terms, listed - 1, pairs_inside, "active");
    AvStrs as = bracket_sequences(pairs_inside);
    for (int x = 0; x < as.len; x++) {
      AvStrs bs = bracket_sequences(pairs_after);
      for (int y = 0; y < bs.len; y++) {
        const char *separator = av_text_size(group) == 0 ? "" : " ";
        av_text_append(group, av_format("%s(%s)%s", separator, as.items[x], bs.items[y]));
      }
    }
    av_grid_mark(terms, listed - 1, pairs_inside, "done");
  }
  return av_grid_value(numbers, 0, n);
}

static void run(const AvJson *input, AvTracer *t) {
  catalan((int)av_get_int(input, "n"), (int)av_get_int(input, "list"), t);
}

ALGOVIZ_TOPIC("dynamic-programming/catalan-numbers", run);
