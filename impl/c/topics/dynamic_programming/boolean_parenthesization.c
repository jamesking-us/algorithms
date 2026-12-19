// Boolean parenthesization: in how many ways can brackets be put into T|F&T^F so that it comes out true?
//
// Two tables over the stretches of the expression: the ways each stretch can be true, and false.
#include "algoviz/topic.h"

// `expression` alternates operands (T, F) and operators (& | ^), starting and ending with an operand.
static int count_true(AvText *expression, AvTracer *t) {
  const int n = (av_text_size(expression) + 1) / 2;  // operand k is at position 2k, the operator after it at 2k + 1
  const char **names = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    names[k] = av_format("%c%d", av_text_peek(expression, 2 * k), k + 1);
  }
  AvGrid *when_true = av_table(t, "true", names, n, names, n);    // true[i][j]: the ways operands i..j can be bracketed to give T
  AvGrid *when_false = av_table(t, "false", names, n, names, n);  // false[i][j]: the same for F

  for (int i = 0; i < n; i++) {
    if (av_text_get(expression, 2 * i) == 'T') {
      av_grid_set(when_true, i, i, 1);
      av_grid_set(when_false, i, i, 0);
    } else {
      av_grid_set(when_true, i, i, 0);
      av_grid_set(when_false, i, i, 1);
    }
  }

  for (int length = 2; length <= n; length++) {
    for (int i = 0; i + length <= n; i++) {
      const int j = i + length - 1;
      av_text_range(expression, "stretch", 2 * i, 2 * j);
      int ways_true = 0;
      int ways_false = 0;
      for (int k = i; k < j; k++) {
        // The operator after operand k is applied last: to i..k on its left and k+1..j on its right.
        char op = av_text_get(expression, 2 * k + 1);
        int left_true = av_grid_get(when_true, i, k);
        int left_false = av_grid_get(when_false, i, k);
        int right_true = av_grid_get(when_true, k + 1, j);
        int right_false = av_grid_get(when_false, k + 1, j);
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
      av_grid_set(when_true, i, j, ways_true);
      av_grid_set(when_false, i, j, ways_false);
    }
  }
  av_text_range(expression, "stretch", 1, 0);
  av_grid_mark(when_true, 0, n - 1, "done");
  av_set(t, "ways to get true", av_int(av_grid_value(when_true, 0, n - 1)));
  return av_grid_value(when_true, 0, n - 1);
}

static void run(const AvJson *input, AvTracer *t) {
  AvText *expression = av_text(t, "expression", av_get_str(input, "expression"));
  count_true(expression, t);
}

ALGOVIZ_TOPIC("dynamic-programming/boolean-parenthesization", run);
