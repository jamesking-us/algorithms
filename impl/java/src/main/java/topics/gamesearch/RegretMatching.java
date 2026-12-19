// Regret matching: two players learn a zero-sum game by playing it repeatedly against each other.
//
// After each round a player asks, for every action: how much better would I have done had I played that instead?
// These regrets are added up. The next strategy plays each action in proportion to its positive total regret (and
// uniformly when no regret is positive). The strategy of the moment keeps chasing the other player and cycles, but the
// average of the strategies played converges to a Nash equilibrium. Against a fixed opponent it finds the best reply.
package topics.gamesearch;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class RegretMatching {
    private RegretMatching() {}

    /** A player's cumulative regrets and the sum of the strategies it has played. */
    static final class Learner {
        final int[] regrets;
        final double[] strategySum;

        Learner(int actions) {
            regrets = new int[actions];
            strategySum = new double[actions];
        }

        private int positive() {
            int total = 0;
            for (int r : regrets) {
                if (r > 0) {
                    total += r;
                }
            }
            return total;
        }

        /** Each action in proportion to its positive regret; uniform when no regret is positive. */
        double[] strategy() {
            int total = positive();
            double[] mix = new double[regrets.length];
            for (int a = 0; a < regrets.length; a++) {
                mix[a] = total == 0 ? 1.0 / regrets.length : (double) (regrets[a] > 0 ? regrets[a] : 0) / total;
            }
            return mix;
        }

        /** Draw an action from the current strategy, in whole numbers: a ticket for each unit of positive regret. */
        int choose(Prng prng) {
            int total = positive();
            if (total == 0) {
                return prng.nextInt(regrets.length);
            }
            int ticket = prng.nextInt(total);
            for (int a = 0; a < regrets.length; a++) {
                if (regrets[a] > 0) {
                    if (ticket < regrets[a]) {
                        return a;
                    }
                    ticket -= regrets[a];
                }
            }
            return regrets.length - 1;
        }

        double[] average(int rounds) {
            double[] mix = new double[strategySum.length];
            for (int a = 0; a < mix.length; a++) {
                mix[a] = strategySum[a] / rounds;
            }
            return mix;
        }
    }

    /** An action drawn with probability proportional to its weight. */
    static int fixedChoice(Prng prng, int[] weights) {
        int total = 0;
        for (int w : weights) {
            total += w;
        }
        int ticket = prng.nextInt(total);
        for (int a = 0; a < weights.length; a++) {
            if (ticket < weights[a]) {
                return a;
            }
            ticket -= weights[a];
        }
        return weights.length - 1;
    }

    /**
     * The first player's fully mixed equilibrium strategy, if there is one: the x with x·A equal in every column (the
     * second player is then indifferent) and summing to 1. Solved by Gaussian elimination; an empty list if the system
     * is singular or the answer has a negative entry.
     */
    static double[] equilibrium(int[][] payoff) {
        int n = payoff.length;
        int size = n + 1;
        double[][] rows = new double[size][size + 1];
        for (int j = 0; j < n; j++) {
            for (int i = 0; i < n; i++) {
                rows[j][i] = payoff[i][j];
            }
            rows[j][n] = -1.0;
            rows[j][n + 1] = 0.0;
        }
        for (int i = 0; i < n; i++) {
            rows[n][i] = 1.0;
        }
        rows[n][n] = 0.0;
        rows[n][n + 1] = 1.0;
        for (int col = 0; col < size; col++) {
            int pivot = col;
            for (int r = col + 1; r < size; r++) {
                if (Math.abs(rows[r][col]) > Math.abs(rows[pivot][col])) {
                    pivot = r;
                }
            }
            if (Math.abs(rows[pivot][col]) < 1e-12) {
                return new double[0];
            }
            double[] swap = rows[col];
            rows[col] = rows[pivot];
            rows[pivot] = swap;
            for (int r = 0; r < size; r++) {
                if (r == col) {
                    continue;
                }
                double factor = rows[r][col] / rows[col][col];
                for (int c = col; c <= size; c++) {
                    rows[r][c] -= factor * rows[col][c];
                }
            }
        }
        double[] x = new double[n];
        for (int i = 0; i < n; i++) {
            x[i] = rows[i][size] / rows[i][i];
        }
        for (double p : x) {
            if (p < -1e-9) {
                return new double[0];
            }
        }
        return x;
    }

    static int percent(double p) {
        return (int) (p * 100.0 + 0.5);
    }

    private static String mixText(List<String> names, double[] mix) {
        StringBuilder text = new StringBuilder();
        for (int a = 0; a < names.size(); a++) {
            if (a > 0) {
                text.append(", ");
            }
            text.append(names.get(a)).append(' ').append(percent(mix[a])).append('%');
        }
        return text.toString();
    }

    /** What is on screen: each learner's regrets, the strategies table and the first player's average strategy. */
    private static final class Board {
        private final Tracer t;
        private final List<String> names;
        private final List<TracedArray> bars = new ArrayList<>();
        final TracedGrid table;
        final TracedPlot chart;

        Board(Tracer t, List<String> names, int learners) {
            this.t = t;
            this.names = names;
            for (int p = 0; p < learners; p++) {
                bars.add(t.labelledArray("player " + (p + 1) + " regrets", new int[names.size()], names));
            }
            table = t.table("strategies", List.of("P1 now", "P1 average", "P2 now", "P2 average"), names);
            List<String> series = new ArrayList<>();
            for (String name : names) {
                series.add(name + " average");
            }
            series.add(names.get(0) + " now");
            chart = t.plot("player 1 strategy", series, "round", "probability", new PlotOptions().yRange(0, 1));
        }

        void show(List<Learner> players, double[] fixed, int rounds) {
            t.set("round", rounds);
            for (int p = 0; p < bars.size(); p++) {
                for (int a = 0; a < names.size(); a++) {
                    bars.get(p).set(a, players.get(p).regrets[a]);
                }
            }
            for (int p = 0; p < 2; p++) {
                double[] now = p < players.size() ? players.get(p).strategy() : fixed;
                double[] average = p < players.size() ? players.get(p).average(rounds) : fixed;
                for (int a = 0; a < names.size(); a++) {
                    table.set(2 * p, a, percent(now[a]));
                    table.set(2 * p + 1, a, percent(average[a]));
                }
            }
            plot(players, rounds);
        }

        /** Add player 1's average strategy and its current chance of rock to the chart. */
        void plot(List<Learner> players, int rounds) {
            double[] average = players.get(0).average(rounds);
            for (int a = 0; a < names.size(); a++) {
                chart.add(names.get(a) + " average", rounds, average[a]);
            }
            chart.add(names.get(0) + " now", rounds, players.get(0).strategy()[0]);
        }
    }

    public static void run(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        List<String> names = new ArrayList<>();
        for (Json name : input.get("actions").asList()) {
            names.add(name.asString());
        }
        // payoff[a][b]: what player 1 wins when it plays a and player 2 plays b
        List<Json> payoffRows = input.get("payoff").asList();
        int[][] payoff = new int[payoffRows.size()][];
        for (int a = 0; a < payoff.length; a++) {
            payoff[a] = payoffRows.get(a).asIntArray();
        }
        int n = names.size();
        Json opponent = input.get("opponent");
        boolean learns = opponent.isNull(); // otherwise player 2 plays a fixed mix
        int learners = learns ? 2 : 1;
        int[] weights = new int[0];
        double[] fixed = new double[0];
        if (!learns) {
            weights = opponent.asIntArray();
            int total = 0;
            for (int w : weights) {
                total += w;
            }
            fixed = new double[weights.length];
            for (int a = 0; a < weights.length; a++) {
                fixed[a] = (double) weights[a] / total;
            }
        }
        List<Learner> players = new ArrayList<>();
        for (int p = 0; p < learners; p++) {
            players.add(new Learner(n));
        }
        Board board = new Board(t, names, learners);
        t.legend("done", "Best reply");
        t.legend("target", "Played this round");

        if (learns) {
            double[] target = equilibrium(payoff);
            boolean same = true;
            for (int a = 1; a < target.length; a++) {
                if (Math.abs(target[a] - target[0]) > 1e-9) {
                    same = false;
                }
            }
            if (target.length > 0 && same) {
                board.chart.reference("equilibrium, every action", target[0]);
            } else {
                for (int a = 0; a < target.length; a++) {
                    board.chart.reference(names.get(a) + " at equilibrium", target[a]);
                }
            }
            t.note("Both players start with no regrets and play uniformly at random");
        } else {
            t.note("Player 2 does not learn: it always plays " + mixText(names, fixed));
        }

        int rounds = input.get("rounds").asInt();
        int detail = input.get("detail").asInt();
        int every = input.get("every").asInt();
        int boardEvery = input.get("board_every").asInt();
        for (int r = 1; r <= rounds; r++) {
            List<double[]> strategies = new ArrayList<>();
            for (Learner player : players) {
                strategies.add(player.strategy());
            }
            int first = players.get(0).choose(prng);
            int second = learns ? players.get(1).choose(prng) : fixedChoice(prng, weights);
            // Regret of each action: what it would have won against what the other player did, minus what was won.
            for (int a = 0; a < n; a++) {
                players.get(0).regrets[a] += payoff[a][second] - payoff[first][second];
            }
            if (learns) {
                for (int b = 0; b < n; b++) {
                    players.get(1).regrets[b] += payoff[first][second] - payoff[first][b];
                }
            }
            for (int p = 0; p < learners; p++) {
                for (int a = 0; a < n; a++) {
                    players.get(p).strategySum[a] += strategies.get(p)[a];
                }
            }
            if (r <= detail) {
                t.note("Round " + r + ": player 1 plays " + names.get(first) + ", player 2 plays " + names.get(second)
                        + "; player 1 wins " + payoff[first][second]);
                board.table.mark(0, first, "target");
                board.table.mark(2, second, "target");
                board.show(players, fixed, r);
                board.table.mark(0, first, "idle");
                board.table.mark(2, second, "idle");
            } else if (r % boardEvery == 0 || r == rounds) {
                board.show(players, fixed, r);
            } else if (r % every == 0) {
                board.plot(players, r);
            }
            if (r == detail) {
                t.note("From here on the chart gets a point every " + every
                        + " rounds, and the regrets and table are shown every " + boardEvery);
            }
        }

        double[] average = players.get(0).average(rounds);
        if (!learns) {
            int best = 0;
            double bestValue = 0.0;
            for (int a = 0; a < n; a++) {
                double value = 0.0;
                for (int b = 0; b < n; b++) {
                    value += fixed[b] * payoff[a][b];
                }
                if (a == 0 || value > bestValue) {
                    best = a;
                    bestValue = value;
                }
            }
            board.table.mark(1, best, "done");
            t.note("Against this fixed mix the best reply is " + names.get(best) + "; regret matching plays it "
                    + percent(average[best]) + "% of the time on average, and the regrets of the other actions keep falling");
        } else {
            String shares = mixText(names, average);
            double[] balance = equilibrium(payoff);
            int gap = 0;
            for (int a = 0; a < balance.length; a++) {
                int off = percent(average[a]) - percent(balance[a]);
                gap = Math.max(gap, off >= 0 ? off : -off);
            }
            if (balance.length > 0 && gap <= 5) {
                t.note("After " + rounds + " rounds player 1's average strategy is " + shares + "; the equilibrium is "
                        + mixText(names, balance) + ". The strategy of the moment still swings from one action to another");
            } else {
                t.note("After " + rounds + " rounds player 1's average strategy is " + shares
                        + "; the strategy of the moment still swings from one action to another");
            }
        }
    }
}
