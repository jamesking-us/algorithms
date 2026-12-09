// Nearest-neighbour tour: always travel to the closest city not yet visited, then improve the tour with 2-opt.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class NearestNeighbourTsp {
    private NearestNeighbourTsp() {}

    /** The length of the closed tour, including the leg from the last city back to the first. */
    static int tourLength(TracedGraph g, List<Integer> tour) {
        int total = 0;
        for (int i = 0; i < tour.size(); i++) {
            total += (int) g.weight(tour.get(i), tour.get((i + 1) % tour.size()));
        }
        return total;
    }

    /** Build a tour from start by always moving to the nearest unvisited city. Ties go to the earlier edge. */
    static List<Integer> nearestNeighbour(TracedGraph g, Tracer t, int start) {
        boolean[] visited = new boolean[g.size()];
        List<Integer> tour = new ArrayList<>();
        tour.add(start);
        visited[start] = true;
        g.markNode(start, "active");
        g.setValue(start, 1);
        int current = start;
        int length = 0;
        while (tour.size() < g.size()) {
            int nearest = -1;
            for (int v : g.neighbors(current)) {
                if (!visited[v] && (nearest == -1 || g.weight(current, v) < g.weight(current, nearest))) {
                    nearest = v;
                }
            }
            g.markNode(current, "done");
            g.markEdge(current, nearest, "path");
            visited[nearest] = true;
            tour.add(nearest);
            g.setValue(nearest, tour.size());
            g.markNode(nearest, "active");
            length += (int) g.weight(current, nearest);
            t.set("tour length", length);
            current = nearest;
        }
        g.markNode(current, "done");
        g.markEdge(current, start, "path"); // every city is visited: go home
        length += (int) g.weight(current, start);
        t.set("tour length", length);
        return tour;
    }

    /** Exchange two legs of the tour for two shorter ones, again and again, until no exchange helps. */
    static void twoOpt(TracedGraph g, Tracer t, List<Integer> tour) {
        int n = tour.size();
        int length = tourLength(g, tour);
        boolean improved = true;
        while (improved) {
            improved = false;
            for (int i = 0; i < n - 2; i++) {
                for (int j = i + 2; j < n; j++) {
                    if (i == 0 && j == n - 1) {
                        continue; // these two legs meet at the first city: there is nothing to exchange
                    }
                    int a = tour.get(i), b = tour.get(i + 1);
                    int c = tour.get(j), d = tour.get((j + 1) % n);
                    g.markEdge(a, b, "active");
                    g.markEdge(c, d, "active");
                    // Replace the legs a-b and c-d by a-c and b-d: is that shorter?
                    g.inspect(a, c);
                    g.inspect(b, d);
                    int change = (int) (g.weight(a, c) + g.weight(b, d) - g.weight(a, b) - g.weight(c, d));
                    if (change < 0) {
                        g.markEdge(a, b, "idle");
                        g.markEdge(c, d, "idle");
                        g.markEdge(a, c, "path");
                        g.markEdge(b, d, "path");
                        Collections.reverse(tour.subList(i + 1, j + 1)); // the cities from b to c, in reverse
                        for (int k = i + 1; k <= j; k++) {
                            g.setValue(tour.get(k), k + 1);
                        }
                        length += change;
                        t.set("tour length", length);
                        improved = true;
                    } else {
                        g.markEdge(a, b, "path");
                        g.markEdge(c, d, "path");
                    }
                }
            }
        }
    }

    /** Return a tour through every city, starting and ending at start. */
    public static List<Integer> planTour(TracedGraph g, Tracer t, int start) {
        List<Integer> tour = nearestNeighbour(g, t, start);
        int greedy = tourLength(g, tour);
        t.set("nearest-neighbour length", greedy);
        t.note("The nearest-neighbour tour is " + greedy + " long. Now try every exchange of two legs");
        twoOpt(g, t, tour);
        int shorter = greedy - tourLength(g, tour);
        if (shorter > 0) {
            t.note("No exchange helps any more: 2-opt made the tour " + shorter + " shorter");
        } else {
            t.note("No exchange helps: the nearest-neighbour tour was already 2-optimal");
        }
        return tour;
    }

    public static void run(Json input, Tracer t) {
        TracedGraph g = t.graph("map", input.get("graph"));
        planTour(g, t, input.get("start").asInt());
    }
}
