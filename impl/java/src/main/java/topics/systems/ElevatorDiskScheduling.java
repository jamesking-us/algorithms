// Disk scheduling: the head of a disk serves a queue of cylinder requests. FCFS takes them in the
// order they came, SSTF always the nearest, SCAN sweeps to the end of the disk and back like an
// elevator, and C-SCAN sweeps one way only, jumping back to the start for the next sweep.
package topics.systems;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ElevatorDiskScheduling {
    private ElevatorDiskScheduling() {}

    public static final List<String> POLICIES = List.of("FCFS", "SSTF", "SCAN", "C-SCAN");
    private static final int UP = 1;
    private static final int DOWN = -1;
    private static final int EITHER = 0;

    /**
     * The waiting request closest to the head, looking only up, only down or either way.
     * Ties go to the request that came first. -1 if there is none.
     */
    private static int nearest(TracedArray queue, boolean[] served, int head, int direction) {
        int best = -1;
        int bestDistance = 0;
        for (int i = 0; i < queue.size(); i++) {
            if (served[i]) {
                continue;
            }
            int cylinder = queue.get(i);
            if ((direction == UP && cylinder < head) || (direction == DOWN && cylinder > head)) {
                continue;
            }
            int distance = Math.abs(cylinder - head);
            if (best < 0 || distance < bestDistance) {
                best = i;
                bestDistance = distance;
            }
        }
        return best;
    }

    /**
     * Serve every request under one policy, plotting the head's cylinder against the distance it
     * has travelled. Return the total seek distance.
     */
    private static int serve(String policy, TracedArray queue, int cylinders, int start, int direction, TracedPlot chart,
            Tracer t) {
        int n = queue.size();
        boolean[] served = new boolean[n];
        int head = start;
        int moved = 0;
        chart.add(policy, moved, head);
        int left = n;
        int fcfsNext = 0;
        while (left > 0) {
            int k;
            if (policy.equals("FCFS")) {
                k = fcfsNext;
                queue.get(k);
                fcfsNext++;
            } else if (policy.equals("SSTF")) {
                k = nearest(queue, served, head, EITHER);
            } else {
                k = nearest(queue, served, head, direction);
            }
            if (k < 0) {
                // Nothing is left ahead: run on to the edge of the disk.
                int edge = direction == UP ? cylinders - 1 : 0;
                moved += Math.abs(edge - head);
                head = edge;
                chart.add(policy, moved, head);
                if (policy.equals("SCAN")) {
                    t.note("SCAN: no request left ahead, so the head runs on to cylinder " + edge + " and turns round");
                    direction = -direction;
                } else {
                    int other = direction == UP ? 0 : cylinders - 1;
                    t.note("C-SCAN: the head runs on to cylinder " + edge + " and returns to cylinder " + other
                            + " without serving");
                    moved += Math.abs(other - head);
                    head = other;
                    chart.add(policy, moved, head);
                }
                continue;
            }
            int cylinder = queue.peek(k);
            moved += Math.abs(cylinder - head);
            head = cylinder;
            served[k] = true;
            left--;
            queue.mark(k, "done");
            chart.add(policy, moved, head);
        }
        t.set(policy + " seek", moved);
        return moved;
    }

    /** Run the four policies on the same queue. Return each one's total seek distance. */
    public static List<Integer> compare(int[] requests, int cylinders, int start, int direction, Tracer t) {
        TracedArray queue = t.array("requests", requests);
        TracedPlot chart = t.plot("head", POLICIES, "distance travelled", "cylinder");
        List<String> explanations = List.of(
                "First come, first served: the requests in the order they came",
                "Shortest seek time first: always the nearest request, in either direction",
                "SCAN: keep moving one way, serving what is passed, to the end of the disk; then turn",
                "C-SCAN: serve in one direction only; from the end, return to the other end without serving");
        List<Integer> seeks = new ArrayList<>();
        for (int p = 0; p < POLICIES.size(); p++) {
            if (p > 0) {
                for (int i = 0; i < queue.size(); i++) {
                    queue.mark(i, "idle"); // every request waits again
                }
            }
            t.note(explanations.get(p));
            seeks.add(serve(POLICIES.get(p), queue, cylinders, start, direction, chart, t));
        }
        return seeks;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Served");
        int direction = input.get("direction").asString().equals("up") ? UP : DOWN;
        compare(input.get("requests").asIntArray(), input.get("cylinders").asInt(), input.get("head").asInt(), direction, t);
    }
}
