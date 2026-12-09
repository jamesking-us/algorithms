// Matrix-chain multiplication: the order of multiplying a chain of matrices that costs least.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MatrixChainMultiplication {
    private MatrixChainMultiplication() {}

    /** The fewest scalar multiplications for a chain, and an order that achieves it, written with brackets. */
    public record Plan(int cost, String order) {}

    /** Matrix k (counting from 0) has dims[k] rows and dims[k + 1] columns. Return the cheapest plan. */
    public static Plan solve(int[] dims, Tracer t) {
        int n = dims.length - 1;
        List<String> names = new ArrayList<>();
        List<String> rowLabels = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            names.add(String.valueOf((char) ('A' + k))); // the matrices are called A, B, C, ...
            rowLabels.add(names.get(k) + " " + dims[k] + "x" + dims[k + 1]);
        }
        TracedGrid dp = t.table("dp", rowLabels, names); // dp[i][j]: the cheapest way to multiply matrices i..j
        int[][] split = new int[n][n]; // where that cheapest way makes its last multiplication
        for (int i = 0; i < n; i++) {
            dp.set(i, i, 0); // a single matrix needs no multiplication
        }

        for (int length = 2; length <= n; length++) {
            t.set("chain length", length);
            for (int i = 0; i + length <= n; i++) {
                int j = i + length - 1;
                int best = -1;
                for (int k = i; k < j; k++) {
                    int left = dp.get(i, k);
                    int right = dp.get(k + 1, j);
                    int cost = left + right + dims[i] * dims[k + 1] * dims[j + 1];
                    if (best == -1 || cost < best) {
                        best = cost;
                        split[i][j] = k;
                    }
                }
                dp.set(i, j, best);
            }
        }
        int cheapest = dp.value(0, n - 1);
        t.set("cost", cheapest);
        String order = parenthesize(dp, split, names, 0, n - 1);
        t.set("order", order);
        return new Plan(cheapest, order);
    }

    /** Mark the subchains that the best order multiplies, and write that order with brackets. */
    private static String parenthesize(TracedGrid dp, int[][] split, List<String> names, int i, int j) {
        if (i == j) {
            return names.get(i);
        }
        dp.mark(i, j, "path");
        int k = split[i][j];
        String left = parenthesize(dp, split, names, i, k);
        String right = parenthesize(dp, split, names, k + 1, j);
        return "(" + left + " " + right + ")";
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("dims").asIntArray(), t);
    }
}
