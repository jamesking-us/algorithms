// Packing a context window: each retrieved chunk costs tokens and has a relevance score, and the
// prompt has a token budget. Three ways to choose: take chunks by score, take them by score per token,
// or find the best set exactly with the 0/1 knapsack recurrence. The first two are quick and can be
// wrong; the third is always right and costs a table.
//
// The chunks, their token counts and their scores are made up: no retriever or model runs here.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class ContextPacking {
    // The columns of the chunks table.
    private static final int TOKENS = 0, SCORE = 1, PER_100 = 2, BY_SCORE = 3, BY_DENSITY = 4, OPTIMAL = 5;
    private static final int USED = 0, TOTAL = 1; // the columns of the results table

    private ContextPacking() {}

    /** A retrieved chunk: what it costs and what it is worth. */
    public record Chunk(int tokens, int score) {}

    /** Is chunk a strictly better than chunk b? Densities are compared by cross-multiplying, with no division. */
    public static boolean better(Chunk a, Chunk b, boolean byDensity) {
        if (byDensity) {
            return a.score() * b.tokens() > b.score() * a.tokens();
        }
        return a.score() > b.score();
    }

    /** The chunks from best to worst: by score, or by score per token. Equal ones stay in input order. */
    public static List<Integer> ranked(List<Chunk> chunks, boolean byDensity) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < chunks.size(); i++) {
            int at = order.size();
            while (at > 0 && better(chunks.get(i), chunks.get(order.get(at - 1)), byDensity)) {
                at--;
            }
            order.add(at, i);
        }
        return order;
    }

    /** Go down the ranking and take every chunk that still fits. */
    public static List<Integer> greedy(List<Chunk> chunks, int budget, boolean byDensity, int column, TracedGrid table, Tracer t) {
        List<Integer> chosen = new ArrayList<>();
        int left = budget;
        for (int i : ranked(chunks, byDensity)) {
            t.set("budget left", left);
            if (table.get(i, TOKENS) <= left) {
                left -= chunks.get(i).tokens();
                chosen.add(i);
                table.setText(i, column, "in");
                table.mark(i, column, "done");
            } else {
                table.setText(i, column, "out");
                table.mark(i, column, "rejected");
            }
        }
        t.set("budget left", left);
        return chosen;
    }

    /** The largest number of tokens that divides every cost and the budget: the table needs one column per unit. */
    public static int unitOf(List<Chunk> chunks, int budget) {
        int unit = budget;
        for (Chunk chunk : chunks) {
            int a = unit;
            int b = chunk.tokens();
            while (b != 0) {
                int rest = a % b;
                a = b;
                b = rest;
            }
            unit = a;
        }
        return unit;
    }

    /**
     * The best set exactly. best[c] is the highest score reachable with c units of budget and the
     * chunks seen so far; a chunk either leaves best[c] alone or improves it to best[c - cost] + score.
     */
    public static List<Integer> optimal(List<Chunk> chunks, int budget, int unit, TracedArray best, TracedGrid table) {
        int capacity = budget / unit;
        boolean[][] took = new boolean[chunks.size()][capacity + 1];
        for (int i = 0; i < chunks.size(); i++) {
            int cost = chunks.get(i).tokens() / unit;
            table.mark(i, TOKENS, "active");
            for (int c = capacity; c >= cost; c--) { // downwards, so that a chunk is not used twice
                int withChunk = best.peek(c - cost) + chunks.get(i).score();
                if (withChunk > best.peek(c)) {
                    best.set(c, withChunk);
                    took[i][c] = true;
                }
            }
            table.mark(i, TOKENS, "idle");
        }

        // Walk back from the full budget to read off which chunks the best score used.
        List<Integer> chosen = new ArrayList<>();
        int c = capacity;
        for (int i = chunks.size() - 1; i >= 0; i--) {
            if (took[i][c]) {
                chosen.add(i);
                c -= chunks.get(i).tokens() / unit;
                table.setText(i, OPTIMAL, "in");
                table.mark(i, OPTIMAL, "done");
            } else {
                table.setText(i, OPTIMAL, "out");
                table.mark(i, OPTIMAL, "rejected");
            }
        }
        Collections.reverse(chosen);
        return chosen;
    }

    /** Write a policy's tokens used and total score into the results table. Returns the score. */
    private static int report(TracedGrid results, int row, List<Chunk> chunks, List<Integer> chosen) {
        int used = 0;
        int score = 0;
        for (int i : chosen) {
            used += chunks.get(i).tokens();
            score += chunks.get(i).score();
        }
        results.set(row, USED, used);
        results.set(row, TOTAL, score);
        return score;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "In the prompt");
        t.legend("rejected", "Left out");
        t.legend("target", "The best score possible");
        t.legend("frontier", "Below the best");
        List<String> names = new ArrayList<>();
        List<Chunk> chunks = new ArrayList<>();
        for (Json chunk : input.get("chunks").asList()) {
            names.add(chunk.get(0).asString());
            chunks.add(new Chunk(chunk.get(1).asInt(), chunk.get(2).asInt()));
        }
        int budget = input.get("budget").asInt();
        TracedGrid table = t.table("chunks", names, List.of("tokens", "score", "per 100", "by score", "by density", "optimal"));
        for (int i = 0; i < chunks.size(); i++) {
            table.set(i, TOKENS, chunks.get(i).tokens());
            table.set(i, SCORE, chunks.get(i).score());
            table.set(i, PER_100, chunks.get(i).score() * 100 / chunks.get(i).tokens());
        }
        TracedGrid results =
                t.table("results", List.of("greedy by score", "greedy by density", "optimal"), List.of("tokens used", "score"));
        t.set("budget", budget);

        int byScore = report(results, 0, chunks, greedy(chunks, budget, false, BY_SCORE, table, t));
        int byDensity = report(results, 1, chunks, greedy(chunks, budget, true, BY_DENSITY, table, t));
        t.set("budget left", null);

        int unit = unitOf(chunks, budget);
        TracedArray best = t.array("best score by budget", new int[budget / unit + 1]);
        t.note("The exact answer: one bar per " + unit + " tokens of budget, raised chunk by chunk");
        int bestScore = report(results, 2, chunks, optimal(chunks, budget, unit, best, table));

        results.mark(0, TOTAL, byScore == bestScore ? "target" : "frontier");
        results.mark(1, TOTAL, byDensity == bestScore ? "target" : "frontier");
        results.mark(2, TOTAL, "target");
        List<String> missed = new ArrayList<>();
        if (byScore < bestScore) {
            missed.add("by score");
        }
        if (byDensity < bestScore) {
            missed.add("by density");
        }
        if (missed.isEmpty()) {
            t.note("Both greedy rules find the best score, " + bestScore);
        } else {
            t.note("The best score is " + bestScore + ". Greedy " + String.join(" and greedy ", missed) + " missed it");
        }
    }
}
