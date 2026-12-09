// Abelian sandpile: drop grains one at a time; a cell holding four or more topples, one grain to each neighbour.
//
// A toppling can push neighbours to four in turn, so one grain may set off an avalanche. Grains
// pushed over the edge of the grid are lost, which is why every avalanche ends. The pile it settles
// into does not depend on the order in which unstable cells topple: that is what "abelian" means.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class AbelianSandpile {
    private AbelianSandpile() {}

    private static final String[] SHADES = {"idle", "tree", "done", "frontier"}; // 0, 1, 2 and 3 grains; four or more is unstable
    private static final int[][] STEPS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

    private static String shade(int height) {
        return height < 4 ? SHADES[height] : "path";
    }

    /** Write a cell's new height, coloured by how many grains it holds. */
    private static void place(TracedGrid pile, int r, int c, int height) {
        pile.set(r, c, height);
        pile.mark(r, c, shade(height));
    }

    /** Drop one grain on (r, c) and topple until no cell holds four. Returns the topplings and the grains lost. */
    static int[] addGrain(TracedGrid pile, TracedQueue unstable, int r, int c) {
        int height = pile.value(r, c) + 1;
        place(pile, r, c, height);
        if (height == 4) {
            unstable.push(pile.cell(r, c));
        }
        int topplings = 0;
        int lost = 0;
        while (!unstable.isEmpty()) {
            int cell = unstable.pop();
            r = pile.row(cell);
            c = pile.col(cell);
            height = pile.value(r, c) - 4;
            place(pile, r, c, height);
            topplings++;
            for (int[] step : STEPS) {
                int nr = r + step[0];
                int nc = c + step[1];
                if (nr < 0 || nr >= pile.rows() || nc < 0 || nc >= pile.cols()) {
                    lost++; // over the edge: this grain leaves the pile
                    continue;
                }
                int grown = pile.value(nr, nc) + 1;
                place(pile, nr, nc, grown);
                if (grown == 4) {
                    unstable.push(pile.cell(nr, nc));
                }
            }
            if (height >= 4) {
                unstable.push(cell); // it still holds four or more: it topples again later
            }
        }
        return new int[] {topplings, lost};
    }

    private static int[][] heights(TracedGrid pile) {
        int[][] out = new int[pile.rows()][pile.cols()];
        for (int r = 0; r < pile.rows(); r++) {
            for (int c = 0; c < pile.cols(); c++) {
                out[r][c] = pile.value(r, c);
            }
        }
        return out;
    }

    /**
     * Drop {@code grains} grains, at the centre or, given a Prng, on random cells. Returns the grains lost.
     *
     * <p>The first {@code detailed} grains are shown toppling by toppling. After that the pile is shown
     * every {@code showEvery} grains: only the cells that changed are redrawn.
     */
    static int sandpile(TracedGrid pile, TracedQueue unstable, TracedPlot chart, Tracer t, int grains, Prng prng,
            int detailed, int showEvery) {
        for (int r = 0; r < pile.rows(); r++) {
            for (int c = 0; c < pile.cols(); c++) {
                if (pile.value(r, c) > 0) {
                    pile.mark(r, c, shade(pile.value(r, c)));
                }
            }
        }
        int[][] shown = new int[0][0]; // what the picture shows while recording is paused
        List<int[]> avalanches = new ArrayList<>(); // (grain, topplings), charted when the pile is next shown
        int lost = 0;
        for (int grain = 1; grain <= grains; grain++) {
            if (grain == detailed + 1) {
                t.note("Skipping ahead: from here on the pile is shown every " + showEvery + " grains.");
                shown = heights(pile);
                t.pause();
            }
            int r = pile.rows() / 2;
            int c = pile.cols() / 2;
            if (prng != null) {
                r = prng.nextInt(pile.rows());
                c = prng.nextInt(pile.cols());
            }
            int[] result = addGrain(pile, unstable, r, c);
            int topplings = result[0];
            lost += result[1];
            if (topplings > 0) {
                avalanches.add(new int[] {grain, topplings});
            }
            if (grain > detailed) {
                if (grain % showEvery != 0 && grain != grains) {
                    continue;
                }
                t.resume();
                for (int rr = 0; rr < pile.rows(); rr++) {
                    for (int cc = 0; cc < pile.cols(); cc++) {
                        if (pile.value(rr, cc) != shown[rr][cc]) {
                            place(pile, rr, cc, pile.value(rr, cc));
                        }
                    }
                }
                shown = heights(pile);
            }
            for (int[] avalanche : avalanches) {
                chart.add("topplings", avalanche[0], avalanche[1]);
            }
            avalanches.clear();
            t.set("grains dropped", grain);
            t.set("topplings", topplings);
            t.set("grains lost", lost);
            if (grain > detailed) {
                t.pause();
            }
        }
        t.resume();
        return lost;
    }

    public static void run(Json input, Tracer t) {
        t.legend("tree", "1 grain");
        t.legend("done", "2 grains");
        t.legend("frontier", "3 grains");
        t.legend("path", "Unstable: 4 or more");
        int n = input.get("size").asInt();
        Prng prng = input.has("seed") ? new Prng(input.get("seed").asLong()) : null;
        boolean randomStart = input.has("start") && input.get("start").asString().equals("random");
        List<String> rows = new ArrayList<>();
        for (int r = 0; r < n; r++) {
            List<String> row = new ArrayList<>();
            for (int c = 0; c < n; c++) {
                row.add(String.valueOf(randomStart ? prng.nextInt(4) : 0));
            }
            rows.add("[" + String.join(", ", row) + "]");
        }
        TracedGrid pile = t.grid("pile", Json.parse("{\"values\": [" + String.join(", ", rows) + "]}"));
        TracedQueue unstable = t.queue("unstable", "pile");
        TracedPlot chart = t.plot("avalanches", List.of("topplings"), "grain", "topplings");
        boolean randomDrops = input.get("drop").asString().equals("random");
        sandpile(pile, unstable, chart, t, input.get("grains").asInt(), randomDrops ? prng : null,
                input.get("detailed").asInt(), input.get("show_every").asInt());
    }
}
