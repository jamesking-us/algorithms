// Marching squares: draw the contour line where a sampled field crosses a level, one square cell at a time.
//
// The field is known only at the corners of a grid of cells. A corner is inside if its value is at or above the
// level. Each cell turns its four corners into a 4-bit case number (top left 8, top right 4, bottom right 2,
// bottom left 1), and a table of the 16 cases says which of the cell's edges the contour crosses and how to join
// them. Where it crosses an edge is found by linear interpolation between the two corner values. Cases 5 and 10,
// two inside corners facing each other diagonally, are ambiguous: the average of the four corners decides whether
// the inside corners join through the middle of the cell.
package topics.simulation;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class MarchingSquares {
    private MarchingSquares() {}

    static final int TOP = 0;
    static final int RIGHT = 1;
    static final int BOTTOM = 2;
    static final int LEFT = 3;

    // The pairs of edges each case joins with a line. Cases 5 and 10 are given for a middle that is outside;
    // `segments` swaps them when the middle is inside.
    private static final int[][][] CASES = {
        {}, {{LEFT, BOTTOM}}, {{BOTTOM, RIGHT}}, {{LEFT, RIGHT}},
        {{TOP, RIGHT}}, {{LEFT, BOTTOM}, {TOP, RIGHT}}, {{TOP, BOTTOM}}, {{LEFT, TOP}},
        {{LEFT, TOP}}, {{TOP, BOTTOM}}, {{LEFT, TOP}, {BOTTOM, RIGHT}}, {{TOP, RIGHT}},
        {{LEFT, RIGHT}}, {{BOTTOM, RIGHT}}, {{LEFT, BOTTOM}}, {},
    };

    /** The cell's four corner bits: top left 8, top right 4, bottom right 2, bottom left 1. */
    static int caseNumber(int[][] values, int r, int c, double level) {
        int number = 0;
        if (values[r][c] >= level) {
            number += 8;
        }
        if (values[r][c + 1] >= level) {
            number += 4;
        }
        if (values[r + 1][c + 1] >= level) {
            number += 2;
        }
        if (values[r + 1][c] >= level) {
            number += 1;
        }
        return number;
    }

    /**
     * The edge pairs to join. In the two saddle cases a middle at or above the level joins the inside corners, which
     * cuts off the two outside corners instead.
     */
    static int[][] segments(int[][] values, int r, int c, int number, double level) {
        if (number == 5 || number == 10) {
            int middle = values[r][c] + values[r][c + 1] + values[r + 1][c + 1] + values[r + 1][c];
            if (middle >= 4.0 * level) {
                return CASES[15 - number];
            }
        }
        return CASES[number];
    }

    /**
     * Where the contour crosses an edge of cell (r, c), interpolated between the edge's two corners. Corner (i, j) of
     * the grid is at x = j, y = rows - i, so the picture is the right way up.
     */
    static double[] crossing(int[][] values, int rows, int r, int c, int edge, double level) {
        int[] ends = switch (edge) {
            case TOP -> new int[] {r, c, r, c + 1};
            case RIGHT -> new int[] {r, c + 1, r + 1, c + 1};
            case BOTTOM -> new int[] {r + 1, c, r + 1, c + 1};
            default -> new int[] {r, c, r + 1, c};
        };
        int r1 = ends[0];
        int c1 = ends[1];
        int r2 = ends[2];
        int c2 = ends[3];
        int a = values[r1][c1];
        int b = values[r2][c2];
        double t = (level - a) / (b - a);
        return new double[] {c1 + t * (c2 - c1), (rows - r1) + t * ((rows - r2) - (rows - r1))};
    }

    /** Visit every cell, record its case and draw its pieces of contour. Returns the number of pieces. */
    static int marchingSquares(TracedPlane plane, TracedGrid cases, Tracer t, int[][] values, double level) {
        int rows = values.length - 1;
        int cols = values[0].length - 1;
        int pieces = 0;
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                plane.path("cell", List.of(new double[] {c, rows - r}, new double[] {c + 1, rows - r},
                        new double[] {c + 1, rows - r - 1}, new double[] {c, rows - r - 1}), true, "active");
                int number = caseNumber(values, r, c, level);
                cases.set(r, c, number);
                for (int[] pair : segments(values, r, c, number, level)) {
                    pieces++;
                    plane.path("piece " + pieces, List.of(crossing(values, rows, r, c, pair[0], level),
                            crossing(values, rows, r, c, pair[1], level)), false, "path");
                }
            }
        }
        plane.path("cell", List.of(), false, null);
        t.set("pieces", pieces);
        return pieces;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Inside (at or above the level)");
        t.legend("active", "Cell being cased");
        t.legend("path", "Contour");
        List<Json> grid = input.get("values").asList();
        int[][] values = new int[grid.size()][];
        for (int i = 0; i < grid.size(); i++) {
            values[i] = grid.get(i).asIntArray();
        }
        double level = input.get("level").asDouble();
        int rows = values.length - 1;
        int cols = values[0].length - 1;
        TracedPlane plane = t.plane("field", Json.parse("{\"x_min\": 0, \"x_max\": " + cols + ", \"y_min\": 0, \"y_max\": "
                + rows + "}"));
        plane.setField(cols + 1, rows + 1, (x, y) -> values[rows - (int) y][(int) x], false);
        List<Integer> inside = new ArrayList<>();
        for (int i = 0; i <= rows; i++) {
            for (int j = 0; j <= cols; j++) {
                int point = plane.add(j, rows - i, String.valueOf(values[i][j]), "dot");
                if (values[i][j] >= level) {
                    inside.add(point);
                }
            }
        }
        plane.markAll(inside, "done");
        String row = "\"" + ".".repeat(cols) + "\"";
        TracedGrid cases = t.grid("cases",
                Json.parse("{\"cells\": [" + String.join(", ", Collections.nCopies(rows, row)) + "]}"));
        t.set("level", level);
        marchingSquares(plane, cases, t, values, level);
    }
}
