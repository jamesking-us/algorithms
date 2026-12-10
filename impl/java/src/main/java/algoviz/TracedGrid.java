package algoviz;

import java.util.ArrayList;
import java.util.Iterator;
import java.util.List;

/** A rectangle of integer cells, used as a map with walls or as a table. */
public final class TracedGrid {
    private static final int[][] STEPS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
    private final Tracer t;
    private final String id;
    private final boolean labelledRows;
    private int rows;
    private final int cols;
    private boolean[][] wall;
    private int[][] v;
    private double[][] real;

    TracedGrid(Tracer t, String id, Json spec) {
        this.t = t;
        this.id = id;
        Json cells = spec.get("cells");
        Json values = spec.get("values");
        labelledRows = !spec.get("row_labels").isNull();
        if (!cells.isNull()) {
            rows = cells.size();
            cols = cells.get(0).asString().length();
        } else if (!values.isNull()) {
            rows = values.size();
            cols = values.get(0).size();
        } else {
            rows = spec.get("row_labels").size();
            cols = spec.get("col_labels").size();
        }
        wall = new boolean[rows][cols];
        v = new int[rows][cols];
        real = new double[rows][cols];
        List<Object> walls = new ArrayList<>();
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (!cells.isNull() && cells.get(r).asString().charAt(c) == '#') {
                    wall[r][c] = true;
                    walls.add(List.of(r, c));
                }
                if (!values.isNull() && !values.get(r).get(c).isNull()) {
                    v[r][c] = values.get(r).get(c).asInt();
                    real[r][c] = values.get(r).get(c).asDouble();
                }
            }
        }
        t.emit("grid.new", "id", id, "rows", rows, "cols", cols, "walls", walls, "values", values,
                "row_labels", spec.get("row_labels"), "col_labels", spec.get("col_labels"));
    }

    TracedGrid(Tracer t, String id, List<String> rowLabels, List<String> colLabels) {
        this.t = t;
        this.id = id;
        labelledRows = true;
        rows = rowLabels.size();
        cols = colLabels.size();
        wall = new boolean[rows][cols];
        v = new int[rows][cols];
        real = new double[rows][cols];
        t.emit("grid.new", "id", id, "rows", rows, "cols", cols, "walls", List.of(), "values", null,
                "row_labels", rowLabels, "col_labels", colLabels);
    }

    public int rows() {
        return rows;
    }

    public int cols() {
        return cols;
    }

    /** Add an empty row at the bottom of a table without row labels and return its index. A table can start with no rows. */
    public int addRow() {
        return grow(null);
    }

    /** Add an empty row with this label at the bottom of a table made with row labels. */
    public int addRow(String label) {
        return grow(label);
    }

    private int grow(String label) {
        if ((label != null) != labelledRows) {
            throw new IllegalStateException("a new row needs a label exactly when the table has row labels");
        }
        wall = java.util.Arrays.copyOf(wall, rows + 1);
        wall[rows] = new boolean[cols];
        v = java.util.Arrays.copyOf(v, rows + 1);
        v[rows] = new int[cols];
        real = java.util.Arrays.copyOf(real, rows + 1);
        real[rows] = new double[cols];
        rows++;
        t.emit("grid.add_row", "id", id, "label", label);
        return rows - 1;
    }

    /** The number of cells. */
    public int size() {
        return rows * cols;
    }

    /** The single number that names cell (r, c). */
    public int cell(int r, int c) {
        return r * cols + c;
    }

    public int row(int cell) {
        return cell / cols;
    }

    public int col(int cell) {
        return cell % cols;
    }

    public boolean isWall(int r, int c) {
        return wall[r][c];
    }

    /** The open cells above, right of, below and left of the cell, recording each. */
    public Iterable<Integer> neighbors(int cell) {
        List<Integer> open = new ArrayList<>();
        for (int[] step : STEPS) {
            int r = row(cell) + step[0];
            int c = col(cell) + step[1];
            if (r >= 0 && r < rows && c >= 0 && c < cols && !wall[r][c]) {
                open.add(cell(r, c));
            }
        }
        return () -> new Iterator<>() {
            private int index;

            @Override
            public boolean hasNext() {
                return index < open.size();
            }

            @Override
            public Integer next() {
                int next = open.get(index++);
                t.emit("grid.inspect", "id", id, "r", row(next), "c", col(next));
                return next;
            }
        };
    }

    public int get(int r, int c) {
        t.emit("grid.get", "id", id, "r", r, "c", c);
        return v[r][c];
    }

    /** The cell's value, untraced. */
    public int value(int r, int c) {
        return v[r][c];
    }

    public void set(int r, int c, int value) {
        v[r][c] = value;
        real[r][c] = value;
        t.emit("grid.set", "id", id, "r", r, "c", c, "value", value);
    }

    /** Show the cell empty again. Its value reads as 0. */
    public void clear(int r, int c) {
        v[r][c] = 0;
        real[r][c] = 0;
        t.emit("grid.set", "id", id, "r", r, "c", c, "value", null);
    }

    /** Read a cell that holds a real number. */
    public double getReal(int r, int c) {
        t.emit("grid.get", "id", id, "r", r, "c", c);
        return real[r][c];
    }

    /** The cell's real value, untraced. */
    public double realValue(int r, int c) {
        return real[r][c];
    }

    /** Write a real number into a cell. */
    /** Show a short text in a cell, such as "∞", "T" or an arrow. Its value reads as 0. */
    public void setText(int r, int c, String text) {
        v[r][c] = 0;
        real[r][c] = 0;
        t.emit("grid.text", "id", id, "r", r, "c", c, "text", text);
    }

    public void setReal(int r, int c, double value) {
        real[r][c] = value;
        v[r][c] = (int) value;
        t.emit("grid.set", "id", id, "r", r, "c", c, "value", value);
    }

    public void mark(int r, int c, String state) {
        t.emit("grid.mark", "id", id, "r", r, "c", c, "state", state);
    }

    public void setCell(int cell, int value) {
        set(row(cell), col(cell), value);
    }

    public void markCell(int cell, String state) {
        mark(row(cell), col(cell), state);
    }
}
