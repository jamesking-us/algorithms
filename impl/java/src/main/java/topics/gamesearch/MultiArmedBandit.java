// Multi-armed bandits: share pulls between slot machines so as to win often while still finding the best one.
package topics.gamesearch;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Arms that pay 1 with a fixed chance each, unknown to the player, and 0 otherwise. */
public final class MultiArmedBandit {
    // The columns of the table.
    private static final int RATE = 0;
    private static final int PULLS = 1;
    private static final int WINS = 2;
    private static final int ESTIMATE = 3;
    private static final int BOUND = 4;

    private final double[] rates;
    private final String strategy;
    private final double epsilon;
    private final Prng prng;
    private final Tracer t;
    private final TracedGrid table;
    private int total; // pulls so far, over all arms
    final int[] pulls;
    final int[] wins;
    final double[] estimate;
    final double[] bound;

    MultiArmedBandit(double[] rates, String strategy, double epsilon, Prng prng, Tracer t) {
        this.rates = rates;
        this.strategy = strategy;
        this.epsilon = epsilon;
        this.prng = prng;
        this.t = t;
        pulls = new int[rates.length];
        wins = new int[rates.length];
        estimate = new double[rates.length];
        bound = new double[rates.length];
        List<String> columns = new ArrayList<>(List.of("true rate", "pulls", "wins", "estimate"));
        if (strategy.equals("ucb1")) {
            columns.add("bound");
        }
        List<String> names = new ArrayList<>();
        for (int arm = 0; arm < rates.length; arm++) {
            names.add(armName(arm));
        }
        table = t.table("arms", names, columns);
        for (int arm = 0; arm < rates.length; arm++) {
            table.setReal(arm, RATE, rates[arm]);
        }
    }

    private static String armName(int arm) {
        return String.valueOf((char) ('A' + arm));
    }

    /**
     * The square root by Newton's iteration, written out so that every language computes the same digits.
     * In your own code, call the library's sqrt.
     */
    static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int i = 0; i < 40; i++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /** The arm with the highest estimate, the first of them if several are equal. */
    private int bestEstimate() {
        int best = 0;
        for (int arm = 1; arm < rates.length; arm++) {
            if (estimate[arm] > estimate[best]) {
                best = arm;
            }
        }
        return best;
    }

    /** Usually the arm that has paid best so far; with chance epsilon, any arm at random. */
    private int chooseEpsilonGreedy() {
        if (prng.nextDouble() < epsilon) {
            t.note("A random arm this time, to explore");
            return prng.nextInt(rates.length);
        }
        return bestEstimate();
    }

    /**
     * Every arm once; then the arm whose estimate plus uncertainty bonus is highest.
     *
     * <p>The bonus sqrt(2 ln n / pulls) is large for an arm that has been tried rarely, and it
     * shrinks as the arm is tried, so no arm is given up on for good.
     */
    private int chooseUcb1() {
        for (int arm = 0; arm < rates.length; arm++) {
            if (pulls[arm] == 0) {
                return arm;
            }
        }
        int best = 0;
        for (int arm = 0; arm < rates.length; arm++) {
            double bonus = squareRoot(2.0 * Fmath.log((double) total) / pulls[arm]);
            bound[arm] = estimate[arm] + bonus;
            table.setReal(arm, BOUND, bound[arm]);
            if (bound[arm] > bound[best]) {
                best = arm;
            }
        }
        return best;
    }

    /** Choose an arm, pull it and learn from what it paid. Returns the arm. */
    int pull() {
        int arm = strategy.equals("ucb1") ? chooseUcb1() : chooseEpsilonGreedy();
        table.mark(arm, ESTIMATE, "active");
        boolean won = prng.nextDouble() < rates[arm];
        total++;
        pulls[arm]++;
        table.set(arm, PULLS, pulls[arm]);
        if (won) {
            wins[arm]++;
            table.set(arm, WINS, wins[arm]);
        }
        estimate[arm] = (double) wins[arm] / pulls[arm];
        table.setReal(arm, ESTIMATE, estimate[arm]);
        table.mark(arm, ESTIMATE, "idle");
        return arm;
    }

    /** Bring the table up to date, given what it showed last. */
    void show(int[] shownPulls, int[] shownWins, double[] shownBound) {
        for (int arm = 0; arm < rates.length; arm++) {
            if (pulls[arm] != shownPulls[arm]) {
                table.set(arm, PULLS, pulls[arm]);
                table.setReal(arm, ESTIMATE, estimate[arm]);
            }
            if (wins[arm] != shownWins[arm]) {
                table.set(arm, WINS, wins[arm]);
            }
            if (strategy.equals("ucb1") && bound[arm] != shownBound[arm]) {
                table.setReal(arm, BOUND, bound[arm]);
            }
        }
    }

    /** The regret to one decimal place. */
    private static String regretText(double regret) {
        int tenths = (int) (regret * 10.0 + 0.5);
        return tenths / 10 + "." + tenths % 10;
    }

    /**
     * Pull `pulls` times. The first `shown` pulls are shown one by one, then the table is brought up to
     * date after 25, 50, 100 pulls and so on, and the regret is plotted every ten pulls.
     *
     * <p>Regret is what was lost against always pulling the best arm: the best rate minus the rate of
     * the arm pulled, added up. Returns how often each arm was pulled.
     */
    public static int[] play(double[] rates, String strategy, double epsilon, int pulls, int shown, long seed, Tracer t) {
        MultiArmedBandit bandit = new MultiArmedBandit(rates, strategy, epsilon, new Prng(seed), t);
        TracedPlot chart = t.plot("regret", List.of("regret"), "pulls", "regret");
        int best = 0;
        for (int arm = 1; arm < rates.length; arm++) {
            if (rates[arm] > rates[best]) {
                best = arm;
            }
        }
        double regret = 0.0;
        int nextReport = 25;
        int[] shownPulls = bandit.pulls.clone();
        int[] shownWins = bandit.wins.clone();
        double[] shownBound = bandit.bound.clone();
        if (shown == 0) {
            t.pause();
        }
        for (int n = 1; n <= pulls; n++) {
            int arm = bandit.pull();
            regret += rates[best] - rates[arm];
            if (n <= shown) {
                t.set("pulls", n);
            }
            t.resume(); // if it was paused: what follows is recorded
            if (n % 10 == 0) {
                chart.add("regret", n, regret);
            }
            if (n > shown && (n >= nextReport || n == pulls)) {
                t.set("pulls", n);
                bandit.show(shownPulls, shownWins, shownBound);
                shownPulls = bandit.pulls.clone();
                shownWins = bandit.wins.clone();
                shownBound = bandit.bound.clone();
                while (nextReport <= n) {
                    nextReport = 2 * nextReport;
                }
            }
            if (n == shown) {
                t.note("From here on the table is brought up to date after 25, 50, 100 pulls and so on");
                shownPulls = bandit.pulls.clone();
                shownWins = bandit.wins.clone();
                shownBound = bandit.bound.clone();
            }
            if (n >= shown) {
                t.pause(); // the next pull runs, but is not recorded step by step
            }
        }
        t.resume();
        t.note("After " + pulls + " pulls the best arm, " + armName(best) + ", had " + bandit.pulls[best]
                + " of them. Expected winnings lost to the other arms: " + regretText(regret));
        return bandit.pulls;
    }

    public static void run(Json input, Tracer t) {
        List<Json> arms = input.get("arms").asList();
        double[] rates = new double[arms.size()];
        for (int arm = 0; arm < rates.length; arm++) {
            rates[arm] = arms.get(arm).asDouble();
        }
        play(rates, input.get("strategy").asString(), input.get("epsilon").asDouble(), input.get("pulls").asInt(),
                input.get("shown_pulls").asInt(), input.get("seed").asLong(), t);
    }
}
