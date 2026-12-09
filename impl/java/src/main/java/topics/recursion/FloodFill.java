// Flood fill: paint every cell that can be reached from a start cell, by recursion.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class FloodFill {
    private FloodFill() {}

    /** Return the cells reachable from start, in the order they were painted. */
    public static List<Integer> paint(TracedGrid grid, Tracer t, int start) {
        boolean[] painted = new boolean[grid.size()];
        List<Integer> order = new ArrayList<>();
        fill(grid, t, start, 1, painted, order);
        t.set("painted", order.size());
        return order;
    }

    /** Paint this cell, then every unpainted cell that can be reached through it. */
    private static void fill(TracedGrid grid, Tracer t, int cell, int depth, boolean[] painted, List<Integer> order) {
        t.enter("fill", "r", grid.row(cell), "c", grid.col(cell));
        painted[cell] = true;
        order.add(cell);
        grid.setCell(cell, depth); // how many calls are open, this one included
        grid.markCell(cell, "active");
        for (int neighbor : grid.neighbors(cell)) {
            if (!painted[neighbor]) {
                fill(grid, t, neighbor, depth + 1, painted, order);
            }
        }
        grid.markCell(cell, "done");
        t.exit();
    }

    public static void run(Json input, Tracer t) {
        TracedGrid grid = t.grid("grid", input.get("grid"));
        Json start = input.get("start");
        paint(grid, t, grid.cell(start.get(0).asInt(), start.get(1).asInt()));
    }
}
