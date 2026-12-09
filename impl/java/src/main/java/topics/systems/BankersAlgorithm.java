// Banker's algorithm: grant a request for resources only if the state afterwards is safe, that
// is, if there is still an order in which every process can be given the rest of its maximum claim,
// finish, and hand back everything it holds. The safety check searches for that order.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BankersAlgorithm {
    private static final int AVAILABLE = 0; // rows of the "available" table
    private static final int WORK = 1;

    private final Tracer t;
    private final TracedGrid allocation;
    private final List<String> processes;
    private final int n;
    private final int m;
    private final TracedGrid need;
    private final TracedGrid available;
    private final TracedQueue sequence;
    private final boolean[][] marked; // need cells that carry a mark

    public BankersAlgorithm(Tracer t, TracedGrid allocation, TracedGrid maximum, int[] available,
            List<String> processes, List<String> resources) {
        this.t = t;
        this.allocation = allocation;
        this.processes = processes;
        this.n = allocation.rows();
        this.m = allocation.cols();
        this.need = t.table("need", processes, resources);
        this.available = t.table("available", List.of("available", "work"), resources);
        this.sequence = t.queue("safe sequence");
        this.marked = new boolean[n][m];
        for (int i = 0; i < n; i++) {
            for (int r = 0; r < m; r++) {
                int most = maximum.get(i, r);
                int held = allocation.get(i, r);
                need.set(i, r, most - held); // what process i may still ask for
            }
        }
        for (int r = 0; r < m; r++) {
            this.available.set(AVAILABLE, r, available[r]);
        }
    }

    public int resources() {
        return m;
    }

    /**
     * Look for an order in which every process can finish. Work starts as what is available;
     * a process whose need fits in it can finish, and then its allocation joins the work.
     */
    public boolean isSafe() {
        clearMarks();
        while (!sequence.isEmpty()) {
            sequence.pop();
        }
        for (int r = 0; r < m; r++) {
            available.set(WORK, r, available.value(AVAILABLE, r));
        }
        boolean[] finished = new boolean[n];
        int count = 0;
        boolean progress = true;
        while (progress) {
            progress = false;
            for (int i = 0; i < n; i++) {
                if (finished[i] || !fits(i)) {
                    continue;
                }
                for (int r = 0; r < m; r++) {
                    int work = available.value(WORK, r);
                    int held = allocation.get(i, r);
                    available.set(WORK, r, work + held); // P_i finishes and releases everything
                    mark(i, r, "done");
                }
                finished[i] = true;
                sequence.push(i);
                count++;
                progress = true;
            }
        }
        return count == n;
    }

    /** Does process i's remaining need fit in the work vector? */
    private boolean fits(int i) {
        for (int r = 0; r < m; r++) {
            int needed = need.get(i, r);
            int work = available.value(WORK, r);
            if (needed > work) {
                mark(i, r, "frontier"); // short of this resource, for now
                return false;
            }
        }
        return true;
    }

    /**
     * Process i asks for {@code amounts}. Grant it only if it stays within i's claim, is available
     * now, and leaves the system in a safe state.
     */
    public boolean request(int i, int[] amounts) {
        String name = processes.get(i);
        for (int r = 0; r < m; r++) {
            if (amounts[r] > need.value(i, r)) {
                t.note(name + " asks for more than its maximum claim: an error, refused");
                return false;
            }
        }
        for (int r = 0; r < m; r++) {
            if (amounts[r] > available.value(AVAILABLE, r)) {
                t.note("Not enough is available now: " + name + " must wait");
                return false;
            }
        }
        move(i, amounts, 1); // pretend to grant it
        if (isSafe()) {
            t.note("Still safe: " + name + "'s request is granted");
            return true;
        }
        t.note("No safe order would remain: " + name + " must wait, and the request is rolled back");
        move(i, amounts, -1);
        return false;
    }

    /** Hand {@code amounts} to process i (sign 1) or take them back (sign -1). */
    private void move(int i, int[] amounts, int sign) {
        for (int r = 0; r < m; r++) {
            int delta = sign * amounts[r];
            if (delta == 0) {
                continue;
            }
            available.set(AVAILABLE, r, available.value(AVAILABLE, r) - delta);
            allocation.set(i, r, allocation.value(i, r) + delta);
            need.set(i, r, need.value(i, r) - delta);
        }
    }

    private void mark(int i, int r, String state) {
        need.mark(i, r, state);
        marked[i][r] = true;
    }

    private void clearMarks() {
        for (int i = 0; i < n; i++) {
            for (int r = 0; r < m; r++) {
                if (marked[i][r]) {
                    need.mark(i, r, "idle");
                    marked[i][r] = false;
                }
            }
        }
    }

    private static List<String> labels(Json names) {
        List<String> out = new ArrayList<>();
        for (Json name : names.asList()) {
            out.add(name.asString());
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Can finish");
        t.legend("frontier", "Short");
        t.legend("target", "Granted");
        t.legend("rejected", "Refused");
        TracedGrid allocation = t.grid("allocation", input.get("allocation"));
        TracedGrid maximum = t.grid("max", input.get("max"));
        List<String> processes = labels(input.get("allocation").get("row_labels"));
        List<String> resources = labels(input.get("allocation").get("col_labels"));
        BankersAlgorithm banker = new BankersAlgorithm(t, allocation, maximum, input.get("available").asIntArray(),
                processes, resources);
        List<Json> requests = input.get("requests").asList();
        List<String> rows = new ArrayList<>();
        for (Json request : requests) {
            rows.add(processes.get(request.get(0).asInt()));
        }
        TracedGrid table = t.table("requests", rows, resources);
        for (int k = 0; k < requests.size(); k++) {
            int[] amounts = requests.get(k).get(1).asIntArray();
            for (int r = 0; r < banker.resources(); r++) {
                table.set(k, r, amounts[r]);
            }
        }

        if (banker.isSafe()) {
            t.note("The starting state is safe");
        } else {
            t.note("The starting state is not safe: no order lets every process finish");
        }
        for (int k = 0; k < requests.size(); k++) {
            int process = requests.get(k).get(0).asInt();
            int[] amounts = requests.get(k).get(1).asIntArray();
            for (int r = 0; r < banker.resources(); r++) {
                table.mark(k, r, "active");
            }
            boolean granted = banker.request(process, amounts);
            for (int r = 0; r < banker.resources(); r++) {
                table.mark(k, r, granted ? "target" : "rejected");
            }
        }
    }
}
