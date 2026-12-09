// CPU scheduling: first come first served, shortest job first and shortest remaining time
// first, run on the same jobs and drawn as one Gantt chart.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.List;

public final class CpuScheduling {
    private CpuScheduling() {}

    public static final List<String> POLICIES = List.of("FCFS", "SJF", "SRTF");

    /** A job: when it arrives and how many units of CPU time it needs. */
    public record Job(int arrival, int burst) {}

    /**
     * When the last job finishes. None of the three policies idles while a job is waiting,
     * so it is the same for all of them.
     */
    public static int finishTime(List<Job> jobs) {
        List<Job> sorted = new ArrayList<>(jobs);
        sorted.sort(Comparator.comparingInt(Job::arrival).thenComparingInt(Job::burst));
        int time = 0;
        for (Job job : sorted) {
            time = Math.max(time, job.arrival()) + job.burst();
        }
        return time;
    }

    /** The key the ready queue is ordered by: what each policy means by "next". */
    private static int priority(String policy, int arrival, int burst, int remaining) {
        return switch (policy) {
            case "FCFS" -> arrival;
            case "SJF" -> burst;
            default -> remaining;
        };
    }

    /**
     * Run every job to completion under policy number {@code row}, one time unit at a time, writing
     * the job that holds the CPU into that row of the Gantt chart and each job's times into that
     * column of the two tables. Return each job's waiting time.
     */
    private static int[] schedule(List<Job> jobs, int row, TracedGrid gantt, TracedGrid waiting,
            TracedGrid turnarounds, TracedPriorityQueue ready, Tracer t) {
        String policy = POLICIES.get(row);
        int n = jobs.size();
        int[] remaining = new int[n];
        for (int j = 0; j < n; j++) {
            remaining[j] = jobs.get(j).burst();
        }
        int[] waits = new int[n];
        int time = 0;
        int running = -1; // the job on the CPU, or -1
        int finished = 0;
        while (finished < n) {
            for (int j = 0; j < n; j++) {
                if (jobs.get(j).arrival() == time) { // job j arrives: it joins the ready queue
                    ready.push(j + 1, priority(policy, jobs.get(j).arrival(), jobs.get(j).burst(), remaining[j]));
                }
            }
            // Only SRTF takes the CPU away from a running job, and only for strictly less work left.
            if (running >= 0 && policy.equals("SRTF") && !ready.isEmpty() && ready.minPriority() < remaining[running]) {
                t.note("The front of the ready queue needs " + (int) ready.minPriority() + " units, fewer than the "
                        + remaining[running] + " P" + (running + 1) + " has left: preempt P" + (running + 1));
                ready.push(running + 1, remaining[running]);
                running = -1;
            }
            if (running < 0 && !ready.isEmpty()) {
                running = ready.pop() - 1;
            }
            if (running < 0) {
                time++; // nothing has arrived: the CPU idles
                continue;
            }

            gantt.set(row, time, running + 1);
            gantt.mark(row, time, "visited");
            remaining[running]--;
            time++;
            if (remaining[running] == 0) {
                int turnaround = time - jobs.get(running).arrival();
                waits[running] = turnaround - jobs.get(running).burst(); // time spent ready but not running
                gantt.mark(row, time - 1, "done");
                waiting.set(running, row, waits[running]);
                turnarounds.set(running, row, turnaround);
                finished++;
                running = -1;
            }
        }
        t.set(policy + " average wait", (double) Arrays.stream(waits).sum() / n);
        return waits;
    }

    /** Schedule the jobs under each policy in turn. Return the waiting times, one array per policy. */
    public static List<int[]> compare(List<Job> jobs, Tracer t) {
        int n = jobs.size();
        List<String> described = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (int j = 0; j < n; j++) {
            described.add("P" + (j + 1) + " arrives at " + jobs.get(j).arrival() + ", needs " + jobs.get(j).burst());
            names.add("P" + (j + 1));
        }
        TracedGrid waiting = t.table("waiting time", described, POLICIES);
        TracedGrid turnarounds = t.table("turnaround time", names, POLICIES);
        List<String> times = new ArrayList<>();
        for (int time = 0; time < finishTime(jobs); time++) {
            times.add(String.valueOf(time));
        }
        TracedGrid gantt = t.table("gantt", POLICIES, times);
        TracedPriorityQueue ready = t.priorityQueue("ready");

        List<int[]> waits = new ArrayList<>();
        String[] explanations = {
            "First come, first served: the ready queue is ordered by arrival time",
            "Shortest job first: ordered by burst length, and a running job is never interrupted",
            "Shortest remaining time first: ordered by time left, and a newcomer with less left preempts",
        };
        for (int row = 0; row < POLICIES.size(); row++) {
            t.note(explanations[row]);
            waits.add(schedule(jobs, row, gantt, waiting, turnarounds, ready, t));
        }
        return waits;
    }

    public static void run(Json input, Tracer t) {
        List<Job> jobs = new ArrayList<>();
        for (Json job : input.get("jobs").asList()) {
            jobs.add(new Job(job.get(0).asInt(), job.get(1).asInt()));
        }
        compare(jobs, t);
    }
}
