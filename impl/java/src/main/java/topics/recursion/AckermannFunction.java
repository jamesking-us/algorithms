// Ackermann function: a total, computable function that grows faster than any primitive recursive one.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Evaluates A(m, n) by the definition, counting calls and plotting how deep the stack is. */
public final class AckermannFunction {
    private final TracedGrid values; // values[m][n] = A(m, n), written each time a call returns it
    private final TracedPlot depth;
    private final Tracer t;
    private int calls = 0;

    private AckermannFunction(TracedGrid values, TracedPlot depth, Tracer t) {
        this.values = values;
        this.depth = depth;
        this.t = t;
    }

    private int a(int m, int n, int level) {
        t.enter("A", "m", m, "n", n);
        calls++;
        t.set("calls", calls);
        depth.add("stack depth", calls, level);
        int result;
        if (m == 0) {
            result = n + 1;
        } else if (n == 0) {
            result = a(m - 1, 1, level + 1);
        } else {
            int inner = a(m, n - 1, level + 1); // the inner call must finish before the outer can start
            result = a(m - 1, inner, level + 1);
        }
        values.set(m, n, result);
        t.exit();
        return result;
    }

    /** A(m, n), untraced, keeping in widest[0] the largest second argument of any call. It sizes the table. */
    static int widestN(int m, int n, int[] widest) {
        widest[0] = Math.max(widest[0], n);
        if (m == 0) {
            return n + 1;
        }
        if (n == 0) {
            return widestN(m - 1, 1, widest);
        }
        int inner = widestN(m, n - 1, widest);
        return widestN(m - 1, inner, widest);
    }

    public static void run(Json input, Tracer t) {
        int m = input.get("m").asInt();
        int n = input.get("n").asInt();
        int[] widest = {0};
        widestN(m, n, widest);
        List<String> rows = new ArrayList<>();
        List<String> cols = new ArrayList<>();
        for (int r = 0; r <= m; r++) {
            rows.add("m=" + r);
        }
        for (int c = 0; c <= widest[0]; c++) {
            cols.add(String.valueOf(c));
        }
        TracedGrid values = t.table("values", rows, cols);
        TracedPlot depth = t.plot("depth", List.of("stack depth"), "call", "depth");
        AckermannFunction ackermann = new AckermannFunction(values, depth, t);
        int result = ackermann.a(m, n, 1);
        values.mark(m, n, "done");
        t.set("A", result);
    }
}
