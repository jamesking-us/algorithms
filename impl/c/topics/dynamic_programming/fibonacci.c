// Fibonacci three ways: plain recursion, recursion with a memo, and a table filled bottom-up.
#include "algoviz/topic.h"

static const int UNKNOWN = -1;  // a memo slot whose answer has not been computed yet

// Follow the definition directly. Nothing is remembered, so subproblems are solved repeatedly.
static int fib_naive(int n, AvArray *calls, AvTracer *t) {
  av_enter_with(t, "fib", {"n", av_int(n)});
  av_array_set(calls, n, av_array_peek(calls, n) + 1);  // tally how often each subproblem is solved
  int result;
  if (n < 2) {
    result = n;
  } else {
    int a = fib_naive(n - 1, calls, t);
    int b = fib_naive(n - 2, calls, t);
    result = a + b;
  }
  av_exit(t);
  return result;
}

// The same recursion, but each answer is written in the memo and looked up from then on.
static int fib_memo(int n, AvArray *memo, AvTracer *t) {
  av_enter_with(t, "fib_memo", {"n", av_int(n)});
  int result = av_array_get(memo, n);
  if (result == UNKNOWN) {
    if (n < 2) {
      result = n;
    } else {
      int a = fib_memo(n - 1, memo, t);
      int b = fib_memo(n - 2, memo, t);
      result = a + b;
    }
    av_array_set(memo, n, result);
  }
  av_exit(t);
  return result;
}

// No recursion: fill the table from the smallest subproblems upwards.
static int fib_table(int n, AvTracer *t) {
  AvArray *table = av_array(t, "table", AV_NEW(int, n + 1), n + 1);
  av_array_set(table, 0, 0);
  if (n >= 1) {
    av_array_set(table, 1, 1);
  }
  for (int i = 2; i <= n; i++) {
    int a = av_array_get(table, i - 1);
    int b = av_array_get(table, i - 2);
    av_array_set(table, i, a + b);
  }
  int answer = av_array_get(table, n);
  av_array_mark(table, n, "path");
  return answer;
}

static void run(const AvJson *input, AvTracer *t) {
  const int n = (int)av_get_int(input, "n");
  AvArray *calls = av_array(t, "calls", AV_NEW(int, n + 1), n + 1);
  fib_naive(n, calls, t);
  av_note(t, "Plain recursion is done. Next: the same recursion, but every answer is kept in a memo.");
  int *unknown = AV_NEW(int, n + 1);
  for (int i = 0; i <= n; i++) unknown[i] = UNKNOWN;
  AvArray *memo = av_array(t, "memo", unknown, n + 1);
  fib_memo(n, memo, t);
  av_note(t, "Last: no recursion at all. Fill a table from the smallest subproblem up.");
  int answer = fib_table(n, t);
  av_set(t, "answer", av_int(answer));
}

ALGOVIZ_TOPIC("dynamic-programming/fibonacci", run);
