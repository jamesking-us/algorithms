// Round-robin scheduling: each ready job in turn gets the CPU for at most one quantum, then
// goes to the back of the queue.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public final class RoundRobinScheduling {
    private RoundRobinScheduling() {}

    /** A job: when it arrives and how many units of CPU time it needs. */
    public record Job(int arrival, int burst) {}

    /** When the last job finishes: the CPU idles only while no job has arrived. */
    private static int finishTime(List<Job> jobs) {
        List<Job> sorted = new ArrayList<>(jobs);
        sorted.sort(Comparator.comparingInt(Job::arrival).thenComparingInt(Job::burst));
        int time = 0;
        for (Job job : sorted) {
            time = Math.max(time, job.arrival()) + job.burst();
        }
        return time;
    }

    /** Jobs that arrive at this time join the back of the ready queue, in input order. */
    private static void admit(List<Job> jobs, int time, TracedQueue ready) {
        for (int j = 0; j < jobs.size(); j++) {
            if (jobs.get(j).arrival() == time) {
                ready.push(j + 1);
            }
        }
    }

    /**
     * Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
     * how much work it has left. Return each job's completion time.
     */
    public static int[] roundRobin(List<Job> jobs, int quantum, Tracer t) {
        int n = jobs.size();
        List<String> names = new ArrayList<>();
        for (int j = 0; j < n; j++) {
            names.add("P" + (j + 1));
        }
        List<String> times = new ArrayList<>();
        for (int time = 0; time < finishTime(jobs); time++) {
            times.add(String.valueOf(time));
        }
        TracedGrid gantt = t.table("gantt", names, times);
        TracedQueue ready = t.queue("ready");
        int[] remaining = new int[n];
        for (int j = 0; j < n; j++) {
            remaining[j] = jobs.get(j).burst();
        }
        int[] completion = new int[n];
        int time = 0;
        int finished = 0;
        int last = -1; // the job that ran most recently
        int switches = 0;
        t.set("context switches", switches);
        admit(jobs, time, ready);
        while (finished < n) {
            if (ready.isEmpty()) {
                time++; // nothing is ready: the CPU idles
                admit(jobs, time, ready);
                continue;
            }
            int job = ready.pop() - 1;
            if (last >= 0 && last != job) {
                switches++; // save one job's registers, load another's
                t.set("context switches", switches);
            }
            last = job;

            int slice = Math.min(quantum, remaining[job]);
            for (int unit = 0; unit < slice; unit++) {
                remaining[job]--;
                gantt.set(job, time, remaining[job]);
                gantt.mark(job, time, "visited");
                time++;
                admit(jobs, time, ready); // a job arriving now queues ahead of the one being preempted
            }

            if (remaining[job] > 0) {
                ready.push(job + 1); // the quantum is used up: back of the queue
            } else {
                gantt.mark(job, time - 1, "done");
                completion[job] = time;
                finished++;
            }
        }

        int total = 0;
        for (int j = 0; j < n; j++) {
            total += completion[j] - jobs.get(j).arrival();
        }
        t.set("average turnaround", (double) total / n);
        return completion;
    }

    public static void run(Json input, Tracer t) {
        int quantum = input.get("quantum").asInt();
        t.set("quantum", quantum);
        List<Job> jobs = new ArrayList<>();
        for (Json job : input.get("jobs").asList()) {
            jobs.add(new Job(job.get(0).asInt(), job.get(1).asInt()));
        }
        roundRobin(jobs, quantum, t);
    }
}
