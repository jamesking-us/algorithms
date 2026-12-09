// Integer partitions: count the ways to write n as a sum with the p(n, k) table, then list them, largest parts first.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class IntegerPartitions {
    private IntegerPartitions() {}

    /** Fill p(m, k), the number of partitions of m into parts no larger than k, for k &lt;= m &lt;= n. */
    public static int countPartitions(TracedGrid p, int n) {
        p.set(0, 0, 1); // zero has one partition: the empty sum
        for (int m = 1; m <= n; m++) {
            p.set(m, 0, 0); // a positive number cannot be made from no parts
            for (int k = 1; k <= m; k++) {
                // Either no part is as large as k, or one part is k and the rest is a partition of m - k.
                int without = p.get(m, k - 1);
                int rest = m - k;
                int withK = p.get(rest, Math.min(k, rest));
                p.set(m, k, without + withK);
            }
        }
        p.mark(n, n, "path");
        return p.value(n, n);
    }

    /** Every way to finish the partition in {@code picked}: parts summing to rest, none larger than largest. */
    private static void generate(TracedGrid p, Tracer t, TracedStack parts, List<Integer> picked, int rest,
            int largest, List<List<Integer>> found) {
        t.enter("partitions", "rest", rest, "largest", largest);
        p.get(rest, largest); // how many partitions this call will list
        if (rest == 0) {
            found.add(new ArrayList<>(picked));
            t.set("partitions listed", found.size());
            t.set("latest", picked.stream().map(String::valueOf).collect(Collectors.joining(" + ")));
        }
        for (int part = largest; part >= 1; part--) {
            // Try the biggest next part first: that gives reverse lexicographic order.
            picked.add(part);
            parts.push(part);
            int remaining = rest - part;
            generate(p, t, parts, picked, remaining, Math.min(part, remaining), found);
            picked.remove(picked.size() - 1);
            parts.pop();
        }
        t.exit();
    }

    /** Return every partition of n, each as its parts from largest to smallest, in reverse lexicographic order. */
    public static List<List<Integer>> partitions(Tracer t, int n) {
        List<String> rows = new ArrayList<>();
        List<String> cols = new ArrayList<>();
        for (int m = 0; m <= n; m++) {
            rows.add("m=" + m);
            cols.add("k=" + m);
        }
        TracedGrid p = t.table("counts", rows, cols); // counts[m][k] is p(m, k)
        t.legend("path", "p(n): the number of partitions");
        countPartitions(p, n);
        TracedStack parts = t.stack("parts");
        List<List<Integer>> found = new ArrayList<>();
        generate(p, t, parts, new ArrayList<>(), n, n, found);
        return found;
    }

    public static void run(Json input, Tracer t) {
        partitions(t, input.get("n").asInt());
    }
}
