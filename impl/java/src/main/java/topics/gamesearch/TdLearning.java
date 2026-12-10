// TD(0) prediction on a random walk: a walker starts in the middle of a chain and steps left or
// right at random until it falls off an end, earning 1 at the right end and 0 at the left. After
// every step the estimate of the state it left moves towards the reward plus the estimate of the
// state it reached: the target is bootstrapped from the estimates themselves.
package topics.gamesearch;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Estimates of every state's value, one set per learning rate, all learning from the same walks.
 * Node 0 of the chain is the left end, nodes 1 to n the states, node n + 1 the right end.
 */
public final class TdLearning {
    private final TracedGraph chain;
    private final double[] rates;
    private final Prng prng;
    private final Tracer t;
    private final int n;
    private final List<String> columns = new ArrayList<>();
    private final TracedGrid table;
    private final TracedPlot chart;
    private final double[][] value;

    /** A learning rate as at most two decimals, e.g. 0.1 or 0.05. */
    static String rateLabel(double rate) {
        int hundredths = (int) (rate * 100.0 + 0.5);
        int whole = hundredths / 100;
        int fraction = hundredths % 100;
        return fraction % 10 == 0 ? whole + "." + fraction / 10 : whole + "." + String.format("%02d", fraction);
    }

    public TdLearning(TracedGraph chain, double[] rates, Prng prng, Tracer t) {
        this.chain = chain;
        this.rates = rates;
        this.prng = prng;
        this.t = t;
        this.n = chain.size() - 2;
        List<String> labels = new ArrayList<>();
        for (int s = 1; s <= n; s++) {
            labels.add(chain.label(s));
        }
        for (double rate : rates) {
            columns.add("α = " + rateLabel(rate));
        }
        List<String> header = new ArrayList<>();
        header.add("true");
        header.addAll(columns);
        table = t.table("values", labels, header);
        chart = t.plot("error", columns, "episode", "mean error");
        // Every estimate starts at 0.5; the ends are worth nothing once reached.
        value = new double[rates.length][n + 2];
        for (int k = 0; k < rates.length; k++) {
            for (int s = 1; s <= n; s++) {
                value[k][s] = 0.5;
            }
        }
        for (int s = 1; s <= n; s++) {
            table.setReal(s - 1, 0, trueValue(s));
            for (int k = 0; k < rates.length; k++) {
                table.setReal(s - 1, k + 1, value[k][s]);
            }
            chain.setValue(s, value[0][s]);
        }
        chain.labelEdge(n, n + 1, "+1");
    }

    /** The chance of leaving by the right end from state s: s / (n + 1). */
    private double trueValue(int s) {
        return (double) s / (n + 1);
    }

    /** The mean distance of the estimates for rate k from the true values. */
    private double error(int k) {
        double total = 0.0;
        for (int s = 1; s <= n; s++) {
            total += Math.abs(value[k][s] - trueValue(s));
        }
        return total / n;
    }

    /** Walk from the middle to an end, updating after every step. Returns the steps taken. */
    public int episode() {
        int s = (n + 1) / 2;
        chain.markNode(s, "active");
        int steps = 0;
        while (0 < s && s <= n) {
            int step = prng.nextInt(2);
            int after = step == 0 ? s - 1 : s + 1;
            chain.markNode(s, "idle");
            chain.markNode(after, "active");
            double reward = after == n + 1 ? 1.0 : 0.0;
            for (int k = 0; k < rates.length; k++) {
                double[] v = value[k];
                double target = reward + v[after]; // bootstrapped: the reward plus the estimate of where the walk went
                double delta = target - v[s];
                t.set("TD error, " + columns.get(k), delta);
                v[s] += rates[k] * delta;
                table.setReal(s - 1, k + 1, v[s]);
            }
            chain.setValue(s, value[0][s]);
            s = after;
            steps++;
        }
        chain.markNode(s, "idle");
        for (int k = 0; k < rates.length; k++) {
            t.set("TD error, " + columns.get(k), null);
        }
        return steps;
    }

    /**
     * Run the episodes. The first {@code shown} are recorded step by step, the rest only every
     * {@code every} episodes, by what they changed.
     */
    public void learn(int episodes, int shown, int every) {
        double[][] onScreen = copy();
        for (int episode = 1; episode <= episodes; episode++) {
            if (episode <= shown) {
                t.set("episode", episode);
                episode();
                plotErrors(episode);
                if (episode == 1) {
                    firstLesson();
                }
                if (episode == shown && shown < episodes) {
                    t.note("From here on the trace skips ahead, showing the estimates every " + every + " episodes");
                    onScreen = copy();
                    t.pause(); // the episodes run on, but their steps are not recorded
                }
            } else {
                episode();
                if (episode % every == 0 || episode == episodes) {
                    t.resume();
                    t.set("episode", episode);
                    showChanges(onScreen);
                    plotErrors(episode);
                    onScreen = copy();
                    t.pause();
                }
            }
        }
        t.resume();
    }

    private double[][] copy() {
        double[][] result = new double[value.length][];
        for (int k = 0; k < value.length; k++) {
            result[k] = value[k].clone();
        }
        return result;
    }

    /** After the first episode, say which estimates moved, if only one did. */
    private void firstLesson() {
        List<Integer> changed = new ArrayList<>();
        for (int s = 1; s <= n; s++) {
            if (value[0][s] != 0.5) {
                changed.add(s);
            }
        }
        if (changed.size() == 1) {
            t.note("Only " + chain.label(changed.get(0)) + " changed: with every estimate at 0.5 and no reward on the way, "
                    + "the TD error is 0 until the walk reaches an end");
        }
    }

    private void plotErrors(int episode) {
        for (int k = 0; k < rates.length; k++) {
            chart.add(columns.get(k), episode, error(k));
        }
    }

    /** Bring the table and the chain up to date, given the estimates they showed last. */
    private void showChanges(double[][] onScreen) {
        for (int s = 1; s <= n; s++) {
            for (int k = 0; k < rates.length; k++) {
                if (value[k][s] != onScreen[k][s]) {
                    table.setReal(s - 1, k + 1, value[k][s]);
                }
            }
            if (value[0][s] != onScreen[0][s]) {
                chain.setValue(s, value[0][s]);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Walker");
        TracedGraph chain = t.graph("chain", input.get("chain"));
        List<Json> list = input.get("rates").asList();
        double[] rates = new double[list.size()];
        for (int k = 0; k < rates.length; k++) {
            rates[k] = list.get(k).asDouble();
        }
        TdLearning walk = new TdLearning(chain, rates, new Prng(input.get("seed").asLong()), t);
        walk.learn(input.get("episodes").asInt(), input.get("shown").asInt(), input.get("every").asInt());
    }
}
