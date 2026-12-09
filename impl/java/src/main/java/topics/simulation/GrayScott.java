// The Gray-Scott model: two chemicals that react and diffuse, and spots or stripes that appear by themselves.
//
// Every cell of a grid holds amounts u and v of two chemicals. U is fed in at rate F; the reaction U + 2V -> 3V
// turns U into V at rate u * v * v; V is removed at rate F + k. Both spread to the neighbouring cells, U twice as
// fast as V. With dt = 1, each step computes, from the old grid,
//
//     u' = u + (Du * laplacian(u) - u * v * v + F * (1 - u))
//     v' = v + (Dv * laplacian(v) + u * v * v - (F + k) * v)
//
// where the laplacian is the weighted sum of the eight cells around (0.2 for each side, 0.05 for each corner)
// minus the cell itself. The grid wraps round at the edges. Small changes to F and k give spots that divide, worms,
// or nothing at all.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.Arrays;
import java.util.List;

public final class GrayScott {
    private GrayScott() {}

    static final double SIDE = 0.2;
    static final double CORNER = 0.05;
    static final double DEAD = 0.01; // below this everywhere, v has died out

    /** How much more of a chemical the cells around (r, c) hold than (r, c) itself, weighted. */
    static double laplacian(double[][] a, int r, int c) {
        int n = a.length;
        int up = (r + n - 1) % n;
        int down = (r + 1) % n;
        int left = (c + n - 1) % n;
        int right = (c + 1) % n;
        double sides = a[up][c] + a[r][right] + a[down][c] + a[r][left];
        double corners = a[up][left] + a[up][right] + a[down][right] + a[down][left];
        return SIDE * sides + CORNER * corners - a[r][c];
    }

    /** One time step for every cell at once. Returns the new u and v. */
    static double[][][] step(double[][] u, double[][] v, double feed, double kill, double du, double dv) {
        int n = u.length;
        double[][] newU = new double[n][n];
        double[][] newV = new double[n][n];
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                double a = u[r][c];
                double b = v[r][c];
                double reaction = a * b * b;
                newU[r][c] = a + (du * laplacian(u, r, c) - reaction + feed * (1.0 - a));
                newV[r][c] = b + (dv * laplacian(v, r, c) + reaction - (feed + kill) * b);
            }
        }
        return new double[][][] {newU, newV};
    }

    /** The sum over all cells, in reading order. */
    static double total(double[][] a) {
        double s = 0.0;
        for (double[] row : a) {
            for (double x : row) {
                s += x;
            }
        }
        return s;
    }

    /** The largest value in any cell. */
    static double largest(double[][] a) {
        double m = a[0][0];
        for (double[] row : a) {
            for (double x : row) {
                if (x > m) {
                    m = x;
                }
            }
        }
        return m;
    }

    /** Colour the plane with v (row 0 of the grid along the top) and chart its average. */
    static void show(TracedPlane plane, TracedPlot chart, Tracer t, double[][] v, int steps) {
        int n = v.length;
        t.set("step", steps);
        plane.setField(n, n, (x, y) -> v[n - 1 - (int) y][(int) x], false);
        chart.add("average v", steps, total(v) / (n * n));
    }

    /** Run {@code steps} steps, showing the grid every {@code showEvery} of them, and stop early if v dies out. Returns v. */
    static double[][] simulate(TracedPlane plane, TracedPlot chart, Tracer t, double[][] u, double[][] v,
                               double feed, double kill, double du, double dv, int steps, int showEvery) {
        show(plane, chart, t, v, 0);
        for (int s = 1; s <= steps; s++) {
            double[][][] next = step(u, v, feed, kill, du, dv);
            u = next[0];
            v = next[1];
            if (s % showEvery == 0 || s == steps) {
                show(plane, chart, t, v, s);
                if (largest(v) < DEAD) {
                    t.note("v is below 0.01 in every cell: the reaction has died out, and the grid will end up uniform.");
                    break;
                }
            }
        }
        return v;
    }

    public static void run(Json input, Tracer t) {
        int n = input.get("size").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        double[][] u = new double[n][n];
        double[][] v = new double[n][n];
        for (double[] row : u) {
            Arrays.fill(row, 1.0);
        }
        int drops = input.get("drops").asInt();
        for (int d = 0; d < drops; d++) {
            int top = prng.nextInt(n);
            int left = prng.nextInt(n);
            for (int r = top; r < top + 3; r++) {
                for (int c = left; c < left + 3; c++) {
                    u[r % n][c % n] = 0.5;
                    v[r % n][c % n] = 0.5;
                }
            }
        }
        TracedPlane plane = t.plane("v", Json.parse("{\"x_min\": 0, \"x_max\": " + (n - 1) + ", \"y_min\": 0, \"y_max\": "
                + (n - 1) + "}"));
        TracedPlot chart = t.plot("reaction", List.of("average v"), "step", "v");
        double feed = input.get("feed").asDouble();
        double kill = input.get("kill").asDouble();
        t.set("F", feed);
        t.set("k", kill);
        simulate(plane, chart, t, u, v, feed, kill, input.get("du").asDouble(), input.get("dv").asDouble(),
                input.get("steps").asInt(), input.get("show_every").asInt());
    }
}
