// Recursion and the call stack: two small recursive functions, watched one call at a time.
#include "algoviz/topic.h"

// n! is n times (n - 1)!, and 0! is 1. results[k] shows what the call for k returned.
static int factorial(int n, AvArray *results, AvTracer *t) {
  av_enter_with(t, "factorial", {"n", av_int(n)});
  av_array_pointer(results, "n", n);
  int result;
  if (n == 0) {
    result = 1;  // the base case: no further call
  } else {
    const int smaller = factorial(n - 1, results, t);
    av_array_pointer(results, "n", n);
    result = n * smaller;  // this multiplication had to wait for the call to return
  }
  av_array_set(results, n, result);
  av_exit(t);
  return result;
}

// The sum of values[i], values[i + 1], ... to the end. sums[k] shows what the call for k returned.
static int sum_from(AvArray *values, int i, AvArray *sums, AvTracer *t) {
  av_enter_with(t, "sum_from", {"i", av_int(i)});
  av_array_pointer(sums, "i", i);
  int result;
  if (i == av_array_size(values)) {
    result = 0;  // the base case: nothing is left to add
  } else {
    const int first = av_array_get(values, i);
    const int rest = sum_from(values, i + 1, sums, t);
    av_array_pointer(sums, "i", i);
    result = first + rest;  // this addition had to wait for the call to return
  }
  av_array_set(sums, i, result);
  av_exit(t);
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  if (av_has(input, "n")) {
    const int n = (int)av_get_int(input, "n");
    AvArray *results = av_array(t, "results", AV_NEW(int, n + 1), n + 1);
    const int answer = factorial(n, results, t);
    av_set(t, "factorial", av_int(answer));
  }
  if (av_has(input, "values")) {
    AvArray *values = av_array_json(t, "values", av_get(input, "values"));
    AvArray *sums = av_array(t, "sums", AV_NEW(int, av_array_size(values) + 1), av_array_size(values) + 1);
    const int answer = sum_from(values, 0, sums, t);
    av_set(t, "sum", av_int(answer));
  }
}

ALGOVIZ_TOPIC("recursion/call-stack", run);
