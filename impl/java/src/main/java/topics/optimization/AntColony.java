// Ant colony optimisation: ants build tours by chance, favouring short roads and roads on good tours.
package topics.optimization;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class AntColony {
    private AntColony() {}

    /** The shortest tour any ant found, and its length. */
    public record Result(List<Integer> tour, double length) {}

    /** The straight-line distance between every pair of cities. */
    public static double[][] roadLengths(double[] xs, double[] ys) {
        int n = xs.length;
        double[][] length = new double[n][n];
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                double dx = xs[i] - xs[j];
                double dy = ys[i] - ys[j];
                length[i][j] = Math.sqrt(dx * dx + dy * dy);
            }
        }
        return length;
    }

    /** The base multiplied by itself {@code exponent} times. The exponents here are small whole numbers. */
    public static double power(double base, int exponent) {
        double result = 1.0;
        for (int k = 0; k < exponent; k++) {
            result *= base;
        }
        return result;
    }

    /** The length of a round trip through the cities in the order given. */
    public static double tourLength(double[][] length, List<Integer> tour) {
        double total = 0.0;
        for (int k = 0; k < tour.size(); k++) {
            total += length[tour.get(k)][tour.get((k + 1) % tour.size())];
        }
        return total;
    }

    /** The positions of a tour's cities, in the order it visits them. */
    private static List<double[]> route(double[] xs, double[] ys, List<Integer> tour) {
        List<double[]> positions = new ArrayList<>();
        for (int city : tour) {
            positions.add(new double[] {xs[city], ys[city]});
        }
        return positions;
    }

    /** One ant's tour: from a random city, keep choosing the next city by chance, weighted by appeal. */
    public static List<Integer> buildTour(TracedPlane plane, List<Integer> cities, double[][] length,
            double[][] pheromone, int alpha, int beta, Prng prng) {
        int n = cities.size();
        int current = prng.nextInt(n);
        boolean[] visited = new boolean[n];
        visited[current] = true;
        List<Integer> tour = new ArrayList<>(List.of(current));
        plane.mark(cities.get(current), "active");
        plane.path("ant tour", List.of(new double[] {plane.x(cities.get(current)), plane.y(cities.get(current))}),
                false, "frontier");

        while (tour.size() < n) {
            // The appeal of a road is the strength of its trail to the power alpha
            // times its nearness (one over its length) to the power beta.
            double[] appeal = new double[n];
            double total = 0.0;
            for (int city = 0; city < n; city++) {
                if (!visited[city]) {
                    double trail = power(pheromone[current][city], alpha);
                    double nearness = power(1.0 / length[current][city], beta);
                    appeal[city] = trail * nearness;
                    total += appeal[city];
                }
            }

            // Spin a wheel on which every city still to visit has a slice as wide as its appeal.
            double spin = prng.nextDouble() * total;
            int chosen = -1;
            for (int city = 0; city < n; city++) {
                if (!visited[city]) {
                    chosen = city;
                    spin -= appeal[city];
                    if (spin < 0.0) {
                        break;
                    }
                }
            }

            visited[chosen] = true;
            tour.add(chosen);
            current = chosen;
            plane.mark(cities.get(current), "active");
            plane.extend("ant tour", plane.x(cities.get(current)), plane.y(cities.get(current)));
        }

        plane.markAll(cities, "idle");
        return tour;
    }

    /** For the picture only: the strongest trail that passes near a position, fading away from its road. */
    public static double trailNear(double[] xs, double[] ys, double[][] pheromone, double x, double y) {
        double reach = 0.045; // how far from a road its trail is still drawn
        double strongest = 0.0;
        int n = xs.length;
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++) {
                // How far along the road from i to j is the place on it nearest to (x, y)?
                double roadX = xs[j] - xs[i];
                double roadY = ys[j] - ys[i];
                double along = ((x - xs[i]) * roadX + (y - ys[i]) * roadY) / (roadX * roadX + roadY * roadY);
                if (along < 0.0) {
                    along = 0.0;
                }
                if (along > 1.0) {
                    along = 1.0;
                }
                double dx = x - (xs[i] + along * roadX);
                double dy = y - (ys[i] + along * roadY);
                double shown = pheromone[i][j] * (1.0 - (dx * dx + dy * dy) / (reach * reach));
                if (shown > strongest) {
                    strongest = shown;
                }
            }
        }
        return Math.floor(strongest * 100.0) / 100.0; // hundredths are plenty for a picture
    }

    /** Return the shortest tour any ant found, and its length. The cities must all be in different places. */
    public static Result antColony(TracedPlane plane, TracedPlot chart, Tracer t, List<Integer> cities, int ants,
            int iterations, int alpha, int beta, double evaporation, double deposit, Prng prng) {
        int n = cities.size();
        double[] xs = new double[n];
        double[] ys = new double[n];
        for (int k = 0; k < n; k++) {
            xs[k] = plane.x(cities.get(k));
            ys[k] = plane.y(cities.get(k));
        }
        double[][] length = roadLengths(xs, ys);
        double[][] pheromone = new double[n][n];
        for (double[] row : pheromone) {
            Arrays.fill(row, 1.0); // every road starts with the same trail
        }
        plane.setField(49, 49, (x, y) -> trailNear(xs, ys, pheromone, x, y), false);
        List<Integer> bestTour = new ArrayList<>();
        double bestLength = 0.0;

        for (int iteration = 1; iteration <= iterations; iteration++) {
            t.set("iteration", iteration);
            List<List<Integer>> tours = new ArrayList<>();
            List<Double> lengths = new ArrayList<>();
            double total = 0.0;
            for (int ant = 0; ant < ants; ant++) {
                if (iteration > 1) {
                    t.pause(); // after the first iteration only the finished tour is shown
                }
                List<Integer> tour = buildTour(plane, cities, length, pheromone, alpha, beta, prng);
                t.resume();
                double travelled = tourLength(length, tour);
                plane.path("ant tour", route(xs, ys, tour), true, "frontier");
                t.set("tour length", travelled);
                if (bestTour.isEmpty() || travelled < bestLength) {
                    bestTour = tour;
                    bestLength = travelled;
                    plane.path("best tour", route(xs, ys, tour), true, "path");
                    t.set("best length", bestLength);
                }
                tours.add(tour);
                lengths.add(travelled);
                total += travelled;
            }

            // Every trail fades a little, then each ant strengthens the roads of its own tour:
            // the shorter the tour, the more it lays down.
            double kept = 1.0 - evaporation;
            for (int i = 0; i < n; i++) {
                for (int j = 0; j < n; j++) {
                    pheromone[i][j] *= kept;
                }
            }
            for (int ant = 0; ant < ants; ant++) {
                for (int k = 0; k < n; k++) {
                    int a = tours.get(ant).get(k);
                    int b = tours.get(ant).get((k + 1) % n);
                    pheromone[a][b] += deposit / lengths.get(ant);
                    pheromone[b][a] = pheromone[a][b];
                }
            }
            plane.setField(49, 49, (x, y) -> trailNear(xs, ys, pheromone, x, y), false);
            chart.add("best", iteration, bestLength);
            chart.add("mean", iteration, total / ants);
            if (iteration == 1 && iterations > 1) {
                t.note("That iteration showed every choice. From here on each ant's finished tour is drawn in one step");
            }
        }

        plane.path("ant tour", List.of(), false, null);
        return new Result(bestTour, bestLength);
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("map", input.get("plane"));
        List<Integer> cities = new ArrayList<>();
        for (Json city : input.get("cities").asList()) {
            cities.add(plane.add(city.get("x").asDouble(), city.get("y").asDouble(), city.get("label").asString(),
                    "dot"));
        }
        TracedPlot chart = t.plot("length", List.of("best", "mean"), "iteration", "tour length");
        antColony(plane, chart, t, cities, input.get("ants").asInt(), input.get("iterations").asInt(),
                input.get("alpha").asInt(), input.get("beta").asInt(), input.get("evaporation").asDouble(),
                input.get("deposit").asDouble(), new Prng(input.get("seed").asLong()));
    }
}
