// Contract-net task allocation: a manager announces each task to every worker agent, the workers that
// can do it bid the time at which they would finish it, and the manager awards the task to the earliest
// bid. A worker that already holds as many tasks as it will take declines. The schedule is then compared
// with two allocations that use no bids: dealing the tasks round robin, and dealing them round robin
// while idle workers steal queued tasks from busy ones.
//
// No language model runs here: each worker's estimate is a scripted cost per unit of work, which may
// differ from what the work really costs it.
package topics.agents;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ContractNet {
    private ContractNet() {}

    private static final int MANAGER = 0; // node 0 of the graph; worker w is node w + 1

    /**
     * cost is ticks per unit of each kind of task, 0 where it lacks the skill; claims is what it believes those
     * costs are, and bids with.
     */
    public record Worker(String name, int[] cost, int[] claims) {
        boolean can(int kind) {
            return cost[kind] > 0;
        }
    }

    public record Task(int kind, int size) {}

    /** Each worker's tasks, and the number of messages sent. */
    private record Awards(List<List<Integer>> queues, int messages) {}

    /** When a worker believes it will finish its queue. */
    private static int promisedFinish(Worker worker, List<Task> tasks, List<Integer> queue) {
        int total = 0;
        for (int i : queue) {
            total += tasks.get(i).size() * worker.claims()[tasks.get(i).kind()];
        }
        return total;
    }

    private static List<List<Integer>> emptyQueues(int n) {
        List<List<Integer>> queues = new ArrayList<>();
        for (int w = 0; w < n; w++) {
            queues.add(new ArrayList<>());
        }
        return queues;
    }

    /** Deal the tasks in turn to the next worker that has the skill. Return each worker's queue. */
    public static List<List<Integer>> roundRobin(List<Worker> workers, List<Task> tasks) {
        List<List<Integer>> queues = emptyQueues(workers.size());
        int turn = 0;
        for (int i = 0; i < tasks.size(); i++) {
            while (!workers.get(turn % workers.size()).can(tasks.get(i).kind())) {
                turn++;
            }
            queues.get(turn % workers.size()).add(i);
            turn++;
        }
        return queues;
    }

    /** When each worker finishes its queue, at its real costs. */
    public static int[] finishTimes(List<Worker> workers, List<Task> tasks, List<List<Integer>> queues) {
        int[] out = new int[workers.size()];
        for (int w = 0; w < workers.size(); w++) {
            for (int i : queues.get(w)) {
                out[w] += tasks.get(i).size() * workers.get(w).cost()[tasks.get(i).kind()];
            }
        }
        return out;
    }

    private static int max(int[] values) {
        int best = values[0];
        for (int v : values) {
            best = Math.max(best, v);
        }
        return best;
    }

    /**
     * Deal round robin, then let a worker whose queue is empty take the last task from the longest queue it has
     * the skill for. Return when the last task finishes.
     */
    public static int workStealing(List<Worker> workers, List<Task> tasks) {
        List<List<Integer>> queues = roundRobin(workers, tasks);
        int n = workers.size();
        int[] freeAt = new int[n];
        boolean[] retired = new boolean[n];
        int active = n;
        while (active > 0) {
            int w = -1;
            for (int v = 0; v < n; v++) {
                if (!retired[v] && (w < 0 || freeAt[v] < freeAt[w])) {
                    w = v;
                }
            }
            int task;
            if (!queues.get(w).isEmpty()) {
                task = queues.get(w).remove(0);
            } else {
                int victim = -1;
                for (int v = 0; v < n; v++) {
                    List<Integer> queue = queues.get(v);
                    if (!queue.isEmpty() && workers.get(w).can(tasks.get(queue.get(queue.size() - 1)).kind())
                            && (victim < 0 || queue.size() > queues.get(victim).size())) {
                        victim = v;
                    }
                }
                if (victim < 0) {
                    retired[w] = true; // nothing left that it can do
                    active--;
                    continue;
                }
                List<Integer> queue = queues.get(victim);
                task = queue.remove(queue.size() - 1);
            }
            freeAt[w] += tasks.get(task).size() * workers.get(w).cost()[tasks.get(task).kind()];
        }
        return max(freeAt);
    }

    /** Announce every task in order and award it to the earliest bid. */
    private static Awards announce(TracedGraph g, TracedGrid bids, List<Worker> workers, List<Task> tasks, List<String> names,
            int capacity, Tracer t) {
        List<List<Integer>> queues = emptyQueues(workers.size());
        int[] promised = new int[workers.size()]; // when each worker believes it will be done with what it has won
        int messages = 0;
        for (int i = 0; i < tasks.size(); i++) {
            Task task = tasks.get(i);
            t.set("announced", names.get(i));
            g.markNode(MANAGER, "active");
            messages += workers.size();
            int best = -1;
            int bestBid = 0;
            for (int w = 0; w < workers.size(); w++) {
                Worker worker = workers.get(w);
                if (!worker.can(task.kind())) {
                    bids.setText(i, w, "-");
                    continue;
                }
                if (queues.get(w).size() >= capacity) {
                    bids.setText(i, w, "busy");
                    g.labelEdge(MANAGER, w + 1, "busy");
                    messages++;
                    continue;
                }
                int bid = promised[w] + task.size() * worker.claims()[task.kind()];
                bids.set(i, w, bid);
                g.labelEdge(MANAGER, w + 1, "bid " + bid);
                messages++;
                if (best < 0 || bid < bestBid) {
                    best = w;
                    bestBid = bid;
                }
            }
            if (best < 0) { // every worker that could do it is full: give it to the one that will be free first
                for (int w = 0; w < workers.size(); w++) {
                    if (workers.get(w).can(task.kind()) && (best < 0 || promised[w] < promised[best])) {
                        best = w;
                    }
                }
                bestBid = promised[best] + task.size() * workers.get(best).claims()[task.kind()];
                t.note("Every worker that can do " + names.get(i) + " is busy: the manager waits for " + workers.get(best).name()
                        + ", the first to free up");
                bids.set(i, best, bestBid);
            }
            bids.mark(i, best, "done");
            g.labelEdge(MANAGER, best + 1, "award " + names.get(i));
            messages++;
            queues.get(best).add(i);
            promised[best] = bestBid;
            g.setValue(best + 1, bestBid);
            t.set("messages", messages);
        }
        g.markNode(MANAGER, "done");
        return new Awards(queues, messages);
    }

    /**
     * Run the contract net, then compare it with round robin and work stealing. Return the three finishing times
     * of the last task, in that order.
     */
    public static int[] allocate(TracedGraph g, List<Worker> workers, List<Task> tasks, List<String> names, int capacity, Tracer t) {
        List<String> columns = new ArrayList<>();
        for (Worker w : workers) {
            columns.add(w.name());
        }
        TracedGrid bids = t.table("bids", names, columns);
        Awards awards = announce(g, bids, workers, tasks, names, capacity, t);
        int[] actual = finishTimes(workers, tasks, awards.queues());
        for (int w = 0; w < workers.size(); w++) {
            g.setValue(w + 1, actual[w]);
            int promised = promisedFinish(workers.get(w), tasks, awards.queues().get(w));
            if (actual[w] > promised) {
                g.markNode(w + 1, "rejected");
                t.note(workers.get(w).name() + " promised to finish at " + promised + " but takes until " + actual[w]
                        + ": its estimates were too low");
            }
        }
        int[] makespans = {max(actual), max(finishTimes(workers, tasks, roundRobin(workers, tasks))), workStealing(workers, tasks)};
        TracedArray chart = t.labelledArray("last task done", makespans, List.of("contract net", "round robin", "work stealing"));
        int best = Math.min(makespans[0], Math.min(makespans[1], makespans[2]));
        for (int k = 0; k < 3; k++) {
            if (makespans[k] == best) {
                chart.mark(k, "done");
            }
        }
        t.note("Last task done at tick " + makespans[0] + " with the contract net, " + makespans[1] + " round robin, " + makespans[2]
                + " with work stealing. The contract net sent " + awards.messages() + " messages; dealing sends " + tasks.size());
        return makespans;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Announcing");
        t.legend("done", "Awarded");
        t.legend("rejected", "Late");
        List<String> kinds = new ArrayList<>();
        for (Json k : input.get("kinds").asList()) {
            kinds.add(k.asString());
        }
        List<Worker> workers = new ArrayList<>();
        for (Json spec : input.get("workers").asList()) {
            int[] cost = spec.get("cost").asIntArray();
            int[] claims = spec.has("claims") ? spec.get("claims").asIntArray() : cost;
            workers.add(new Worker(spec.get("name").asString(), cost, claims));
        }
        List<Task> tasks = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (Json task : input.get("tasks").asList()) {
            String kind = task.get("kind").asString();
            int size = task.get("size").asInt();
            tasks.add(new Task(kinds.indexOf(kind), size));
            names.add(task.get("name").asString() + " " + kind + " " + size);
        }
        TracedGraph g = t.graph("agents", input.get("graph"));
        allocate(g, workers, tasks, names, input.get("capacity").asInt(), t);
    }
}
