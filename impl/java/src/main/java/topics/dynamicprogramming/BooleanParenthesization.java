// Boolean parenthesization: in how many ways can brackets be put into T|F&T^F so that it comes out true?
//
// Two tables over the stretches of the expression: the ways each stretch can be true, and false.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BooleanParenthesization {
    private BooleanParenthesization() {}

    /** The expression alternates operands (T, F) and operators (& | ^), starting and ending with an operand. */
    public static int countTrue(TracedText expression, Tracer t) {
        int n = (expression.size() + 1) / 2; // operand k is at position 2k, the operator after it at 2k + 1
        List<String> names = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            names.add(String.valueOf(expression.peek(2 * k)) + (k + 1));
        }
        TracedGrid whenTrue = t.table("true", names, names); // true[i][j]: the ways operands i..j can be bracketed to give T
        TracedGrid whenFalse = t.table("false", names, names); // false[i][j]: the same for F

        for (int i = 0; i < n; i++) {
            if (expression.get(2 * i) == 'T') {
                whenTrue.set(i, i, 1);
                whenFalse.set(i, i, 0);
            } else {
                whenTrue.set(i, i, 0);
                whenFalse.set(i, i, 1);
            }
        }

        for (int length = 2; length <= n; length++) {
            for (int i = 0; i + length <= n; i++) {
                int j = i + length - 1;
                expression.range("stretch", 2 * i, 2 * j);
                int waysTrue = 0;
                int waysFalse = 0;
                for (int k = i; k < j; k++) {
                    // The operator after operand k is applied last: to i..k on its left and k+1..j on its right.
                    char op = expression.get(2 * k + 1);
                    int leftTrue = whenTrue.get(i, k);
                    int leftFalse = whenFalse.get(i, k);
                    int rightTrue = whenTrue.get(k + 1, j);
                    int rightFalse = whenFalse.get(k + 1, j);
                    int both = (leftTrue + leftFalse) * (rightTrue + rightFalse); // every pairing of the two sides
                    if (op == '&') {
                        waysTrue += leftTrue * rightTrue;
                        waysFalse += both - leftTrue * rightTrue;
                    } else if (op == '|') {
                        waysTrue += both - leftFalse * rightFalse;
                        waysFalse += leftFalse * rightFalse;
                    } else { // '^'
                        waysTrue += leftTrue * rightFalse + leftFalse * rightTrue;
                        waysFalse += leftTrue * rightTrue + leftFalse * rightFalse;
                    }
                }
                whenTrue.set(i, j, waysTrue);
                whenFalse.set(i, j, waysFalse);
            }
        }
        expression.range("stretch", 1, 0);
        whenTrue.mark(0, n - 1, "done");
        t.set("ways to get true", whenTrue.value(0, n - 1));
        return whenTrue.value(0, n - 1);
    }

    public static void run(Json input, Tracer t) {
        countTrue(t.text("expression", input.get("expression").asString()), t);
    }
}
