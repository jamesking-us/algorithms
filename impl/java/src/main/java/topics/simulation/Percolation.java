// Percolation: open the sites of an n-by-n grid in random order until open sites join the top to the bottom.
//
// Union-find keeps track of which open sites are connected. Two extra elements, a virtual top
// joined to every open site in the first row and a virtual bottom joined to every open site in the
// last, turn "does any top site connect to any bottom site?" into one question: are the virtual
// top and the virtual bottom in the same set?
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Deque;
import java.util.List;

public final class Percolation {
    private Percolation() {}

    /** Disjoint sets over 0..count-1, with union by size and path compression. */
    private static final class UnionFind {
        private final int[] parent;
        private final int[] size;

        UnionFind(int count) {
            parent = new int[count];
            size = new int[count];
            for (int x = 0; x < count; x++) {
                parent[x] = x;
            }
            Arrays.fill(size, 1);
        }

        int find(int x) {
            int root = x;
            while (parent[root] != root) {
                root = parent[root];
            }
            while (x != root) { // path compression: point every node passed straight at the root
                int above = parent[x];
                parent[x] = root;
                x = above;
            }
            return root;
        }

        void union(int a, int b) {
            int rootA = find(a);
            int rootB = find(b);
            if (rootA == rootB) {
                return;
            }
            if (size[rootA] > size[rootB]) {
                int held = rootA;
                rootA = rootB;
                rootB = held;
            }
            parent[rootA] = rootB; // the smaller tree goes under the larger
            size[rootB] += size[rootA];
        }
    }

    /** The sites above, right of, below and left of this one. */
    private static List<Integer> neighbours(int site, int n) {
        int r = site / n;
        int c = site % n;
        int[][] steps = {{r - 1, c}, {r, c + 1}, {r + 1, c}, {r, c - 1}};
        List<Integer> out = new ArrayList<>();
        for (int[] step : steps) {
            if (0 <= step[0] && step[0] < n && 0 <= step[1] && step[1] < n) {
                out.add(step[0] * n + step[1]);
            }
        }
        return out;
    }

    /** Water reaches {@code site}: let it run on into every open site joined to it that is not yet full. */
    private static void fill(TracedGrid grid, int n, boolean[] isOpen, boolean[] full, int site) {
        Deque<Integer> stack = new ArrayDeque<>();
        stack.push(site);
        full[site] = true;
        while (!stack.isEmpty()) {
            int here = stack.pop();
            grid.mark(here / n + 1, here % n, "visited");
            for (int other : neighbours(here, n)) {
                if (isOpen[other] && !full[other]) {
                    full[other] = true;
                    stack.push(other);
                }
            }
        }
    }

    /**
     * Open sites in the given order until the system percolates. Returns how many were opened.
     * Site s is row s / n and column s % n of the n-by-n system, drawn one row lower on the grid:
     * the grid's first and last rows are the virtual top and bottom.
     */
    public static int percolate(TracedGrid grid, Tracer t, int n, List<Integer> order) {
        int top = n * n;
        int bottom = n * n + 1;
        UnionFind sets = new UnionFind(n * n + 2);
        boolean[] isOpen = new boolean[n * n];
        boolean[] full = new boolean[n * n];
        for (int c = 0; c < n; c++) {
            grid.mark(0, c, "visited");
            grid.mark(n + 1, c, "target");
        }
        int opened = 0;
        for (int site : order) {
            isOpen[site] = true;
            opened++;
            grid.mark(site / n + 1, site % n, "frontier");
            t.set("open sites", opened);
            if (site < n) {
                sets.union(site, top);
            }
            if (site >= n * (n - 1)) {
                sets.union(site, bottom);
            }
            for (int other : neighbours(site, n)) {
                if (isOpen[other]) {
                    sets.union(site, other);
                }
            }
            if (sets.find(site) == sets.find(top)) {
                fill(grid, n, isOpen, full, site);
            }
            if (sets.find(top) == sets.find(bottom)) {
                for (int c = 0; c < n; c++) {
                    grid.mark(n + 1, c, "visited");
                }
                t.set("fraction open", (double) opened / (n * n));
                t.note("The virtual top and bottom are in one set: the system percolates with " + opened + " of " + n * n
                        + " sites open.");
                return opened;
            }
        }
        return opened;
    }

    public static void run(Json input, Tracer t) {
        TracedGrid grid = t.grid("sites", input.get("grid"));
        int n = grid.cols();
        List<Integer> order = new ArrayList<>();
        for (int s = 0; s < n * n; s++) {
            order.add(s);
        }
        new Prng(input.get("seed").asLong()).shuffle(order);
        percolate(grid, t, n, order);
    }
}
