// Multilevel feedback queue: several ready queues, each with a longer quantum than the one above.
// A job that uses its whole quantum moves down a queue; one that stops early to wait for I/O
// stays where it is; every so often all jobs are boosted back to the top.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.stream.Collectors;

public final class MultilevelFeedbackQueue {
    private MultilevelFeedbackQueue() {}

    /** A job: when it arrives, its CPU bursts, and how long it waits for I/O between each two. */
    public record Job(int arrival, int[] bursts, int io) {}

    /**
     * Time enough for every job to finish: the CPU only idles before the last arrival or
     * while some job waits for I/O.
     */
    private static int horizon(List<Job> jobs) {
        int total = 0;
        for (Job job : jobs) {
            total = Math.max(total, job.arrival());
        }
        for (Job job : jobs) {
            total += Arrays.stream(job.bursts()).sum() + job.io() * (job.bursts().length - 1);
        }
        return total;
    }

    /**
     * Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
     * the queue it was taken from. A boost every {@code boost} units (0 for never) lifts every job
     * to queue 0. Return each job's completion time.
     */
    public static int[] mlfq(List<Job> jobs, int[] quanta, int boost, int columns, Tracer t) {
        int n = jobs.size();
        int levels = quanta.length;
        List<String> names = new ArrayList<>();
        for (int j = 0; j < n; j++) {
            names.add("P" + (j + 1));
        }
        List<String> times = new ArrayList<>();
        for (int time = 0; time < columns; time++) {
            times.add(String.valueOf(time));
        }
        TracedGrid gantt = t.table("gantt", names, times);
        List<TracedQueue> queues = new ArrayList<>();
        for (int k = 0; k < levels; k++) {
            queues.add(t.queue("queue " + k));
        }
        int[] level = new int[n]; // the queue each job belongs to
        int[] burst = new int[n]; // which of its CPU bursts each job is on
        int[] left = new int[n]; // units left in the current burst
        for (int j = 0; j < n; j++) {
            left[j] = jobs.get(j).bursts()[0];
        }
        int[] wake = new int[n]; // when a job waiting for I/O becomes ready again, or -1
        Arrays.fill(wake, -1);
        int[] completion = new int[n];
        int time = 0;
        int finished = 0;
        int running = -1; // the job on the CPU, or -1
        int used = 0; // units of its quantum the running job has used
        while (finished < n) {
            if (boost > 0 && time > 0 && time % boost == 0) {
                t.note("Time " + time + ": priority boost, every job goes back to queue 0");
                for (int k = 1; k < levels; k++) {
                    while (!queues.get(k).isEmpty()) {
                        int lifted = queues.get(k).pop();
                        queues.get(0).push(lifted);
                    }
                }
                Arrays.fill(level, 0);
                used = 0;
            }
            for (int j = 0; j < n; j++) {
                if (jobs.get(j).arrival() == time || wake[j] == time) { // arrives, or its I/O is done
                    wake[j] = -1;
                    queues.get(level[j]).push(j + 1);
                }
            }
            // A job in a higher queue takes the CPU at once; the running job keeps its queue.
            if (running >= 0) {
                for (int k = 0; k < level[running]; k++) {
                    if (!queues.get(k).isEmpty()) {
                        t.note("A job is waiting in queue " + k + ", above P" + (running + 1) + ": preempt P" + (running + 1));
                        queues.get(level[running]).push(running + 1);
                        running = -1;
                        break;
                    }
                }
            }
            if (running < 0) {
                for (int k = 0; k < levels; k++) {
                    if (!queues.get(k).isEmpty()) {
                        running = queues.get(k).pop() - 1;
                        used = 0;
                        break;
                    }
                }
            }
            if (running < 0) {
                time++; // every job is waiting for I/O or has not arrived
                continue;
            }

            gantt.set(running, time, level[running]);
            gantt.mark(running, time, "visited");
            left[running]--;
            used++;
            time++;
            Job job = jobs.get(running);
            if (left[running] == 0) {
                burst[running]++;
                if (burst[running] == job.bursts().length) {
                    gantt.mark(running, time - 1, "done");
                    completion[running] = time;
                    finished++;
                } else {
                    // It gives up the CPU to wait for I/O, so it stays in its queue.
                    left[running] = job.bursts()[burst[running]];
                    wake[running] = time + job.io();
                    if (burst[running] == 1) {
                        t.note("P" + (running + 1) + " stops to wait for I/O, so it stays in queue " + level[running]);
                    }
                }
                running = -1;
            } else if (used == quanta[level[running]]) {
                if (level[running] < levels - 1) {
                    level[running]++;
                    t.note("P" + (running + 1) + " used its whole quantum of " + used + ": down to queue " + level[running]);
                }
                queues.get(level[running]).push(running + 1);
                running = -1;
            }
        }
        return completion;
    }

    public static void run(Json input, Tracer t) {
        List<Job> jobs = new ArrayList<>();
        for (Json job : input.get("jobs").asList()) {
            int[] bursts = job.get("bursts").asList().stream().mapToInt(Json::asInt).toArray();
            jobs.add(new Job(job.get("arrival").asInt(), bursts, job.get("io").asInt()));
        }
        int[] quanta = input.get("quanta").asList().stream().mapToInt(Json::asInt).toArray();
        int boost = input.get("boost").asInt();
        t.set("quanta", Arrays.stream(quanta).mapToObj(String::valueOf).collect(Collectors.joining(" ")));
        if (boost > 0) {
            t.set("boost every", boost);
        } else {
            t.set("boost every", "never");
        }
        // A first run that records nothing finds how many time units the chart needs.
        int end = Arrays.stream(mlfq(jobs, quanta, boost, horizon(jobs), Tracer.none())).max().orElse(0);
        mlfq(jobs, quanta, boost, end, t);
    }
}
