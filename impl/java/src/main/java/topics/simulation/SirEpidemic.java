// The SIR epidemic model, twice: people on a grid who meet four others a day, and the differential equations.
//
// Everyone is susceptible (S), infected (I) or recovered (R). On the grid, each day every infected person meets four
// people, either the neighbours above, right, below and left or four people picked at random from the whole grid,
// infects each one who is susceptible with probability beta, and then recovers with probability gamma; all changes
// are worked out from the day before. The basic reproduction number R0 is the number of people one case infects in
// a population with no immunity: here R0 = 4 * beta / gamma, so beta = R0 * gamma / 4. The equations describe a
// well-mixed population with the same R0, as fractions of it:
// S' = -b * S * I, I' = b * S * I - gamma * I, R' = gamma * I, with b = R0 * gamma. They are integrated with RK4.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class SirEpidemic {
    private SirEpidemic() {}

    static final int SUSCEPTIBLE = 0;
    static final int INFECTED = 1;
    static final int RECOVERED = 2;
    private static final int[][] STEPS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}}; // above, right, below, left
    private static final int SUBSTEPS = 4; // RK4 steps per day

    /** The people (r, c) meets today: its neighbours on the grid, or four people anywhere. */
    static List<int[]> contacts(int n, int r, int c, String mixing, Prng prng) {
        List<int[]> met = new ArrayList<>();
        if (mixing.equals("neighbours")) {
            for (int[] step : STEPS) {
                int nr = r + step[0];
                int nc = c + step[1];
                if (nr >= 0 && nr < n && nc >= 0 && nc < n) {
                    met.add(new int[] {nr, nc});
                }
            }
            return met;
        }
        for (int k = 0; k < 4; k++) {
            int cell = prng.nextInt(n * n);
            met.add(new int[] {cell / n, cell % n});
        }
        return met;
    }

    /**
     * One day on the grid. {@code people} is the day before and is only read; returns the new day. Infected people
     * act in reading order: each meets its contacts and infects them, then may recover.
     */
    static int[][] spread(TracedGrid grid, int[][] people, String mixing, double beta, double gamma, Prng prng) {
        int n = people.length;
        int[][] after = new int[n][];
        for (int r = 0; r < n; r++) {
            after[r] = people[r].clone();
        }
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                if (people[r][c] != INFECTED) {
                    continue;
                }
                for (int[] met : contacts(n, r, c, mixing, prng)) {
                    if (after[met[0]][met[1]] == SUSCEPTIBLE && prng.nextDouble() < beta) {
                        after[met[0]][met[1]] = INFECTED;
                        grid.mark(met[0], met[1], "path");
                    }
                }
                if (prng.nextDouble() < gamma) {
                    after[r][c] = RECOVERED;
                    grid.mark(r, c, "done");
                }
            }
        }
        return after;
    }

    /** {S', I', R'} for the well-mixed model. */
    static double[] derivative(double s, double i, double b, double gamma) {
        double infections = b * s * i;
        double recoveries = gamma * i;
        return new double[] {-infections, infections - recoveries, recoveries};
    }

    /** One RK4 step of size h from {S, I, R}. */
    static double[] rk4(double[] y, double b, double gamma, double h) {
        double s = y[0];
        double i = y[1];
        double r = y[2];
        double[] k1 = derivative(s, i, b, gamma);
        double[] k2 = derivative(s + h / 2.0 * k1[0], i + h / 2.0 * k1[1], b, gamma);
        double[] k3 = derivative(s + h / 2.0 * k2[0], i + h / 2.0 * k2[1], b, gamma);
        double[] k4 = derivative(s + h * k3[0], i + h * k3[1], b, gamma);
        return new double[] {s + h / 6.0 * (k1[0] + 2.0 * k2[0] + 2.0 * k3[0] + k4[0]),
                             i + h / 6.0 * (k1[1] + 2.0 * k2[1] + 2.0 * k3[1] + k4[1]),
                             r + h / 6.0 * (k1[2] + 2.0 * k2[2] + 2.0 * k3[2] + k4[2])};
    }

    static int count(int[][] people, int state) {
        int total = 0;
        for (int[] row : people) {
            for (int person : row) {
                if (person == state) {
                    total++;
                }
            }
        }
        return total;
    }

    /** Add one day to the chart: the grid's fractions, then the equations'. */
    static void plotDay(TracedPlot chart, int day, int[][] people, double[] y) {
        double total = people.length * people.length;
        chart.add("S grid", day, count(people, SUSCEPTIBLE) / total);
        chart.add("I grid", day, count(people, INFECTED) / total);
        chart.add("R grid", day, count(people, RECOVERED) / total);
        chart.add("S model", day, y[0]);
        chart.add("I model", day, y[1]);
        chart.add("R model", day, y[2]);
    }

    /** Run both models for {@code days} days, from the same starting fractions. The grid stops when nobody is infected. */
    static int[][] epidemic(TracedGrid grid, TracedPlot chart, Tracer t, int[][] people, String mixing, double r0,
                            double gamma, int days, Prng prng) {
        double beta = r0 * gamma / 4.0;
        double b = r0 * gamma;
        int total = people.length * people.length;
        double[] y = {(double) count(people, SUSCEPTIBLE) / total, (double) count(people, INFECTED) / total,
                      (double) count(people, RECOVERED) / total};
        plotDay(chart, 0, people, y);
        for (int day = 1; day <= days; day++) {
            people = spread(grid, people, mixing, beta, gamma, prng);
            for (int k = 0; k < SUBSTEPS; k++) {
                y = rk4(y, b, gamma, 1.0 / SUBSTEPS);
            }
            t.set("day", day);
            plotDay(chart, day, people, y);
            if (count(people, INFECTED) == 0) {
                t.note("Nobody on the grid is infected any more: " + count(people, SUSCEPTIBLE) + " of " + total
                        + " never caught it.");
                break;
            }
        }
        return people;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Infected");
        t.legend("done", "Recovered");
        t.legend("visited", "Vaccinated");
        int n = input.get("size").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        String row = "\"" + ".".repeat(n) + "\"";
        TracedGrid grid = t.grid("people",
                Json.parse("{\"cells\": [" + String.join(", ", Collections.nCopies(n, row)) + "]}"));
        int[][] people = new int[n][n];
        int vaccinated = input.get("vaccinated").asInt();
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                if (prng.nextInt(100) < vaccinated) {
                    people[r][c] = RECOVERED;
                    grid.mark(r, c, "visited");
                }
            }
        }
        for (Json cell : input.get("infected").asList()) {
            int r = cell.get(0).asInt();
            int c = cell.get(1).asInt();
            people[r][c] = INFECTED;
            grid.mark(r, c, "path");
        }
        TracedPlot chart = t.plot("epidemic", List.of("S grid", "I grid", "R grid", "S model", "I model", "R model"),
                "day", "fraction of people");
        double r0 = input.get("r0").asDouble();
        double gamma = input.get("gamma").asDouble();
        t.set("R0", r0);
        t.set("beta", r0 * gamma / 4.0);
        t.set("gamma", gamma);
        epidemic(grid, chart, t, people, input.get("mixing").asString(), r0, gamma, input.get("days").asInt(), prng);
    }
}
