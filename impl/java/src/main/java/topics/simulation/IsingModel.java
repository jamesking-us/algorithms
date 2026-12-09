// The Ising model: a lattice of spins, up or down, that prefer to agree with their neighbours, shaken by heat.
//
// Each spin s is +1 or -1 and the energy is E = -(sum of s_i * s_j over neighbouring pairs), so agreeing
// neighbours lower it. The lattice wraps round at the edges. The Metropolis algorithm samples the states a magnet
// at temperature T visits: pick a random spin and work out the change dE that flipping it would make. Flip it if
// dE <= 0; otherwise flip it only with probability exp(-dE / T). Cold lattices settle into large domains that all
// point one way; hot ones stay a random mess. One sweep is as many attempts as there are spins.
package topics.simulation;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.Collections;
import java.util.List;

public final class IsingModel {
    private IsingModel() {}

    /** The mark of a spin: up or down. */
    static String state(int spin) {
        return spin == 1 ? "frontier" : "visited";
    }

    /** The sum of the four neighbouring spins; the lattice wraps round at the edges. */
    static int neighbourSum(int[][] spins, int r, int c) {
        int n = spins.length;
        return spins[(r + n - 1) % n][c] + spins[r][(c + 1) % n] + spins[(r + 1) % n][c] + spins[r][(c + n - 1) % n];
    }

    /** -(sum of s_i * s_j over neighbouring pairs), each pair counted once: to the right and below. */
    static int energy(int[][] spins) {
        int n = spins.length;
        int total = 0;
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                total -= spins[r][c] * (spins[r][(c + 1) % n] + spins[(r + 1) % n][c]);
            }
        }
        return total;
    }

    /** One Metropolis step. Returns {r, c, delta, flipped (1) or not (0)}. */
    static int[] attempt(int[][] spins, double temperature, Prng prng) {
        int n = spins.length;
        int r = prng.nextInt(n);
        int c = prng.nextInt(n);
        int delta = 2 * spins[r][c] * neighbourSum(spins, r, c);
        boolean flip = delta <= 0 || prng.nextDouble() < Fmath.exp(-delta / temperature);
        if (flip) {
            spins[r][c] = -spins[r][c];
        }
        return new int[] {r, c, delta, flip ? 1 : 0};
    }

    /**
     * Run {@code sweeps} sweeps. The first {@code detailed} attempts are shown one by one; after that the lattice is
     * redrawn once at the end of every sweep.
     */
    static void metropolis(TracedGrid lattice, TracedPlot chart, Tracer t, int[][] spins, double temperature,
                           int sweeps, int detailed, Prng prng) {
        int n = spins.length;
        int e = energy(spins);
        int m = 0;
        int[][] shown = new int[n][]; // the lattice as last drawn
        for (int r = 0; r < n; r++) {
            shown[r] = spins[r].clone();
            for (int spin : spins[r]) {
                m += spin;
            }
        }
        t.set("energy", e);
        t.set("magnetisation", m);
        chart.add("energy", 0, (double) e / (n * n));
        chart.add("magnetisation", 0, (double) m / (n * n));
        for (int sweep = 1; sweep <= sweeps; sweep++) {
            for (int k = 0; k < n * n; k++) {
                int step = (sweep - 1) * n * n + k;
                if (step == detailed) {
                    t.note("From here on the lattice is redrawn once per sweep of " + n * n + " attempts.");
                }
                if (step >= detailed) {
                    t.pause();
                }
                int[] tried = attempt(spins, temperature, prng);
                int r = tried[0];
                int c = tried[1];
                lattice.mark(r, c, "active");
                if (tried[3] == 1) {
                    e += tried[2];
                    m += 2 * spins[r][c];
                    t.set("energy", e);
                }
                lattice.mark(r, c, state(spins[r][c]));
                if (step < detailed) {
                    shown[r][c] = spins[r][c];
                }
            }
            t.resume();
            for (int r = 0; r < n; r++) {
                for (int c = 0; c < n; c++) {
                    if (shown[r][c] != spins[r][c]) {
                        shown[r][c] = spins[r][c];
                        lattice.mark(r, c, state(spins[r][c]));
                    }
                }
            }
            t.set("sweep", sweep);
            t.set("energy", e);
            t.set("magnetisation", m);
            chart.add("energy", sweep, (double) e / (n * n));
            chart.add("magnetisation", sweep, (double) m / (n * n));
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Spin up");
        t.legend("visited", "Spin down");
        t.legend("active", "Trying to flip");
        int n = input.get("size").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        boolean random = input.get("start").asString().equals("random");
        int[][] spins = new int[n][n];
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                spins[r][c] = random ? 1 - 2 * prng.nextInt(2) : 1;
            }
        }
        String row = "\"" + ".".repeat(n) + "\"";
        TracedGrid lattice = t.grid("lattice",
                Json.parse("{\"cells\": [" + String.join(", ", Collections.nCopies(n, row)) + "]}"));
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                lattice.mark(r, c, state(spins[r][c]));
            }
        }
        TracedPlot chart = t.plot("measurements", List.of("energy", "magnetisation"), "sweep", "per spin");
        double temperature = input.get("temperature").asDouble();
        t.set("T", temperature);
        metropolis(lattice, chart, t, spins, temperature, input.get("sweeps").asInt(), input.get("detailed").asInt(),
                prng);
    }
}
