// Integer partitions: count the ways to write n as a sum with the p(n, k) table, then list them, largest parts first.
#include "algoviz/topic.h"

typedef AV_VEC(AvInts) Partitions;

static int min_int(int a, int b) { return a < b ? a : b; }

// Fill p(m, k), the number of partitions of m into parts no larger than k, for k <= m <= n.
static int count_partitions(AvGrid *p, int n) {
  av_grid_set(p, 0, 0, 1);  // zero has one partition: the empty sum
  for (int m = 1; m <= n; m++) {
    av_grid_set(p, m, 0, 0);  // a positive number cannot be made from no parts
    for (int k = 1; k <= m; k++) {
      // Either no part is as large as k, or one part is k and the rest is a partition of m - k.
      const int without = av_grid_get(p, m, k - 1);
      const int rest = m - k;
      const int with_k = av_grid_get(p, rest, min_int(k, rest));
      av_grid_set(p, m, k, without + with_k);
    }
  }
  av_grid_mark(p, n, n, "path");
  return av_grid_value(p, n, n);
}

// Every way to finish the partition in `picked`: parts summing to `rest`, none larger than `largest`.
static void generate(AvGrid *p, AvTracer *t, AvStack *parts, AvInts *picked, int rest, int largest,
                     Partitions *found) {
  av_enter_with(t, "partitions", {"rest", av_int(rest)}, {"largest", av_int(largest)});
  av_grid_get(p, rest, largest);  // how many partitions this call will list
  if (rest == 0) {
    av_push(found, av_ints_copy(picked));
    av_set(t, "partitions listed", av_int(found->len));
    const char *latest = "";
    for (int i = 0; i < picked->len; i++) {
      latest = av_format("%s%s%d", latest, i > 0 ? " + " : "", picked->items[i]);
    }
    av_set(t, "latest", av_str(latest));
  }
  for (int part = largest; part >= 1; part--) {
    // Try the biggest next part first: that gives reverse lexicographic order.
    av_push(picked, part);
    av_stack_push(parts, part);
    const int remaining = rest - part;
    generate(p, t, parts, picked, remaining, min_int(part, remaining), found);
    picked->len--;
    av_stack_pop(parts);
  }
  av_exit(t);
}

// Return every partition of n, each as its parts from largest to smallest, in reverse lexicographic order.
static Partitions integer_partitions(AvTracer *t, int n) {
  const char **rows = AV_NEW(const char *, n + 1);
  const char **cols = AV_NEW(const char *, n + 1);
  for (int m = 0; m <= n; m++) {
    rows[m] = av_format("m=%d", m);
    cols[m] = av_format("k=%d", m);
  }
  AvGrid *p = av_table(t, "counts", rows, n + 1, cols, n + 1);  // counts[m][k] is p(m, k)
  av_legend(t, "path", "p(n): the number of partitions");
  count_partitions(p, n);
  AvStack *parts = av_stack(t, "parts", NULL);
  Partitions found = {0};
  AvInts picked = {0};
  generate(p, t, parts, &picked, n, n, &found);
  return found;
}

static void run(const AvJson *input, AvTracer *t) { integer_partitions(t, (int)av_get_int(input, "n")); }

ALGOVIZ_TOPIC("recursion/integer-partitions", run);
