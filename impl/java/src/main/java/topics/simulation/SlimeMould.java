// Slime mould simulation: many simple agents that follow and lay a chemical trail, after Jeff Jones's
// model of Physarum polycephalum.
//
// Each agent has a position and a heading. Every step it reads the trail at three sensors, ahead and to
// either side, turns towards the strongest, moves one cell forward and deposits trail where it lands.
// Then the trail spreads to neighbouring cells and fades. Agents reinforce the paths other agents made,
// and unused paths evaporate: a network of trails appears and then prunes itself. Food cells give off
// trail of their own, which pulls the network towards them.
package topics.simulation;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** The agents and the trail they share, in a square dish of {@code size} by {@code size} cells. */
public final class SlimeMould {
    private static final double TAU = 6.283185307179586;
    private static final int HEADINGS = 16; // an agent faces one of sixteen directions, 22.5 degrees apart
    private static final int TRACKED = 8; // how many of the agents are drawn as points
    private static final double NEAR = 4.0; // an agent this many cells from a food cell, or closer, counts as near it
    private static final String TOP_TENTH = "trail in the strongest tenth of cells"; // the chart's series
    private static final String NEAR_FOOD = "agents near food";

    private final int size;
    private final double reach; // how far ahead the sensors are, in cells
    private final int spread; // how many headings the side sensors are from straight ahead
    private final int turn; // how many headings an agent turns at a time
    private final double deposit;
    private final double decay;
    private final boolean sensing;
    private final Prng prng;
    private final double[] dx = new double[HEADINGS];
    private final double[] dy = new double[HEADINGS];
    private final double[] x;
    private final double[] y;
    private final int[] heading;
    private double[][] trail; // trail[row][column]; row 0 is the bottom of the dish

    public SlimeMould(int size, int agents, double reach, int spread, int turn, double deposit, double decay,
            boolean sensing, Prng prng) {
        this.size = size;
        this.reach = reach;
        this.spread = spread;
        this.turn = turn;
        this.deposit = deposit;
        this.decay = decay;
        this.sensing = sensing;
        this.prng = prng;
        for (int h = 0; h < HEADINGS; h++) {
            dx[h] = Fmath.cos(TAU * h / HEADINGS);
            dy[h] = Fmath.sin(TAU * h / HEADINGS);
        }
        this.x = new double[agents];
        this.y = new double[agents];
        this.heading = new int[agents];
        for (int i = 0; i < agents; i++) {
            x[i] = prng.nextDouble() * size;
            y[i] = prng.nextDouble() * size;
            heading[i] = prng.nextInt(HEADINGS);
        }
        this.trail = new double[size][size];
    }

    private boolean inside(double px, double py) {
        return 0.0 <= px && px < size && 0.0 <= py && py < size;
    }

    /** The trail under agent i's sensor in the given direction; -1 where the sensor is over the edge. */
    private double sensed(int i, int towards) {
        double px = x[i] + reach * dx[towards];
        double py = y[i] + reach * dy[towards];
        if (!inside(px, py)) {
            return -1.0;
        }
        return trail[(int) py][(int) px];
    }

    /** The heading agent i takes this step. */
    private int steer(int i) {
        int now = heading[i];
        int left = (now + turn) % HEADINGS;
        int right = (now + HEADINGS - turn) % HEADINGS;
        if (!sensing) { // a blind agent wanders: straight on, left or right at random
            int choice = prng.nextInt(3);
            return choice == 0 ? now : choice == 1 ? left : right;
        }
        double ahead = sensed(i, now);
        double toLeft = sensed(i, (now + spread) % HEADINGS);
        double toRight = sensed(i, (now + HEADINGS - spread) % HEADINGS);
        if (ahead > toLeft && ahead > toRight) {
            return now;
        }
        if (ahead < toLeft && ahead < toRight) { // stronger on both sides: pick one at random
            return prng.nextInt(2) == 0 ? left : right;
        }
        if (toLeft > toRight) {
            return left;
        }
        if (toRight > toLeft) {
            return right;
        }
        return now;
    }

    /** Every agent senses, turns, moves and deposits, in order; then food adds trail, and the trail spreads and fades. */
    public void step(List<int[]> food, double foodAmount) {
        for (int i = 0; i < x.length; i++) {
            int towards = steer(i);
            double px = x[i] + dx[towards];
            double py = y[i] + dy[towards];
            if (!inside(px, py)) { // at the wall: stay put and face a random way
                heading[i] = prng.nextInt(HEADINGS);
                continue;
            }
            heading[i] = towards;
            x[i] = px;
            y[i] = py;
            trail[(int) py][(int) px] += deposit;
        }
        for (int[] cell : food) {
            trail[cell[1]][cell[0]] += foodAmount;
        }
        trail = blurred();
    }

    /**
     * Each cell becomes the average of the nine cells around it (cells beyond the edge count as empty), times the
     * decay factor.
     */
    private double[][] blurred() {
        int n = size;
        double[][] fresh = new double[n][n];
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                double total = 0.0;
                for (int rr = r - 1; rr < r + 2; rr++) {
                    for (int cc = c - 1; cc < c + 2; cc++) {
                        if (0 <= rr && rr < n && 0 <= cc && cc < n) {
                            total += trail[rr][cc];
                        }
                    }
                }
                fresh[r][c] = decay * total / 9.0;
            }
        }
        return fresh;
    }

    /** The percentage of all the trail that lies in the strongest tenth of the cells. */
    public double concentration() {
        double[] values = new double[size * size];
        for (int r = 0; r < size; r++) {
            for (int c = 0; c < size; c++) {
                values[r * size + c] = trail[r][c];
            }
        }
        Arrays.sort(values);
        double total = 0.0;
        for (double value : values) {
            total += value;
        }
        if (total <= 0.0) {
            return 0.0;
        }
        double top = 0.0;
        for (int k = 0; k < values.length / 10; k++) {
            top += values[values.length - 1 - k];
        }
        return 100.0 * top / total;
    }

    /** The percentage of the agents that are within {@code NEAR} cells of the centre of a food cell. */
    private double nearFood(List<int[]> food) {
        int count = 0;
        for (int i = 0; i < x.length; i++) {
            boolean close = false;
            for (int[] cell : food) {
                double gapX = x[i] - (cell[0] + 0.5);
                double gapY = y[i] - (cell[1] + 0.5);
                if (gapX * gapX + gapY * gapY <= NEAR * NEAR) {
                    close = true;
                }
            }
            if (close) {
                count++;
            }
        }
        return 100.0 * count / x.length;
    }

    /** Colour the plane by the trail, clipped at {@code bright} so that food does not outshine the paths. */
    private void show(TracedPlane plane, TracedPlot chart, List<Integer> points, List<int[]> food, double bright,
            int steps, Tracer t) {
        t.set("step", steps);
        plane.setField(size, size, (px, py) -> {
            double value = trail[(int) py][(int) px];
            if (value > bright) {
                value = bright;
            }
            return (int) (value * 1000.0 + 0.5) / 1000.0;
        }, false);
        for (int k = 0; k < points.size(); k++) {
            plane.move(points.get(k), (int) x[k], (int) y[k]);
        }
        chart.add(TOP_TENTH, steps, concentration());
        if (!food.isEmpty()) {
            chart.add(NEAR_FOOD, steps, nearFood(food));
        }
    }

    public static void run(Json input, Tracer t) {
        int size = input.get("size").asInt();
        int agents = input.get("agents").asInt();
        SlimeMould colony = new SlimeMould(size, agents, input.get("reach").asDouble(), input.get("spread").asInt(),
                input.get("turn").asInt(), input.get("deposit").asDouble(), input.get("decay").asDouble(),
                input.get("sensing").asBoolean(), new Prng(input.get("seed").asLong()));
        TracedPlane plane = t.plane("dish", Json.parse("{\"x_min\": 0, \"x_max\": " + (size - 1) + ", \"y_min\": 0, \"y_max\": "
                + (size - 1) + "}"));
        List<int[]> food = new ArrayList<>();
        for (Json cell : input.get("food").asList()) {
            food.add(cell.asIntArray());
        }
        TracedPlot chart = t.plot("gathering", food.isEmpty() ? List.of(TOP_TENTH) : List.of(TOP_TENTH, NEAR_FOOD), "step",
                "percent");
        t.set("agents", agents);
        for (int[] cell : food) {
            plane.add(cell[0], cell[1], "food", "diamond");
        }
        List<Integer> points = new ArrayList<>();
        for (int k = 0; k < Math.min(TRACKED, agents); k++) {
            points.add(plane.add((int) colony.x[k], (int) colony.y[k]));
        }
        double bright = input.get("bright").asDouble();
        double foodAmount = input.get("food_amount").asDouble();
        int total = input.get("steps").asInt();
        int showEvery = input.get("show_every").asInt();
        colony.show(plane, chart, points, food, bright, 0, t);
        for (int steps = 1; steps <= total; steps++) {
            colony.step(food, foodAmount);
            if (steps % showEvery == 0 || steps == total) {
                colony.show(plane, chart, points, food, bright, steps, t);
            }
        }
    }
}
