// Dancing links: Knuth's Algorithm X for exact cover, on a sparse table of doubly linked nodes.
//
// Each 1 in the table is a node linked to its neighbours left, right, up and down. Covering an item
// unlinks the options that contain it; uncovering puts the same nodes back in reverse order, which
// works because a removed node still remembers its neighbours.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

/**
 * Finds every set of options (rows) that together contain each item (column) exactly once.
 *
 * <p>Node 0 is the root, nodes 1..m head the item columns, and the rest are the 1s of the table.
 * The sizes table above the options shows how many options are still linked into each column.
 */
public final class DancingLinks {
    private final TracedGrid options;
    private final TracedGrid sizes;
    private final Tracer t;
    private final List<String> names; // what each option is called
    private final List<Integer> left = new ArrayList<>();
    private final List<Integer> right = new ArrayList<>();
    private final List<Integer> up = new ArrayList<>();
    private final List<Integer> down = new ArrayList<>();
    private final List<Integer> column = new ArrayList<>(); // the header of the node's column
    private final List<Integer> row = new ArrayList<>(); // the option the node belongs to (-1 for the root and headers)
    private final int[] size; // how many options are still linked into each column
    private final List<Integer> chosen = new ArrayList<>(); // the options picked so far
    private final List<List<Integer>> solutions = new ArrayList<>();

    private DancingLinks(TracedGrid options, TracedGrid sizes, Tracer t, List<String> names) {
        this.options = options;
        this.sizes = sizes;
        this.t = t;
        this.names = names;
        int items = options.cols();
        size = new int[items + 1];
        for (int c = 0; c <= items; c++) {
            // The root and the headers form one circular row; each header starts as an empty column.
            addNode(c, -1);
            left.set(c, c > 0 ? c - 1 : items);
            right.set(c, c < items ? c + 1 : 0);
        }
        for (int r = 0; r < options.rows(); r++) {
            int first = -1; // the option's first node
            for (int item = 0; item < items; item++) {
                if (options.value(r, item) == 0) {
                    continue;
                }
                int c = item + 1;
                int node = addNode(c, r);
                if (first < 0) {
                    first = node;
                } else {
                    // Append the node at the end of its option's circular row ...
                    left.set(node, left.get(first));
                    right.set(node, first);
                    right.set(left.get(first), node);
                    left.set(first, node);
                }
                // ... and at the bottom of its column.
                up.set(node, up.get(c));
                down.set(node, c);
                down.set(up.get(c), node);
                up.set(c, node);
                size[c]++;
            }
        }
        for (int c = 1; c <= items; c++) {
            sizes.set(0, c - 1, size[c]);
        }
    }

    /** A new node in this column and option, linked only to itself in all four directions. */
    private int addNode(int col, int option) {
        int node = left.size();
        left.add(node);
        right.add(node);
        up.add(node);
        down.add(node);
        column.add(col);
        row.add(option);
        return node;
    }

    /** Take node j out of its column. It keeps its own up and down links. */
    private void unlink(int j) {
        down.set(up.get(j), down.get(j));
        up.set(down.get(j), up.get(j));
        int c = column.get(j);
        size[c]--;
        options.mark(row.get(j), c - 1, "rejected");
        sizes.set(0, c - 1, size[c]);
    }

    /** Put node j back where it was, using the links it kept. */
    private void relink(int j) {
        int c = column.get(j);
        size[c]++;
        sizes.set(0, c - 1, size[c]);
        options.mark(row.get(j), c - 1, "idle");
        down.set(up.get(j), j);
        up.set(down.get(j), j);
    }

    /** Remove column c from the header row, and every option that contains c from the other columns. */
    private void cover(int c) {
        sizes.mark(0, c - 1, "rejected");
        right.set(left.get(c), right.get(c));
        left.set(right.get(c), left.get(c));
        for (int i = down.get(c); i != c; i = down.get(i)) {
            options.mark(row.get(i), c - 1, "rejected");
            for (int j = right.get(i); j != i; j = right.get(j)) {
                unlink(j);
            }
        }
    }

    /** Undo cover(c), visiting the nodes in exactly the opposite order. */
    private void uncover(int c) {
        for (int i = up.get(c); i != c; i = up.get(i)) {
            for (int j = left.get(i); j != i; j = left.get(j)) {
                relink(j);
            }
            options.mark(row.get(i), c - 1, "idle");
        }
        right.set(left.get(c), c);
        left.set(right.get(c), c);
        sizes.mark(0, c - 1, "idle");
    }

    /** Mark every cell of the option that node r belongs to. */
    private void markOption(int r, String state) {
        int j = r;
        do {
            options.mark(row.get(j), column.get(j) - 1, state);
            j = right.get(j);
        } while (j != r);
    }

    /** Algorithm X: cover the item with the fewest options left, then try each of those options in turn. */
    private void search() {
        t.enter("search", "depth", chosen.size());
        if (right.get(0) == 0) {
            // Every item is covered: the chosen options are an exact cover.
            List<Integer> cover = new ArrayList<>(chosen);
            cover.sort(null);
            solutions.add(cover);
            t.set("solutions", solutions.size());
            t.set("cover", cover.stream().map(names::get).collect(Collectors.joining(", ")));
            t.exit();
            return;
        }
        // Choose the column with the fewest options left: the leftmost of them on a tie.
        int best = 0;
        int fewest = 0;
        for (int c = right.get(0); c != 0; c = right.get(c)) {
            int count = sizes.get(0, c - 1);
            if (best == 0 || count < fewest) {
                best = c;
                fewest = count;
            }
        }
        if (fewest == 0) {
            // No option left contains this item, so nothing below here can cover it.
            sizes.mark(0, best - 1, "active");
            sizes.mark(0, best - 1, "idle");
            t.exit();
            return;
        }
        cover(best);
        for (int r = down.get(best); r != best; r = down.get(r)) {
            chosen.add(row.get(r));
            markOption(r, "path");
            for (int j = right.get(r); j != r; j = right.get(j)) {
                cover(column.get(j));
            }
            search();
            for (int j = left.get(r); j != r; j = left.get(j)) {
                uncover(column.get(j));
            }
            markOption(r, "rejected"); // still out of play while column best is covered
            chosen.remove(chosen.size() - 1);
        }
        uncover(best);
        t.exit();
    }

    /** Return every exact cover of the options table, each as a sorted list of row numbers. */
    public static List<List<Integer>> exactCovers(Tracer t, TracedGrid options, TracedGrid sizes, List<String> names) {
        DancingLinks links = new DancingLinks(options, sizes, t, names);
        links.search();
        if (links.solutions.isEmpty()) {
            t.note("Every branch ended at an item that no option left could cover: there is no exact cover");
        }
        return links.solutions;
    }

    public static void run(Json input, Tracer t) {
        Json spec = input.get("options");
        List<String> items = spec.get("col_labels").asList().stream().map(Json::asString).toList();
        List<String> names = spec.get("row_labels").asList().stream().map(Json::asString).toList();
        TracedGrid sizes = t.table("sizes", List.of("size"), items);
        TracedGrid options = t.grid("options", spec);
        t.legend("path", "Chosen");
        t.legend("rejected", "Covered");
        t.legend("active", "No option left");
        exactCovers(t, options, sizes, names);
    }
}
