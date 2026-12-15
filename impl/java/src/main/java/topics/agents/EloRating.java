// Elo ratings from pairwise comparisons: every model starts with the same rating. Before a comparison
// the ratings give an expected score for each side, from a logistic curve of the rating difference; after
// it, each rating moves by K times (actual score minus expected score). A surprising win moves the ratings
// a lot, an expected one hardly at all.
package topics.agents;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class EloRating {
    private EloRating() {}

    private static final double START = 1500.0; // everyone's first rating
    private static final double LN10 = 2.302585092994046;
    private static final int RATING = 0, WINS = 1, LOSSES = 2; // the columns of the table

    /** The chance the ratings give to the first side: 1 / (1 + 10^((opponent - rating) / 400)). */
    public static double expectedScore(double rating, double opponent) {
        return 1.0 / (1.0 + Fmath.exp((opponent - rating) / 400.0 * LN10));
    }

    /**
     * A stand-in for a judge comparing two answers: pick two models at random and let the first win
     * with the chance its hidden strength gives it. Return {winner, loser} pairs.
     */
    public static List<int[]> drawnGames(int[] strengths, int count, Prng prng) {
        List<int[]> games = new ArrayList<>();
        for (int game = 0; game < count; game++) {
            int first = prng.nextInt(strengths.length);
            int second = prng.nextInt(strengths.length - 1);
            if (second >= first) {
                second++;
            }
            double chance = expectedScore(strengths[first], strengths[second]);
            if (prng.nextDouble() < chance) {
                games.add(new int[] {first, second});
            } else {
                games.add(new int[] {second, first});
            }
        }
        return games;
    }

    /** Update the ratings after each {winner, loser} game in turn and return the final ratings. */
    public static double[] rate(List<String> names, List<int[]> games, double k, TracedGrid table, TracedPlot chart,
            Tracer t) {
        double[] ratings = new double[names.size()];
        Arrays.fill(ratings, START);
        for (int model = 0; model < names.size(); model++) {
            table.setReal(model, RATING, START);
            table.set(model, WINS, 0);
            table.set(model, LOSSES, 0);
            chart.add(names.get(model), 0, START);
        }
        double biggest = 0.0; // the largest single change so far
        for (int game = 0; game < games.size(); game++) {
            int winner = games.get(game)[0];
            int loser = games.get(game)[1];
            t.set("game", (game + 1) + ": " + names.get(winner) + " beats " + names.get(loser));
            double winnerRating = table.getReal(winner, RATING);
            double loserRating = table.getReal(loser, RATING);
            double expected = expectedScore(winnerRating, loserRating);
            double change = k * (1.0 - expected); // the loser's change is k * (0 - (1 - expected)): the same size
            if (expected < 0.4 && change > biggest) {
                biggest = change;
                t.note("Upset: the ratings gave " + names.get(winner) + " a " + (int) (expected * 100.0 + 0.5)
                        + "% chance against " + names.get(loser) + ", so " + (int) (change + 0.5) + " points change hands");
            }
            ratings[winner] = winnerRating + change;
            ratings[loser] = loserRating - change;
            table.setReal(winner, RATING, ratings[winner]);
            table.set(winner, WINS, table.value(winner, WINS) + 1);
            table.setReal(loser, RATING, ratings[loser]);
            table.set(loser, LOSSES, table.value(loser, LOSSES) + 1);
            chart.add(names.get(winner), game + 1, ratings[winner]);
            chart.add(names.get(loser), game + 1, ratings[loser]);
        }
        for (int model = 0; model < names.size(); model++) {
            chart.add(names.get(model), games.size(), ratings[model]); // carry every line to the right edge
        }
        return ratings;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Leader");
        List<String> names = new ArrayList<>();
        for (Json name : input.get("models").asList()) {
            names.add(name.asString());
        }
        List<int[]> games;
        if (input.has("games")) {
            games = new ArrayList<>();
            for (Json game : input.get("games").asList()) {
                games.add(new int[] {game.get(0).asInt(), game.get(1).asInt()});
            }
        } else {
            games = drawnGames(input.get("strengths").asIntArray(), input.get("rounds").asInt(),
                    new Prng(input.get("seed").asLong()));
        }
        TracedGrid table = t.table("ratings", names, List.of("rating", "wins", "losses"));
        TracedPlot chart = t.plot("rating after each game", names, "game", "rating");
        int k = input.get("k").asInt();
        t.set("K", k);
        double[] ratings = rate(names, games, k, table, chart, t);
        int best = 0;
        for (int model = 1; model < names.size(); model++) {
            if (ratings[model] > ratings[best]) {
                best = model;
            }
        }
        table.mark(best, RATING, "done");
        t.note("After " + games.size() + " games " + names.get(best) + " leads with a rating of "
                + (int) (ratings[best] + 0.5));
    }
}
