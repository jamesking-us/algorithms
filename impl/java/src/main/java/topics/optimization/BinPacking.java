// Bin packing: put items into as few bins of a fixed capacity as possible. Four quick rules (next fit, first
// fit, best fit, first fit decreasing) against the lower bound and the true optimum, found by exhaustive search
// on these small inputs.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class BinPacking {
    private BinPacking() {}

    static final List<String> RULES = List.of("next fit", "first fit", "best fit", "first fit decreasing");

    /** The open bin the item goes into under the rule, or -1 to open a new bin. `space` is the room left in each. */
    static int chooseBin(String rule, List<Integer> space, int size) {
        if (rule.equals("next fit")) {
            int last = space.size() - 1;
            return last >= 0 && space.get(last) >= size ? last : -1; // only the newest bin is still open
        }
        int choice = -1;
        for (int b = 0; b < space.size(); b++) {
            if (space.get(b) >= size) {
                if (!rule.equals("best fit")) {
                    return b; // first fit: the first bin with room
                }
                if (choice == -1 || space.get(b) < space.get(choice)) {
                    choice = b; // best fit: the bin with the least room that is still enough
                }
            }
        }
        return choice;
    }

    /** The positions of the items, largest first, ties in input order (insertion sort). */
    static int[] largestFirst(int[] sizes) {
        int[] order = new int[sizes.length];
        for (int i = 0; i < order.length; i++) {
            order[i] = i;
        }
        for (int i = 1; i < order.length; i++) {
            int k = i;
            while (k > 0 && sizes[order[k - 1]] < sizes[order[k]]) {
                int swap = order[k - 1];
                order[k - 1] = order[k];
                order[k] = swap;
                k--;
            }
        }
        return order;
    }

    /** The sizes in the order the rule takes them: first fit decreasing sorts them first. */
    static int[] inOrder(String rule, int[] sizes) {
        if (!rule.equals("first fit decreasing")) {
            return sizes.clone();
        }
        int[] order = largestFirst(sizes);
        int[] sorted = new int[sizes.length];
        for (int i = 0; i < order.length; i++) {
            sorted[i] = sizes[order[i]];
        }
        return sorted;
    }

    /** Place the items in order, by the rule. Returns the number of bins. `view`, if given, draws each step. */
    static int pack(String rule, int[] sizes, int capacity, View view) {
        List<Integer> space = new ArrayList<>();
        for (int i = 0; i < sizes.length; i++) {
            if (view != null) {
                view.items.pointer("item", i);
            }
            int size = view == null ? sizes[i] : view.items.get(i);
            int b = chooseBin(rule, space, size);
            if (b == -1) {
                space.add(capacity);
                b = space.size() - 1;
                if (view != null) {
                    view.openBin(b);
                }
            }
            if (view != null) {
                view.place(i, b, capacity - space.get(b), size);
            }
            space.set(b, space.get(b) - size);
        }
        if (view != null) {
            view.items.pointer("item", -1);
        }
        return space.size();
    }

    /** The optimum, by trying every bin for every item, largest first, and cutting off branches that cannot win. */
    static int fewestBins(int[] sizes, int capacity) {
        int[] ascending = sizes.clone();
        Arrays.sort(ascending);
        int[] order = new int[ascending.length];
        for (int i = 0; i < order.length; i++) {
            order[i] = ascending[order.length - 1 - i];
        }
        int[] best = {order.length};
        placeRest(order, capacity, 0, new ArrayList<>(), best);
        return best[0];
    }

    private static void placeRest(int[] order, int capacity, int i, List<Integer> space, int[] best) {
        if (space.size() >= best[0]) {
            return;
        }
        if (i == order.length) {
            best[0] = space.size();
            return;
        }
        for (int b = 0; b < space.size(); b++) {
            if (space.get(b) >= order[i]) {
                space.set(b, space.get(b) - order[i]);
                placeRest(order, capacity, i + 1, space, best);
                space.set(b, space.get(b) + order[i]);
            }
        }
        space.add(capacity - order[i]);
        placeRest(order, capacity, i + 1, space, best);
        space.remove(space.size() - 1);
    }

    /** The bins drawn on a plane: an outline per bin and a shaded box per item, with its label. */
    static final class View {
        final TracedPlane plane;
        final int capacity;
        List<String> labels;
        TracedArray items;
        int opened;
        final List<String> placed = new ArrayList<>();
        final List<Integer> points = new ArrayList<>();

        View(TracedPlane plane, int capacity, List<String> labels) {
            this.plane = plane;
            this.capacity = capacity;
            this.labels = labels;
        }

        void openBin(int b) {
            double c = capacity;
            plane.path("bin " + (b + 1), List.of(new double[] {b + 0.05, 0.0}, new double[] {b + 0.95, 0.0},
                    new double[] {b + 0.95, c}, new double[] {b + 0.05, c}), true, null);
            opened++;
        }

        void place(int i, int b, int level, int size) {
            String name = labels.get(i);
            plane.path(name, List.of(new double[] {b + 0.15, level + 0.1}, new double[] {b + 0.85, level + 0.1},
                    new double[] {b + 0.85, level + size - 0.1}, new double[] {b + 0.15, level + size - 0.1}),
                    true, "visited", true);
            points.add(plane.add(b + 0.5, level + size / 2.0, name + " " + size, "dot"));
            placed.add(name);
        }

        /** Empty every bin before the next rule runs. */
        void clear() {
            plane.removeAll(points);
            for (String name : placed) {
                plane.path(name, List.of(), false, null);
            }
            for (int b = 0; b < opened; b++) {
                plane.path("bin " + (b + 1), List.of(), false, null);
            }
            points.clear();
            placed.clear();
            opened = 0;
        }
    }

    /** Pack the items by each rule in turn and return the number of bins each one used. */
    static List<Integer> binPacking(int[] sizes, int capacity, Tracer t) {
        int n = sizes.length;
        List<String> labels = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            labels.add(String.valueOf((char) ('a' + i)));
        }
        int widest = 0;
        for (String rule : RULES) {
            widest = Math.max(widest, pack(rule, inOrder(rule, sizes), capacity, null));
        }
        TracedPlane plane = t.plane("bins", Json.parse("{\"x_min\": 0, \"x_max\": " + widest + ", \"y_min\": 0, \"y_max\": "
                + capacity + ", \"x_label\": \"bin\", \"y_label\": \"space used\"}"));
        List<String> rows = new ArrayList<>(RULES);
        rows.add("lower bound");
        rows.add("optimum");
        TracedGrid table = t.table("bins used", rows, List.of("bins"));
        int total = 0;
        for (int size : sizes) {
            total += size;
        }
        int lower = (total + capacity - 1) / capacity;
        table.set(4, 0, lower);
        t.note("Total size " + total + ", capacity " + capacity + ": no packing can use fewer than " + lower + " bins");
        View view = new View(plane, capacity, labels);
        view.items = t.labelledArray("items", sizes, labels);
        List<Integer> used = new ArrayList<>();
        for (String rule : RULES) {
            if (rule.equals("first fit decreasing")) {
                int[] order = largestFirst(sizes);
                List<String> sortedLabels = new ArrayList<>();
                int[] sortedSizes = new int[n];
                for (int i = 0; i < n; i++) {
                    sortedLabels.add(labels.get(order[i]));
                    sortedSizes[i] = sizes[order[i]];
                }
                view.labels = sortedLabels;
                view.items = t.labelledArray("items, largest first", sortedSizes, sortedLabels);
                t.note("First fit decreasing: sort the items, largest first, then use first fit");
            }
            if (!rule.equals(RULES.get(0))) {
                view.clear();
            }
            t.set("rule", rule);
            int[] current = new int[n];
            for (int i = 0; i < n; i++) {
                current[i] = view.items.peek(i);
            }
            int count = pack(rule, current, capacity, view);
            table.set(used.size(), 0, count);
            used.add(count);
        }
        int best = fewestBins(sizes, capacity);
        table.set(5, 0, best);
        for (int row = 0; row < 4; row++) {
            table.mark(row, 0, used.get(row) == best ? "done" : "rejected");
        }
        t.note("Trying every placement finds " + best + " bins. Next fit used " + used.get(0) + ", first fit " + used.get(1)
                + ", best fit " + used.get(2) + ", first fit decreasing " + used.get(3));
        return used;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Optimal");
        t.legend("rejected", "More than optimal");
        binPacking(input.get("items").asIntArray(), input.get("capacity").asInt(), t);
    }
}
