// Schelling's segregation model: mild preferences of individuals add up to a sharply divided town.
//
// Agents of two groups live on a grid with some empty cells. An agent is content if at least a given share of its
// occupied neighbours (the up to eight cells around it) belong to its own group, and an agent with no neighbours is
// content. In every round each agent that is not content moves to an empty cell chosen at random. Rounds go on until
// everyone is content or the rounds run out. Even agents who would happily be in a minority end up in large
// single-group neighbourhoods.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class SchellingSegregation {
    private SchellingSegregation() {}

    static final int EMPTY = 0;
    private static final int[][] AROUND = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};

    /** The mark of each group. */
    static String state(int group) {
        return group == 1 ? "visited" : "active";
    }

    /** {same, occupied}: how many of the occupied cells around (r, c) hold the same group, and how many are occupied. */
    static int[] neighbours(int[][] town, int r, int c) {
        int n = town.length;
        int same = 0;
        int occupied = 0;
        for (int[] step : AROUND) {
            int nr = r + step[0];
            int nc = c + step[1];
            if (nr >= 0 && nr < n && nc >= 0 && nc < n && town[nr][nc] != EMPTY) {
                occupied++;
                if (town[nr][nc] == town[r][c]) {
                    same++;
                }
            }
        }
        return new int[] {same, occupied};
    }

    /** At least {@code similar} percent of the agent's neighbours are like it (in whole numbers: no rounding). */
    static boolean content(int[][] town, int r, int c, int similar) {
        int[] counts = neighbours(town, r, c);
        return counts[0] * 100 >= similar * counts[1];
    }

    /** The percentage of all agents' neighbours that belong to the agent's own group. */
    static double similarity(int[][] town) {
        int n = town.length;
        int sameTotal = 0;
        int occupiedTotal = 0;
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                if (town[r][c] != EMPTY) {
                    int[] counts = neighbours(town, r, c);
                    sameTotal += counts[0];
                    occupiedTotal += counts[1];
                }
            }
        }
        return occupiedTotal > 0 ? 100.0 * sameTotal / occupiedTotal : 100.0;
    }

    /**
     * Visit the agents in reading order, as they stood when the round began; move each one that is not content to a
     * random empty cell. Returns the number of moves.
     */
    static int oneRound(TracedGrid grid, int[][] town, int similar, Prng prng) {
        int n = town.length;
        List<int[]> agents = new ArrayList<>();
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                if (town[r][c] != EMPTY) {
                    agents.add(new int[] {r, c});
                }
            }
        }
        int moves = 0;
        for (int[] agent : agents) {
            int r = agent[0];
            int c = agent[1];
            if (content(town, r, c, similar)) {
                continue;
            }
            List<int[]> empties = new ArrayList<>();
            for (int er = 0; er < n; er++) {
                for (int ec = 0; ec < n; ec++) {
                    if (town[er][ec] == EMPTY) {
                        empties.add(new int[] {er, ec});
                    }
                }
            }
            int[] to = empties.get(prng.nextInt(empties.size()));
            int group = town[r][c];
            grid.mark(r, c, "target");
            town[to[0]][to[1]] = group;
            town[r][c] = EMPTY;
            grid.mark(r, c, "idle");
            grid.mark(to[0], to[1], state(group));
            moves++;
        }
        return moves;
    }

    /** Run rounds until nobody moves or {@code rounds} have passed. Returns the number of rounds that had moves. */
    static int schelling(TracedGrid grid, TracedPlot chart, Tracer t, int[][] town, int similar, int rounds,
                         Prng prng) {
        int agents = 0;
        for (int[] row : town) {
            for (int cell : row) {
                if (cell != EMPTY) {
                    agents++;
                }
            }
        }
        chart.add("similar neighbours", 0, similarity(town));
        for (int number = 1; number <= rounds; number++) {
            t.set("round", number);
            int moves = oneRound(grid, town, similar, prng);
            chart.add("similar neighbours", number, similarity(town));
            chart.add("agents moving", number, agents > 0 ? 100.0 * moves / agents : 0.0);
            if (moves == 0) {
                t.note("Every agent is content: nobody moves any more.");
                return number - 1;
            }
        }
        return rounds;
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Blue group");
        t.legend("active", "Orange group");
        t.legend("target", "Not content: moving");
        int n = input.get("size").asInt();
        int blue = input.get("blue").asInt();
        int orange = input.get("orange").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        List<Integer> cells = new ArrayList<>();
        cells.addAll(Collections.nCopies(blue, 1));
        cells.addAll(Collections.nCopies(orange, 2));
        cells.addAll(Collections.nCopies(n * n - blue - orange, EMPTY));
        prng.shuffle(cells);
        int[][] town = new int[n][n];
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                town[r][c] = cells.get(r * n + c);
            }
        }
        String row = "\"" + ".".repeat(n) + "\"";
        TracedGrid grid = t.grid("town",
                Json.parse("{\"cells\": [" + String.join(", ", Collections.nCopies(n, row)) + "]}"));
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                if (town[r][c] != EMPTY) {
                    grid.mark(r, c, state(town[r][c]));
                }
            }
        }
        TracedPlot chart = t.plot("segregation", List.of("similar neighbours", "agents moving"), "round", "percent");
        int similar = input.get("similar").asInt();
        t.set("wants alike (%)", similar);
        schelling(grid, chart, t, town, similar, input.get("rounds").asInt(), prng);
    }
}
