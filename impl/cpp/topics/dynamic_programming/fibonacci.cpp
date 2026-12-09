// Fibonacci three ways: plain recursion, recursion with a memo, and a table filled bottom-up.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int UNKNOWN = -1;  // a memo slot whose answer has not been computed yet

// Follow the definition directly. Nothing is remembered, so subproblems are solved repeatedly.
int fib_naive(int n, TracedArray& calls, Tracer& t) {
  t.enter("fib", {{"n", n}});
  calls.set(n, calls.to_vector()[n] + 1);  // tally how often each subproblem is solved
  int result;
  if (n < 2) {
    result = n;
  } else {
    int a = fib_naive(n - 1, calls, t);
    int b = fib_naive(n - 2, calls, t);
    result = a + b;
  }
  t.exit();
  return result;
}

// The same recursion, but each answer is written in the memo and looked up from then on.
int fib_memo(int n, TracedArray& memo, Tracer& t) {
  t.enter("fib_memo", {{"n", n}});
  int result = memo.get(n);
  if (result == UNKNOWN) {
    if (n < 2) {
      result = n;
    } else {
      int a = fib_memo(n - 1, memo, t);
      int b = fib_memo(n - 2, memo, t);
      result = a + b;
    }
    memo.set(n, result);
  }
  t.exit();
  return result;
}

// No recursion: fill the table from the smallest subproblems upwards.
int fib_table(int n, Tracer& t) {
  TracedArray table = t.array("table", std::vector<int>(n + 1, 0));
  table.set(0, 0);
  if (n >= 1) {
    table.set(1, 1);
  }
  for (int i = 2; i <= n; i++) {
    int a = table.get(i - 1);
    int b = table.get(i - 2);
    table.set(i, a + b);
  }
  int answer = table.get(n);
  table.mark(n, "path");
  return answer;
}

void run(const Json& input, Tracer& t) {
  const int n = static_cast<int>(input["n"].as_int());
  TracedArray calls = t.array("calls", std::vector<int>(n + 1, 0));
  fib_naive(n, calls, t);
  t.note("Plain recursion is done. Next: the same recursion, but every answer is kept in a memo.");
  TracedArray memo = t.array("memo", std::vector<int>(n + 1, UNKNOWN));
  fib_memo(n, memo, t);
  t.note("Last: no recursion at all. Fill a table from the smallest subproblem up.");
  int answer = fib_table(n, t);
  t.set("answer", answer);
}

ALGOVIZ_TOPIC("dynamic-programming/fibonacci", run)

}  // namespace
