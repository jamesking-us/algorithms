// Recursion and the call stack: two small recursive functions, watched one call at a time.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class CallStack {
    private CallStack() {}

    /** n! is n times (n - 1)!, and 0! is 1. results[k] shows what the call for k returned. */
    public static int factorial(int n, TracedArray results, Tracer t) {
        t.enter("factorial", "n", n);
        results.pointer("n", n);
        int result;
        if (n == 0) {
            result = 1; // the base case: no further call
        } else {
            int smaller = factorial(n - 1, results, t);
            results.pointer("n", n);
            result = n * smaller; // this multiplication had to wait for the call to return
        }
        results.set(n, result);
        t.exit();
        return result;
    }

    /** The sum of values[i], values[i + 1], ... to the end. sums[k] shows what the call for k returned. */
    public static int sumFrom(TracedArray values, int i, TracedArray sums, Tracer t) {
        t.enter("sum_from", "i", i);
        sums.pointer("i", i);
        int result;
        if (i == values.size()) {
            result = 0; // the base case: nothing is left to add
        } else {
            int first = values.get(i);
            int rest = sumFrom(values, i + 1, sums, t);
            sums.pointer("i", i);
            result = first + rest; // this addition had to wait for the call to return
        }
        sums.set(i, result);
        t.exit();
        return result;
    }

    public static void run(Json input, Tracer t) {
        if (input.has("n")) {
            int n = input.get("n").asInt();
            int answer = factorial(n, t.array("results", new int[n + 1]), t);
            t.set("factorial", answer);
        }
        if (input.has("values")) {
            TracedArray values = t.array("values", input.get("values"));
            int answer = sumFrom(values, 0, t.array("sums", new int[values.size() + 1]), t);
            t.set("sum", answer);
        }
    }
}
