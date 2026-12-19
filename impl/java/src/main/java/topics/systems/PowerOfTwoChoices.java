// The power of two choices: balls (requests) are placed in bins (servers) one at a time. Placing each
// ball in a random bin leaves some bins far fuller than average. Looking at two random bins and taking
// the less loaded one brings the fullest bin down to near the average, almost as well as always taking
// the least loaded bin of all, which needs to know every load. When the loads a dispatcher sees are
// stale, refreshed only every few balls, "least loaded" sends a whole batch to the same bin, while two
// random choices spread it.
package topics.systems;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PowerOfTwoChoices {
    private static final List<String> STRATEGIES = List.of("random", "two choices", "least loaded");

    /** The bin with the smallest load; the first such bin on a tie. */
    static int least(int[] loads) {
        int best = 0;
        for (int b = 1; b < loads.length; b++) {
            if (loads[b] < loads[best]) {
                best = b;
            }
        }
        return best;
    }

    public static void run(Json input, Tracer t) {
        int bins = input.get("bins").asInt();
        int balls = input.get("balls").asInt();
        int stale = input.get("stale").asInt(); // loads are refreshed every `stale` balls; 1 is fresh
        Prng prng = new Prng(input.get("seed").asLong());
        t.legend("target", "Fullest bin");
        List<String> labels = new ArrayList<>();
        for (int b = 0; b < bins; b++) {
            labels.add(Integer.toString(b));
        }
        int count = STRATEGIES.size();
        TracedArray[] arrays = new TracedArray[count];
        for (int s = 0; s < count; s++) {
            arrays[s] = t.labelledArray(STRATEGIES.get(s), new int[bins], labels);
        }
        TracedPlot chart = t.plot("fullest bin", STRATEGIES, "balls placed", "balls in the fullest bin",
                new PlotOptions().steps(STRATEGIES.toArray(new String[0])));
        chart.reference("average at the end", (double) balls / bins);
        int[][] loads = new int[count][bins];
        int[][] seen = new int[count][bins]; // the loads as the dispatcher last saw them
        int[] fullest = {0, 0, 0};
        int[] top = {-1, -1, -1}; // a bin holding that many, marked
        for (String name : STRATEGIES) {
            chart.add(name, 0, 0);
        }
        for (int ball = 0; ball < balls; ball++) {
            if (ball % stale == 0) {
                if (ball == stale && stale > 1) {
                    t.note("The loads are refreshed. Until now least loaded sent every ball to bin " + least(seen[2])
                            + ": on loads up to " + stale + " balls old it looked the emptiest every time");
                }
                for (int s = 0; s < count; s++) {
                    seen[s] = loads[s].clone();
                }
            }
            int first = prng.nextInt(bins);
            int second = prng.nextInt(bins - 1);
            if (second >= first) {
                second++; // two different bins
            }
            arrays[1].pointer("first", first);
            arrays[1].pointer("second", second);
            int other = prng.nextInt(bins);
            int[] chosen = {other, seen[1][first] <= seen[1][second] ? first : second, least(seen[2])};
            for (int s = 0; s < count; s++) {
                int b = chosen[s];
                loads[s][b]++;
                arrays[s].set(b, loads[s][b]);
                if (loads[s][b] > fullest[s]) {
                    fullest[s] = loads[s][b];
                    chart.add(STRATEGIES.get(s), ball + 1, fullest[s]);
                    if (top[s] != b) {
                        if (top[s] >= 0) {
                            arrays[s].mark(top[s], "idle");
                        }
                        arrays[s].mark(b, "target");
                        top[s] = b;
                    }
                }
            }
        }
        arrays[1].pointer("first", -1);
        arrays[1].pointer("second", -1);
        for (int s = 0; s < count; s++) {
            chart.add(STRATEGIES.get(s), balls, fullest[s]);
        }
        t.note(balls + " balls in " + bins + " bins. Fullest bin: random " + fullest[0] + ", two choices "
                + fullest[1] + ", least loaded " + fullest[2]);
    }
}
