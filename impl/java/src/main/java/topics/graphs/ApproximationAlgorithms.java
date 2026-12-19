// Three approximation algorithms with proven guarantees, each compared with the exact optimum found by brute
// force: vertex cover from a maximal matching (at most twice optimal), greedy set cover (within a factor
// H(largest set) of optimal) and Christofides' tour for metric travelling salesman (at most 1.5 times optimal).
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedSymbolList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

public final class ApproximationAlgorithms {
    private ApproximationAlgorithms() {}

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    static String decimal(double value) {
        long hundredths = (long) Math.floor(Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    // -- Vertex cover ---------------------------------------------------------------------------------

    /** Walk the edges; whenever neither end of an edge is covered yet, take both ends. Returns the cover. */
    static List<Integer> matchingCover(TracedGraph g, Tracer t) {
        boolean[] covered = new boolean[g.size()];
        List<Integer> cover = new ArrayList<>();
        for (TracedGraph.Edge e : g.edges()) {
            int u = e.u();
            int v = e.v();
            g.inspect(u, v);
            if (!covered[u] && !covered[v]) {
                covered[u] = true;
                covered[v] = true;
                cover.add(u);
                cover.add(v);
                g.markEdge(u, v, "path"); // no other taken edge shares an end with this one
                g.markNode(u, "done");
                g.markNode(v, "done");
                t.set("cover", cover.size());
            } else {
                g.markEdge(u, v, "visited"); // already covered by an end taken earlier
            }
        }
        return cover;
    }

    /** The smallest set of nodes touching every edge, by trying every set in order of size. */
    static List<Integer> smallestCover(int n, List<TracedGraph.Edge> edges) {
        List<Integer> best = new ArrayList<>();
        for (int u = 0; u < n; u++) {
            best.add(u);
        }
        for (int mask = 0; mask < 1 << n; mask++) {
            if (Integer.bitCount(mask) >= best.size()) {
                continue;
            }
            boolean touchesAll = true;
            for (TracedGraph.Edge e : edges) {
                if (((mask >> e.u()) & 1) == 0 && ((mask >> e.v()) & 1) == 0) {
                    touchesAll = false;
                }
            }
            if (touchesAll) {
                best = new ArrayList<>();
                for (int u = 0; u < n; u++) {
                    if (((mask >> u) & 1) == 1) {
                        best.add(u);
                    }
                }
            }
        }
        return best;
    }

    static void vertexCover(Json input, Tracer t) {
        t.legend("path", "Taken edge");
        t.legend("done", "In the cover");
        t.legend("visited", "Already covered");
        t.legend("target", "In a smallest cover");
        TracedGraph g = t.graph("g", input.get("graph"));
        t.note("Take any edge with neither end covered, and put both its ends in the cover");
        List<Integer> cover = matchingCover(g, t);
        int taken = cover.size() / 2;
        t.note("The " + taken + " taken edges share no ends, so any cover needs a different node for each of them: at least "
                + taken + " nodes. This cover has " + cover.size() + ", so it is at most twice the smallest");
        List<Integer> best = smallestCover(g.size(), g.edges());
        List<String> names = new ArrayList<>();
        for (int u : best) {
            g.markNode(u, "target");
            names.add(g.label(u));
        }
        t.set("smallest cover", best.size());
        t.note("Trying every set of nodes finds a smallest cover: " + String.join(", ", names) + ", " + best.size()
                + " nodes. The ratio is " + decimal((double) cover.size() / best.size()));
    }

    // -- Set cover ------------------------------------------------------------------------------------

    /** Repeatedly take the set that covers the most elements not yet covered. Returns the sets taken. */
    static List<Integer> greedySetCover(TracedGrid table, List<List<Integer>> members, int elements, Tracer t) {
        int count = members.size();
        int newCol = elements; // the column that counts each set's uncovered elements
        boolean[] covered = new boolean[elements];
        boolean[] taken = new boolean[count];
        List<Integer> chosen = new ArrayList<>();
        int remaining = elements;
        while (remaining > 0) {
            int best = -1;
            int bestGain = 0;
            for (int s = 0; s < count; s++) {
                if (taken[s]) {
                    continue;
                }
                int gain = 0;
                for (int e : members.get(s)) {
                    if (!covered[e]) {
                        gain++;
                    }
                }
                table.set(s, newCol, gain);
                if (gain > bestGain) {
                    best = s;
                    bestGain = gain;
                }
            }
            taken[best] = true;
            chosen.add(best);
            table.mark(best, newCol, "target");
            for (int e : members.get(best)) {
                table.mark(best, e, "path");
                if (!covered[e]) {
                    covered[e] = true;
                    remaining--;
                    for (int s = 0; s < count; s++) {
                        if (s != best && members.get(s).contains(e)) {
                            table.mark(s, e, "rejected"); // covered now: it no longer counts for this set
                        }
                    }
                }
            }
            t.set("sets taken", chosen.size());
            t.set("uncovered", remaining);
        }
        return chosen;
    }

    /** The fewest sets whose union is everything, by trying every choice of sets. */
    static List<Integer> smallestSetCover(List<List<Integer>> members, int elements) {
        int count = members.size();
        List<Integer> best = new ArrayList<>();
        for (int s = 0; s < count; s++) {
            best.add(s);
        }
        for (int mask = 0; mask < 1 << count; mask++) {
            if (Integer.bitCount(mask) >= best.size()) {
                continue;
            }
            Set<Integer> covered = new HashSet<>();
            for (int s = 0; s < count; s++) {
                if (((mask >> s) & 1) == 1) {
                    covered.addAll(members.get(s));
                }
            }
            if (covered.size() == elements) {
                best = new ArrayList<>();
                for (int s = 0; s < count; s++) {
                    if (((mask >> s) & 1) == 1) {
                        best.add(s);
                    }
                }
            }
        }
        return best;
    }

    static void setCover(Json input, Tracer t) {
        t.legend("target", "Taken");
        t.legend("path", "Covered by a taken set");
        t.legend("rejected", "Already covered");
        int elements = input.get("elements").asInt();
        List<String> labels = new ArrayList<>();
        List<List<Integer>> members = new ArrayList<>();
        for (Json set : input.get("sets").asList()) {
            labels.add(set.get("name").asString());
            List<Integer> items = new ArrayList<>();
            for (Json e : set.get("items").asList()) {
                items.add(e.asInt() - 1);
            }
            members.add(items);
        }
        List<String> columns = new ArrayList<>();
        for (int e = 0; e < elements; e++) {
            columns.add(Integer.toString(e + 1));
        }
        columns.add("new");
        TracedGrid table = t.table("sets", labels, columns);
        for (int s = 0; s < members.size(); s++) {
            for (int e : members.get(s)) {
                table.set(s, e, 1);
            }
        }
        t.note("Each round, count the uncovered elements in every set and take the set with the most");
        List<Integer> chosen = greedySetCover(table, members, elements, t);
        List<Integer> best = smallestSetCover(members, elements);
        int largest = 0;
        for (List<Integer> m : members) {
            largest = Math.max(largest, m.size());
        }
        double bound = 0.0;
        for (int k = 1; k <= largest; k++) {
            bound += 1.0 / k;
        }
        t.set("smallest cover", best.size());
        List<String> chosenNames = new ArrayList<>();
        for (int s : chosen) {
            chosenNames.add(labels.get(s));
        }
        List<String> bestNames = new ArrayList<>();
        for (int s : best) {
            bestNames.add(labels.get(s));
        }
        t.note("Greedy took " + chosen.size() + " sets: " + String.join(", ", chosenNames) + ". Trying every choice finds "
                + best.size() + ": " + String.join(", ", bestNames) + ". The guarantee is a factor of at most "
                + "1 + 1/2 + ... + 1/" + largest + " = " + decimal(bound));
    }

    // -- Christofides ---------------------------------------------------------------------------------

    /** City-block distance: a metric, so every detour is at least as long as the direct route. */
    static int distance(int[][] points, int a, int b) {
        return Math.abs(points[a][0] - points[b][0]) + Math.abs(points[a][1] - points[b][1]);
    }

    /** Prim's minimum spanning tree from point 0, as (parent, child) pairs in the order they join. */
    static List<int[]> spanningTree(int[][] points) {
        int n = points.length;
        boolean[] joined = new boolean[n];
        int[] key = new int[n]; // the shortest link from the tree to each point, or -1
        int[] parent = new int[n];
        for (int v = 0; v < n; v++) {
            key[v] = -1;
            parent[v] = -1;
        }
        key[0] = 0;
        List<int[]> order = new ArrayList<>();
        for (int step = 0; step < n; step++) {
            int u = -1;
            for (int v = 0; v < n; v++) {
                if (!joined[v] && key[v] >= 0 && (u == -1 || key[v] < key[u])) {
                    u = v;
                }
            }
            joined[u] = true;
            if (parent[u] >= 0) {
                order.add(new int[] {parent[u], u});
            }
            for (int v = 0; v < n; v++) {
                int d = distance(points, u, v);
                if (!joined[v] && (key[v] < 0 || d < key[v])) {
                    key[v] = d;
                    parent[v] = u;
                }
            }
        }
        return order;
    }

    /** The pairing of the odd points with the least total distance, by trying every pairing. */
    static List<int[]> bestMatching(int[][] points, List<Integer> odd) {
        if (odd.isEmpty()) {
            return new ArrayList<>();
        }
        int first = odd.get(0);
        List<int[]> best = new ArrayList<>();
        int bestLength = -1;
        for (int k = 1; k < odd.size(); k++) {
            List<Integer> others = new ArrayList<>();
            for (int i = 1; i < odd.size(); i++) {
                if (i != k) {
                    others.add(odd.get(i));
                }
            }
            List<int[]> rest = bestMatching(points, others);
            int length = distance(points, first, odd.get(k));
            for (int[] pair : rest) {
                length += distance(points, pair[0], pair[1]);
            }
            if (bestLength == -1 || length < bestLength) {
                bestLength = length;
                best = new ArrayList<>();
                best.add(new int[] {first, odd.get(k)});
                best.addAll(rest);
            }
        }
        return best;
    }

    /** Hierholzer's algorithm: a closed walk from point 0 that uses every link exactly once. */
    static List<Integer> eulerCircuit(int n, List<int[]> links) {
        List<List<Integer>> around = new ArrayList<>(); // the links at each point, by number
        for (int p = 0; p < n; p++) {
            around.add(new ArrayList<>());
        }
        for (int k = 0; k < links.size(); k++) {
            around.get(links.get(k)[0]).add(k);
            around.get(links.get(k)[1]).add(k);
        }
        boolean[] used = new boolean[links.size()];
        int[] nextLink = new int[n];
        List<Integer> stack = new ArrayList<>(List.of(0));
        List<Integer> circuit = new ArrayList<>();
        while (!stack.isEmpty()) {
            int u = stack.get(stack.size() - 1);
            while (nextLink[u] < around.get(u).size() && used[around.get(u).get(nextLink[u])]) {
                nextLink[u]++;
            }
            if (nextLink[u] == around.get(u).size()) {
                circuit.add(stack.remove(stack.size() - 1));
            } else {
                int k = around.get(u).get(nextLink[u]);
                used[k] = true;
                int[] link = links.get(k);
                stack.add(link[0] == u ? link[1] : link[0]);
            }
        }
        Collections.reverse(circuit);
        return circuit;
    }

    static int tourLength(int[][] points, List<Integer> tour) {
        int length = 0;
        for (int i = 0; i < tour.size(); i++) {
            length += distance(points, tour.get(i), tour.get((i + 1) % tour.size()));
        }
        return length;
    }

    /** The length of the shortest tour, by trying every order of the points after the first. */
    static int shortestTour(int[][] points) {
        int[] order = new int[points.length - 1];
        for (int i = 0; i < order.length; i++) {
            order[i] = i + 1;
        }
        int[] best = {-1};
        permute(points, order, 0, best);
        return best[0];
    }

    private static void permute(int[][] points, int[] order, int k, int[] best) {
        if (k == order.length) {
            List<Integer> tour = new ArrayList<>(List.of(0));
            for (int p : order) {
                tour.add(p);
            }
            int length = tourLength(points, tour);
            if (best[0] == -1 || length < best[0]) {
                best[0] = length;
            }
            return;
        }
        for (int i = k; i < order.length; i++) {
            int swap = order[k];
            order[k] = order[i];
            order[i] = swap;
            permute(points, order, k + 1, best);
            swap = order[k];
            order[k] = order[i];
            order[i] = swap;
        }
    }

    private static boolean contains(List<int[]> pairs, int a, int b) {
        for (int[] p : pairs) {
            if ((p[0] == a && p[1] == b) || (p[0] == b && p[1] == a)) {
                return true;
            }
        }
        return false;
    }

    static void christofides(Json input, Tracer t) {
        t.legend("tree", "Spanning tree");
        t.legend("frontier", "Odd degree");
        t.legend("path", "Matching");
        t.legend("done", "Tour");
        List<Json> listed = input.get("points").asList();
        int n = listed.size();
        int[][] points = new int[n][];
        for (int p = 0; p < n; p++) {
            points[p] = listed.get(p).asIntArray();
        }
        int size = input.get("size").asInt();
        TracedGraph g = t.emptyGraph("g", false);
        for (int p = 0; p < n; p++) {
            g.addNode(String.valueOf((char) ('A' + p)), 0.05 + 0.9 * points[p][0] / size, 0.05 + 0.9 * points[p][1] / size);
        }
        t.note("Distances are city-block distances, which obey the triangle inequality. Step 1: a minimum spanning tree");
        List<int[]> tree = spanningTree(points);
        int treeWeight = 0;
        int[] degree = new int[n];
        for (int[] edge : tree) {
            int a = edge[0];
            int b = edge[1];
            g.addEdge(a, b, distance(points, a, b));
            g.markEdge(a, b, "tree");
            treeWeight += distance(points, a, b);
            degree[a]++;
            degree[b]++;
        }
        t.set("tree", treeWeight);
        List<Integer> odd = new ArrayList<>();
        for (int p = 0; p < n; p++) {
            if (degree[p] % 2 == 1) {
                odd.add(p);
            }
        }
        for (int p : odd) {
            g.markNode(p, "frontier");
        }
        t.note("Step 2: " + odd.size() + " points have odd degree. Pair them up as cheaply as possible (tried every pairing)");
        List<int[]> matching = bestMatching(points, odd);
        int matchingWeight = 0;
        List<int[]> doubled = new ArrayList<>(); // tree edges that the matching uses a second time
        for (int[] pair : matching) {
            int a = pair[0];
            int b = pair[1];
            int d = distance(points, a, b);
            matchingWeight += d;
            if (contains(tree, a, b)) {
                g.labelEdge(a, b, d + " x2"); // the tree edge is used twice
                doubled.add(pair);
            } else {
                g.addEdge(a, b, d);
                g.markEdge(a, b, "path");
            }
        }
        t.set("matching", matchingWeight);
        List<int[]> links = new ArrayList<>(tree);
        links.addAll(matching);
        List<Integer> circuit = eulerCircuit(n, links);
        TracedSymbolList walk = t.symbolList("Euler tour");
        t.note("Step 3: now every point has even degree, so one closed walk uses every edge once");
        for (int p : circuit) {
            walk.append(g.label(p));
        }
        t.note("Step 4: follow the walk, skipping points already visited. By the triangle inequality a shortcut is never longer");
        TracedSymbolList tourList = t.symbolList("tour");
        boolean[] seen = new boolean[n];
        List<Integer> tour = new ArrayList<>();
        for (int p : circuit.subList(0, circuit.size() - 1)) {
            if (!seen[p]) {
                seen[p] = true;
                tour.add(p);
                tourList.append(g.label(p));
                g.markNode(p, "done");
            }
        }
        boolean[][] inTour = new boolean[n][n];
        for (int i = 0; i < n; i++) {
            int a = tour.get(i);
            int b = tour.get((i + 1) % n);
            inTour[a][b] = true;
            inTour[b][a] = true;
        }
        for (TracedGraph.Edge e : g.edges()) {
            int a = e.u();
            int b = e.v();
            if (inTour[a][b]) {
                inTour[a][b] = false; // drawn already
                inTour[b][a] = false;
                g.markEdge(a, b, "done");
                if (contains(doubled, a, b)) {
                    g.labelEdge(a, b, null);
                }
            } else {
                g.removeEdge(a, b);
            }
        }
        for (int i = 0; i < n; i++) {
            int a = tour.get(i);
            int b = tour.get((i + 1) % n);
            if (inTour[a][b]) {
                inTour[a][b] = false;
                inTour[b][a] = false;
                g.addEdge(a, b, distance(points, a, b));
                g.markEdge(a, b, "done");
            }
        }
        int length = tourLength(points, tour);
        t.set("tour", length);
        int best = shortestTour(points);
        t.set("shortest tour", best);
        t.note("The tree weighs at most the shortest tour (" + best + "), the matching at most half of it, so the tour, "
                + length + ", is at most 1.5 times the shortest. Trying every order: ratio "
                + decimal((double) length / best));
    }

    public static void run(Json input, Tracer t) {
        String problem = input.get("problem").asString();
        if (problem.equals("vertex cover")) {
            vertexCover(input, t);
        } else if (problem.equals("set cover")) {
            setCover(input, t);
        } else {
            christofides(input, t);
        }
    }
}
