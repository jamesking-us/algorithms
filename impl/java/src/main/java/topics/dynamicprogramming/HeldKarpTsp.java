// Held-Karp: the shortest round trip through every city, by dynamic programming over sets of cities.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class HeldKarpTsp {
    private HeldKarpTsp() {}

    /** The length of a shortest tour that starts and ends at city 0, and the tour itself. */
    public record Result(int length, int[] tour) {}

    /** How many cities are in a subset. Bit k of a subset is set when city k is in it. */
    public static int countCities(int subset) {
        int count = 0;
        while (subset > 0) {
            count += subset & 1;
            subset >>= 1;
        }
        return count;
    }

    /** The length of the road from city u to city v. */
    private static int road(TracedGraph g, int u, int v) {
        return (int) g.weight(u, v);
    }

    /**
     * A short name for a set of cities: their labels run together.
     *
     * <p>A set of more than three cities is named by the cities it leaves out, after a minus
     * sign, or is called "all" if it leaves out none: longer names would not fit over a column.
     */
    public static String setLabel(TracedGraph g, int subset) {
        StringBuilder inside = new StringBuilder();
        StringBuilder outside = new StringBuilder();
        for (int city = 1; city < g.size(); city++) {
            if ((subset & (1 << city)) != 0) {
                inside.append(g.label(city));
            } else {
                outside.append(g.label(city));
            }
        }
        if (countCities(subset) <= 3) {
            return inside.toString();
        }
        return outside.length() > 0 ? "-" + outside : "all";
    }

    /**
     * Return the length of a shortest tour that starts and ends at city 0, and the tour itself.
     *
     * <p>Every pair of cities must be joined by a road, and there must be at least two cities.
     */
    public static Result heldKarp(TracedGraph g, Tracer t) {
        int n = g.size();
        // Every non-empty set of cities that leaves out the start, smallest sets first.
        List<Integer> subsets = new ArrayList<>();
        int[] columnOf = new int[1 << n];
        for (int size = 1; size < n; size++) {
            for (int subset = 2; subset < 1 << n; subset += 2) {
                if (countCities(subset) == size) {
                    columnOf[subset] = subsets.size();
                    subsets.add(subset);
                }
            }
        }

        // The cell for city j and set S holds the length of the shortest path that starts at
        // city 0, visits every city of S and no other, and ends at j, which is in S.
        // City j has row j - 1; the sets are the columns.
        List<String> rowLabels = new ArrayList<>();
        for (int city = 1; city < n; city++) {
            rowLabels.add(g.label(city));
        }
        List<String> colLabels = new ArrayList<>();
        for (int subset : subsets) {
            colLabels.add(setLabel(g, subset));
        }
        TracedGrid cost = t.table("cost", rowLabels, colLabels);

        boolean quiet = false; // with six cities or more, the candidates for the larger sets are not shown
        for (int subset : subsets) {
            if (n > 5 && countCities(subset) == 3 && !quiet) {
                quiet = true;
                t.note("Larger sets are filled in the same way. From here on only the result in each cell is shown");
            }
            for (int last = 1; last < n; last++) {
                if ((subset & (1 << last)) == 0) {
                    continue;
                }
                int rest = subset ^ (1 << last); // the cities visited before the last one
                if (rest == 0) {
                    g.inspect(0, last);
                    cost.set(last - 1, columnOf[subset], road(g, 0, last)); // straight from the start
                    continue;
                }
                if (quiet) {
                    t.pause();
                }
                int shortest = -1;
                for (int before = 1; before < n; before++) {
                    if ((rest & (1 << before)) != 0) {
                        int soFar = cost.get(before - 1, columnOf[rest]);
                        g.inspect(before, last);
                        int candidate = soFar + road(g, before, last);
                        if (shortest < 0 || candidate < shortest) {
                            shortest = candidate;
                        }
                    }
                }
                t.resume();
                cost.set(last - 1, columnOf[subset], shortest);
            }
        }

        // Close the tour: from the last city of a path through all of them, go back to the start.
        int everything = subsets.get(subsets.size() - 1);
        int bestLength = -1;
        int bestLast = 0;
        for (int last = 1; last < n; last++) {
            int soFar = cost.get(last - 1, columnOf[everything]);
            g.inspect(last, 0);
            int candidate = soFar + road(g, last, 0);
            if (bestLength < 0 || candidate < bestLength) {
                bestLength = candidate;
                bestLast = last;
            }
        }
        t.set("tour length", bestLength);

        // Walk back through the table. Each cell on the way was built from one cell of the set
        // without its last city: the first one that gives exactly the cell's value.
        int[] tour = new int[n + 1];
        g.markEdge(bestLast, 0, "path");
        int subset = everything;
        int last = bestLast;
        for (int position = n - 1; position > 0; position--) {
            tour[position] = last;
            cost.mark(last - 1, columnOf[subset], "path");
            int rest = subset ^ (1 << last);
            int previous = 0; // the start, unless a city of the rest leads here
            for (int before = 1; before < n; before++) {
                if ((rest & (1 << before)) != 0) {
                    int through = cost.value(before - 1, columnOf[rest]) + road(g, before, last);
                    if (through == cost.value(last - 1, columnOf[subset])) {
                        previous = before;
                        break;
                    }
                }
            }
            g.markEdge(previous, last, "path");
            subset = rest;
            last = previous;
        }

        TracedList order = t.list("tour", "cities");
        for (int city : tour) {
            order.append(city);
        }
        return new Result(bestLength, tour);
    }

    public static void run(Json input, Tracer t) {
        heldKarp(t.graph("cities", input.get("graph")), t);
    }
}
