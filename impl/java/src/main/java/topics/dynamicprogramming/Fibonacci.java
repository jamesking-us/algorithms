// Fibonacci three ways: plain recursion, recursion with a memo, and a table filled bottom-up.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.Arrays;

public final class Fibonacci {
    private Fibonacci() {}

    /** A memo slot whose answer has not been computed yet. */
    public static final int UNKNOWN = -1;

    /** Follow the definition directly. Nothing is remembered, so subproblems are solved repeatedly. */
    public static int naive(int n, TracedArray calls, Tracer t) {
        t.enter("fib", "n", n);
        calls.set(n, calls.toArray()[n] + 1); // tally how often each subproblem is solved
        int result;
        if (n < 2) {
            result = n;
        } else {
            int a = naive(n - 1, calls, t);
            int b = naive(n - 2, calls, t);
            result = a + b;
        }
        t.exit();
        return result;
    }

    /** The same recursion, but each answer is written in the memo and looked up from then on. */
    public static int memoized(int n, TracedArray memo, Tracer t) {
        t.enter("fib_memo", "n", n);
        int result = memo.get(n);
        if (result == UNKNOWN) {
            if (n < 2) {
                result = n;
            } else {
                int a = memoized(n - 1, memo, t);
                int b = memoized(n - 2, memo, t);
                result = a + b;
            }
            memo.set(n, result);
        }
        t.exit();
        return result;
    }

    /** No recursion: fill the table from the smallest subproblems upwards. */
    public static int tabulated(int n, Tracer t) {
        TracedArray table = t.array("table", new int[n + 1]);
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

    public static void run(Json input, Tracer t) {
        int n = input.get("n").asInt();
        TracedArray calls = t.array("calls", new int[n + 1]);
        naive(n, calls, t);
        t.note("Plain recursion is done. Next: the same recursion, but every answer is kept in a memo.");
        int[] unknown = new int[n + 1];
        Arrays.fill(unknown, UNKNOWN);
        TracedArray memo = t.array("memo", unknown);
        memoized(n, memo, t);
        t.note("Last: no recursion at all. Fill a table from the smallest subproblem up.");
        int answer = tabulated(n, t);
        t.set("answer", answer);
    }
}
