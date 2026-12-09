// Recursion and the call stack: two small recursive functions, watched one call at a time.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// n! is n times (n - 1)!, and 0! is 1. results[k] shows what the call for k returned.
int factorial(int n, TracedArray& results, Tracer& t) {
  t.enter("factorial", {{"n", n}});
  results.pointer("n", n);
  int result;
  if (n == 0) {
    result = 1;  // the base case: no further call
  } else {
    const int smaller = factorial(n - 1, results, t);
    results.pointer("n", n);
    result = n * smaller;  // this multiplication had to wait for the call to return
  }
  results.set(n, result);
  t.exit();
  return result;
}

// The sum of values[i], values[i + 1], ... to the end. sums[k] shows what the call for k returned.
int sum_from(TracedArray& values, int i, TracedArray& sums, Tracer& t) {
  t.enter("sum_from", {{"i", i}});
  sums.pointer("i", i);
  int result;
  if (i == values.size()) {
    result = 0;  // the base case: nothing is left to add
  } else {
    const int first = values.get(i);
    const int rest = sum_from(values, i + 1, sums, t);
    sums.pointer("i", i);
    result = first + rest;  // this addition had to wait for the call to return
  }
  sums.set(i, result);
  t.exit();
  return result;
}

void run(const Json& input, Tracer& t) {
  if (input.contains("n")) {
    const int n = static_cast<int>(input["n"].as_int());
    TracedArray results = t.array("results", std::vector<int>(n + 1, 0));
    const int answer = factorial(n, results, t);
    t.set("factorial", answer);
  }
  if (input.contains("values")) {
    TracedArray values = t.array("values", input["values"]);
    TracedArray sums = t.array("sums", std::vector<int>(values.size() + 1, 0));
    const int answer = sum_from(values, 0, sums, t);
    t.set("sum", answer);
  }
}

ALGOVIZ_TOPIC("recursion/call-stack", run)

}  // namespace
