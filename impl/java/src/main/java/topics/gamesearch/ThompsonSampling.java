// Thompson sampling: run an A/B test by keeping a Beta distribution over each variant's unknown success
// rate, drawing one sample from each, showing the next visitor the variant whose draw is highest, and
// updating that variant's distribution with what the visitor did.
package topics.gamesearch;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class ThompsonSampling {
    private ThompsonSampling() {}

    private static final String[] STATES = {"target", "frontier", "path", "visited"}; // variants A, B, C, D
    private static final int SAMPLES = 40; // each curve is drawn through SAMPLES + 1 points

    /**
     * A sample from Beta(wins + 1, losses + 1), the belief about a rate after that many wins and losses.
     *
     * <p>A sum of k exponential waits is a Gamma(k) sample, and X / (X + Y) for X ~ Gamma(a) and Y ~ Gamma(b)
     * is a Beta(a, b) sample. An exponential wait is -log of a uniform number. This works for whole-number
     * parameters, which is all a count of wins and losses can give.
     */
    public static double betaDraw(int wins, int losses, Prng prng) {
        double x = 0.0;
        for (int k = 0; k < wins + 1; k++) {
            x -= Fmath.log(1.0 - prng.nextDouble());
        }
        double y = 0.0;
        for (int k = 0; k < losses + 1; k++) {
            y -= Fmath.log(1.0 - prng.nextDouble());
        }
        return x / (x + y);
    }

    /**
     * The density of Beta(wins + 1, losses + 1) at a rate: proportional to rate^wins * (1 - rate)^losses,
     * scaled by (wins + losses + 1)! / (wins! losses!). Computed through logarithms so nothing overflows.
     */
    public static double betaDensity(int wins, int losses, double rate) {
        if (rate <= 0.0) {
            return wins == 0 ? losses + 1 : 0.0;
        }
        if (rate >= 1.0) {
            return losses == 0 ? wins + 1 : 0.0;
        }
        double logDensity = Fmath.log(wins + losses + 1);
        for (int k = 1; k <= wins; k++) { // the binomial coefficient, one factor at a time
            logDensity += Fmath.log(losses + k) - Fmath.log(k);
        }
        logDensity += wins * Fmath.log(rate) + losses * Fmath.log(1.0 - rate);
        return Fmath.exp(logDensity);
    }

    /** The belief about one variant as a line across the plane, scaled so that its peak is at height 1. */
    public static List<double[]> curve(int wins, int losses) {
        double[] heights = new double[SAMPLES + 1];
        double peak = 0.0;
        for (int k = 0; k <= SAMPLES; k++) {
            heights[k] = betaDensity(wins, losses, (double) k / SAMPLES);
            if (heights[k] > peak) {
                peak = heights[k];
            }
        }
        List<double[]> points = new ArrayList<>();
        for (int k = 0; k <= SAMPLES; k++) {
            points.add(new double[] {(double) k / SAMPLES, heights[k] / peak});
        }
        return points;
    }

    /** A rate as a whole number of percent, rounded to the nearest. */
    private static int percent(double rate) {
        return (int) (rate * 100.0 + 0.5);
    }

    /** A non-negative number to one decimal place. */
    private static String onePlace(double value) {
        int tenths = (int) (value * 10.0 + 0.5);
        return tenths / 10 + "." + tenths % 10;
    }

    private static String letter(int variant) {
        return String.valueOf((char) ('A' + variant));
    }

    /** Variants of a page with unknown success rates, and what has been seen of each so far. */
    private static final class Experiment {
        private final double[] rates;
        private final String strategy;
        private final Prng prng;
        private final TracedPlane plane;
        private final int[] wins;
        private final int[] losses;
        private int shown; // visitors so far
        private final TracedArray traffic;
        private final List<Integer> markers = new ArrayList<>(); // one point per variant, moved to each draw
        private final double[] draws; // the latest draw for each variant
        private int winner; // the variant whose latest draw was highest

        Experiment(double[] rates, String strategy, Prng prng, TracedPlane plane, Tracer t) {
            this.rates = rates;
            this.strategy = strategy;
            this.prng = prng;
            this.plane = plane;
            wins = new int[rates.length];
            losses = new int[rates.length];
            traffic = t.array("traffic", new int[rates.length]);
            draws = new double[rates.length];
            Arrays.fill(draws, 0.5);
            for (int variant = 0; variant < rates.length; variant++) {
                String name = letter(variant);
                t.legend(STATES[variant], "Variant " + name);
                traffic.pointer(name, variant);
                // The true rate, which the algorithm never sees. Each variant's dot sits a little higher.
                int truth = plane.add(rates[variant], 1.1 + 0.1 * variant,
                        name + " is really " + percent(rates[variant]) + "%", "dot");
                plane.mark(truth, STATES[variant]);
                plane.path(name, curve(0, 0), false, STATES[variant]);
                if (strategy.equals("thompson")) {
                    int marker = plane.add(0.5, 0.0, name, "diamond");
                    plane.mark(marker, STATES[variant]);
                    markers.add(marker);
                }
            }
        }

        int visitorsOf(int variant) {
            return wins[variant] + losses[variant];
        }

        /**
         * Thompson sampling draws a rate for every variant from its belief and takes the highest draw.
         * The even split takes the variants in turn.
         */
        private int choose() {
            if (strategy.equals("split")) {
                return shown % rates.length;
            }
            winner = 0;
            for (int variant = 0; variant < rates.length; variant++) {
                draws[variant] = betaDraw(wins[variant], losses[variant], prng);
                plane.move(markers.get(variant), draws[variant], 0.0);
                if (draws[variant] > draws[winner]) {
                    winner = variant;
                }
            }
            plane.probe(markers.get(winner));
            return winner;
        }

        /** Choose a variant, show it to one visitor and update the belief about it. Returns the variant. */
        int showVisitor() {
            int variant = choose();
            boolean converted = prng.nextDouble() < rates[variant];
            shown++;
            if (converted) {
                wins[variant]++;
            } else {
                losses[variant]++;
            }
            traffic.set(variant, wins[variant] + losses[variant]);
            plane.path(letter(variant), curve(wins[variant], losses[variant]), false, STATES[variant]);
            return variant;
        }

        /** Bring the latest draws, the bars and the curves up to date, given the traffic the bars showed last. */
        void redraw(int[] drawn) {
            if (strategy.equals("thompson")) {
                for (int variant = 0; variant < rates.length; variant++) {
                    plane.move(markers.get(variant), draws[variant], 0.0);
                }
                plane.probe(markers.get(winner));
            }
            for (int variant = 0; variant < rates.length; variant++) {
                int visitors = wins[variant] + losses[variant];
                if (visitors != drawn[variant]) {
                    drawn[variant] = visitors;
                    traffic.set(variant, visitors);
                    plane.path(letter(variant), curve(wins[variant], losses[variant]), false, STATES[variant]);
                }
            }
        }
    }

    /**
     * Show the page to `visitors` people. The first few are traced one by one; after that the picture is
     * brought up to date every `reportEvery` visitors. Regret is the conversions lost, in expectation,
     * against showing everyone the best variant. Returns how many visitors each variant got.
     */
    public static int[] runTest(double[] rates, String strategy, int visitors, int shownOneByOne, int reportEvery,
            long seed, TracedPlane plane, Tracer t) {
        Experiment experiment = new Experiment(rates, strategy, new Prng(seed), plane, t);
        boolean split = strategy.equals("split");
        String name = split ? "even split" : "Thompson sampling";
        TracedPlot chart = t.plot("regret", split ? List.of("even split") : List.of(name, "even split"), "visitors",
                "conversions lost");
        int best = 0;
        for (int variant = 1; variant < rates.length; variant++) {
            if (rates[variant] > rates[best]) {
                best = variant;
            }
        }
        double regret = 0.0;
        double splitRegret = 0.0; // what taking the variants in turn would have lost by now
        int[] drawn = new int[rates.length];
        if (shownOneByOne == 0) {
            t.pause();
        }
        for (int visitor = 1; visitor <= visitors; visitor++) {
            if (visitor <= shownOneByOne) {
                t.set("visitor", visitor);
            }
            int variant = experiment.showVisitor();
            regret += rates[best] - rates[variant];
            splitRegret += rates[best] - rates[(visitor - 1) % rates.length];
            t.resume(); // if it was paused: what follows is recorded
            if (visitor == shownOneByOne && visitor < visitors) {
                t.note("Later visitors are handled the same way. From here on the picture is brought up to date "
                        + "every " + reportEvery + " visitors");
                for (int other = 0; other < rates.length; other++) {
                    drawn[other] = experiment.visitorsOf(other);
                }
            }
            if (visitor % reportEvery == 0 || visitor == visitors) {
                if (visitor > shownOneByOne) {
                    t.set("visitor", visitor);
                    experiment.redraw(drawn);
                }
                chart.add(name, visitor, regret);
                if (!split) {
                    chart.add("even split", visitor, splitRegret);
                }
            }
            if (visitor >= shownOneByOne && visitor < visitors) {
                t.pause(); // the next visitor is handled, but not recorded step by step
            }
        }
        int share = percent((double) experiment.visitorsOf(best) / visitors);
        t.note(name + ": the best variant, " + letter(best) + ", was shown to " + share + "% of the " + visitors
                + " visitors. Conversions lost to the other variants, in expectation: " + onePlace(regret));
        int[] traffic = new int[rates.length];
        for (int variant = 0; variant < rates.length; variant++) {
            traffic[variant] = experiment.visitorsOf(variant);
        }
        return traffic;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("beliefs", input.get("plane"));
        List<Json> given = input.get("rates").asList();
        double[] rates = new double[given.size()];
        for (int variant = 0; variant < rates.length; variant++) {
            rates[variant] = given.get(variant).asDouble();
        }
        runTest(rates, input.get("strategy").asString(), input.get("visitors").asInt(), input.get("shown").asInt(),
                input.get("report_every").asInt(), input.get("seed").asLong(), plane, t);
    }
}
