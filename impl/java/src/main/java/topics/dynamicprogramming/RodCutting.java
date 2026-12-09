// Rod cutting: cut a rod into pieces that sell for the most in total.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class RodCutting {
    private RodCutting() {}

    /**
     * price[k] is what a piece of length k sells for; price[0] is 0.
     *
     * <p>Return the lengths of the pieces that earn the most from a rod of length price.size() - 1.
     */
    public static List<Integer> solve(TracedArray price, Tracer t) {
        int n = price.size() - 1;
        TracedArray dp = t.array("dp", new int[n + 1]); // dp[length]: the most a rod of that length can earn
        TracedArray cut = t.array("cut", new int[n + 1]); // cut[length]: the piece to cut off first to earn it

        for (int length = 1; length <= n; length++) {
            dp.pointer("length", length);
            int best = -1;
            int bestPiece = 0;
            for (int piece = 1; piece <= length; piece++) {
                int sold = price.get(piece);
                int rest = dp.get(length - piece);
                if (sold + rest > best) {
                    best = sold + rest;
                    bestPiece = piece;
                }
            }
            dp.set(length, best);
            cut.set(length, bestPiece);
        }
        int revenue = dp.get(n);
        t.set("revenue", revenue);

        // Walk back: cut off the recorded first piece, then do the same with what is left.
        List<Integer> pieces = new ArrayList<>();
        int remaining = n;
        while (remaining > 0) {
            int piece = cut.get(remaining);
            cut.mark(remaining, "path");
            pieces.add(piece);
            remaining -= piece;
        }
        return pieces;
    }

    public static void run(Json input, Tracer t) {
        int[] listed = input.get("prices").asIntArray();
        int[] prices = new int[listed.length + 1];
        System.arraycopy(listed, 0, prices, 1, listed.length);
        solve(t.array("price", prices), t);
    }
}
