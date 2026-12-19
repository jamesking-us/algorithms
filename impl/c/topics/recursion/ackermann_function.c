// Ackermann function: a total, computable function that grows faster than any primitive recursive one.
#include "algoviz/topic.h"

// Evaluates A(m, n) by the definition, counting calls and plotting how deep the stack is.
typedef struct {
  AvGrid *values;  // values[m][n] = A(m, n), written each time a call returns it
  AvPlot *depth;
  AvTracer *t;
  int calls;
} Ackermann;

static int a(Ackermann *s, int m, int n, int level) {
  av_enter_with(s->t, "A", {"m", av_int(m)}, {"n", av_int(n)});
  s->calls++;
  av_set(s->t, "calls", av_int(s->calls));
  av_plot_add(s->depth, "stack depth", s->calls, level);
  int result = 0;
  if (m == 0) {
    result = n + 1;
  } else if (n == 0) {
    result = a(s, m - 1, 1, level + 1);
  } else {
    int inner = a(s, m, n - 1, level + 1);  // the inner call must finish before the outer can start
    result = a(s, m - 1, inner, level + 1);
  }
  av_grid_set(s->values, m, n, result);
  av_exit(s->t);
  return result;
}

// A(m, n), untraced, keeping in widest the largest second argument of any call. It sizes the table.
static int widest_n(int m, int n, int *widest) {
  if (n > *widest) *widest = n;
  if (m == 0) return n + 1;
  if (n == 0) return widest_n(m - 1, 1, widest);
  int inner = widest_n(m, n - 1, widest);
  return widest_n(m - 1, inner, widest);
}

static void run(const AvJson *input, AvTracer *t) {
  const int m = (int)av_get_int(input, "m");
  const int n = (int)av_get_int(input, "n");
  int widest = 0;
  widest_n(m, n, &widest);
  const char **rows = AV_NEW(const char *, m + 1);
  const char **cols = AV_NEW(const char *, widest + 1);
  for (int r = 0; r <= m; r++) rows[r] = av_format("m=%d", r);
  for (int c = 0; c <= widest; c++) cols[c] = av_format("%d", c);
  AvGrid *values = av_table(t, "values", rows, m + 1, cols, widest + 1);
  const char *series[] = {"stack depth"};
  AvPlot *depth = av_plot(t, "depth", series, 1, "call", "depth");
  Ackermann ackermann = {values, depth, t, 0};
  int result = a(&ackermann, m, n, 1);
  av_grid_mark(values, m, n, "done");
  av_set(t, "A", av_int(result));
}

ALGOVIZ_TOPIC("recursion/ackermann-function", run);
