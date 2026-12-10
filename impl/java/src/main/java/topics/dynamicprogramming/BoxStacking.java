// Box stacking: the tallest stack of boxes, each base strictly smaller in both directions than the one below.
//
// Every box may be used in any of its three rotations, as often as wanted. Sort the rotations by base,
// widest first, and the problem becomes a longest increasing subsequence weighted by height.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.List;

public final class BoxStacking {
    private BoxStacking() {}

    private static final int HEIGHT = 0, WIDTH = 1, DEPTH = 2, BEST = 3; // the columns of the table

    /** One way up of a box: its height, and its base with width no more than depth. */
    public record Rotation(int height, int width, int depth, String name) {}

    /** Each box three ways up, widest base first. The rotations of box A are called A1, A2 and A3. */
    public static List<Rotation> rotations(Json boxes) {
        List<Rotation> found = new ArrayList<>();
        for (int b = 0; b < boxes.size(); b++) {
            int x = boxes.get(b).get(0).asInt();
            int y = boxes.get(b).get(1).asInt();
            int z = boxes.get(b).get(2).asInt();
            int[][] ways = {{x, y, z}, {y, x, z}, {z, x, y}};
            for (int r = 0; r < 3; r++) {
                int p = ways[r][1];
                int q = ways[r][2];
                found.add(new Rotation(ways[r][0], Math.min(p, q), Math.max(p, q), (char) ('A' + b) + String.valueOf(r + 1)));
            }
        }
        // Stable: rotations with the same base keep the order in which they were made.
        found.sort(Comparator.comparingInt(Rotation::width).reversed().thenComparing(Comparator.comparingInt(Rotation::depth).reversed()));
        return found;
    }

    /** Fill in the tallest stack with each rotation on top. Return the rows of a tallest stack, bottom first. */
    public static List<Integer> solve(TracedGrid table, Tracer t) {
        int n = table.rows();
        int[] below = new int[n]; // the rotation under row i in its tallest stack, or -1 if it stands on the floor
        for (int i = 0; i < n; i++) {
            below[i] = -1;
            int height = table.get(i, HEIGHT);
            int width = table.get(i, WIDTH);
            int depth = table.get(i, DEPTH);
            int best = height; // on the floor
            for (int j = 0; j < i; j++) { // only rows above have a wider base
                int belowWidth = table.get(j, WIDTH);
                int belowDepth = table.get(j, DEPTH);
                if (belowWidth > width && belowDepth > depth) {
                    int candidate = table.get(j, BEST) + height; // on top of the best stack ending in rotation j
                    if (candidate > best) {
                        best = candidate;
                        below[i] = j;
                    }
                }
            }
            table.set(i, BEST, best);
        }

        int top = 0;
        for (int i = 1; i < n; i++) {
            if (table.value(i, BEST) > table.value(top, BEST)) {
                top = i;
            }
        }
        t.set("tallest", table.value(top, BEST));

        List<Integer> stack = new ArrayList<>();
        int k = top;
        while (k != -1) {
            for (int c = 0; c < 4; c++) {
                table.mark(k, c, "path");
            }
            stack.add(k);
            k = below[k];
        }
        Collections.reverse(stack);
        return stack;
    }

    /** Draw the stack from the side: each box as a rectangle as wide as its base, centred. */
    private static void draw(TracedGrid table, List<String> names, List<Integer> stack, Tracer t) {
        int reach = table.value(stack.get(0), WIDTH) / 2 + 1; // the bottom box is the widest
        int tallest = table.value(stack.get(stack.size() - 1), BEST);
        TracedPlane plane = t.plane("stack", Json.parse("{\"x_min\": " + (-reach) + ", \"x_max\": " + reach
                + ", \"y_min\": 0, \"y_max\": " + tallest + ", \"x_label\": \"width\", \"y_label\": \"height\"}"));
        int floor = 0;
        for (int k : stack) {
            double half = table.value(k, WIDTH) / 2.0;
            int top = floor + table.value(k, HEIGHT);
            plane.path(names.get(k), List.of(new double[] {-half, floor}, new double[] {half, floor},
                    new double[] {half, top}, new double[] {-half, top}), true, "path");
            floor = top;
        }
    }

    public static void run(Json input, Tracer t) {
        List<Rotation> found = rotations(input.get("boxes"));
        List<String> names = new ArrayList<>();
        StringBuilder spec = new StringBuilder("{\"values\": [");
        for (int i = 0; i < found.size(); i++) {
            Rotation r = found.get(i);
            names.add(r.name());
            spec.append(i == 0 ? "" : ", ").append('[').append(r.height()).append(", ").append(r.width())
                    .append(", ").append(r.depth()).append(", null]");
        }
        spec.append("], \"row_labels\": [");
        for (int i = 0; i < names.size(); i++) {
            spec.append(i == 0 ? "" : ", ").append('"').append(names.get(i)).append('"');
        }
        spec.append("], \"col_labels\": [\"height\", \"width\", \"depth\", \"tallest stack\"]}");
        TracedGrid table = t.grid("boxes", Json.parse(spec.toString()));
        List<Integer> stack = solve(table, t);
        draw(table, names, stack, t);
    }
}
