// Boolean parenthesization: in how many ways can brackets be put into T|F&T^F so that it comes out true?
//
// Two tables over the stretches of the expression: the ways each stretch can be true, and false.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// `expression` alternates operands (T, F) and operators (& | ^), starting and ending with an operand.
int count_true(TracedText& expression, Tracer& t) {
  const int n = (expression.size() + 1) / 2;  // operand k is at position 2k, the operator after it at 2k + 1
  std::vector<std::string> names;
  for (int k = 0; k < n; k++) {
    names.push_back(std::string(1, expression.peek(2 * k)) + std::to_string(k + 1));
  }
  TracedGrid when_true = t.table("true", names, names);    // true[i][j]: the ways operands i..j can be bracketed to give T
  TracedGrid when_false = t.table("false", names, names);  // false[i][j]: the same for F

  for (int i = 0; i < n; i++) {
    if (expression.get(2 * i) == 'T') {
      when_true.set(i, i, 1);
      when_false.set(i, i, 0);
    } else {
      when_true.set(i, i, 0);
      when_false.set(i, i, 1);
    }
  }

  for (int length = 2; length <= n; length++) {
    for (int i = 0; i + length <= n; i++) {
      const int j = i + length - 1;
      expression.range("stretch", 2 * i, 2 * j);
      int ways_true = 0;
      int ways_false = 0;
      for (int k = i; k < j; k++) {
        // The operator after operand k is applied last: to i..k on its left and k+1..j on its right.
        char op = expression.get(2 * k + 1);
        int left_true = when_true.get(i, k);
        int left_false = when_false.get(i, k);
        int right_true = when_true.get(k + 1, j);
        int right_false = when_false.get(k + 1, j);
        int both = (left_true + left_false) * (right_true + right_false);  // every pairing of the two sides
        if (op == '&') {
          ways_true += left_true * right_true;
          ways_false += both - left_true * right_true;
        } else if (op == '|') {
          ways_true += both - left_false * right_false;
          ways_false += left_false * right_false;
        } else {  // '^'
          ways_true += left_true * right_false + left_false * right_true;
          ways_false += left_true * right_true + left_false * right_false;
        }
      }
      when_true.set(i, j, ways_true);
      when_false.set(i, j, ways_false);
    }
  }
  expression.range("stretch", 1, 0);
  when_true.mark(0, n - 1, "done");
  t.set("ways to get true", when_true.value(0, n - 1));
  return when_true.value(0, n - 1);
}

void run(const Json& input, Tracer& t) {
  TracedText expression = t.text("expression", input["expression"].as_string());
  count_true(expression, t);
}

ALGOVIZ_TOPIC("dynamic-programming/boolean-parenthesization", run)

}  // namespace
