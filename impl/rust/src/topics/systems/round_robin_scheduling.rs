//! Round-robin scheduling: each ready job in turn gets the CPU for at most one quantum, then
//! goes to the back of the queue.

use algoviz::prelude::*;

struct Job {
    arrival: i64,
    burst: i64,
}

/// When the last job finishes: the CPU idles only while no job has arrived.
fn finish_time(jobs: &[Job]) -> i64 {
    let mut sorted: Vec<(i64, i64)> = jobs.iter().map(|job| (job.arrival, job.burst)).collect();
    sorted.sort();
    let mut time = 0;
    for &(arrival, burst) in &sorted {
        time = time.max(arrival) + burst;
    }
    time
}

/// Jobs that arrive at this time join the back of the ready queue, in input order.
fn admit(jobs: &[Job], time: i64, ready: &mut TracedQueue) {
    for (j, job) in jobs.iter().enumerate() {
        if job.arrival == time {
            ready.push(j as i64 + 1);
        }
    }
}

/// Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
/// how much work it has left. Return each job's completion time.
fn round_robin(jobs: &[Job], quantum: i64, t: &Tracer) -> Vec<i64> {
    let n = jobs.len();
    let names: Vec<String> = (0..n).map(|j| format!("P{}", j + 1)).collect();
    let times: Vec<String> = (0..finish_time(jobs)).map(|time| time.to_string()).collect();
    let mut gantt = t.table("gantt", &names, &times);
    let mut ready = t.queue("ready");
    let mut remaining: Vec<i64> = jobs.iter().map(|job| job.burst).collect();
    let mut completion = vec![0i64; n];
    let mut time = 0;
    let mut finished = 0;
    let mut last: Option<usize> = None; // the job that ran most recently
    let mut switches = 0;
    t.set("context switches", switches);
    admit(jobs, time, &mut ready);
    while finished < n {
        if ready.is_empty() {
            time += 1; // nothing is ready: the CPU idles
            admit(jobs, time, &mut ready);
            continue;
        }
        let job = (ready.pop() - 1) as usize;
        if last.is_some_and(|l| l != job) {
            switches += 1; // save one job's registers, load another's
            t.set("context switches", switches);
        }
        last = Some(job);

        let slice = quantum.min(remaining[job]);
        for _ in 0..slice {
            remaining[job] -= 1;
            gantt.set(job, time, remaining[job]);
            gantt.mark(job, time, "visited");
            time += 1;
            admit(jobs, time, &mut ready); // a job arriving now queues ahead of the one being preempted
        }

        if remaining[job] > 0 {
            ready.push(job as i64 + 1); // the quantum is used up: back of the queue
        } else {
            gantt.mark(job, time - 1, "done");
            completion[job] = time;
            finished += 1;
        }
    }

    let mut total = 0;
    for j in 0..n {
        total += completion[j] - jobs[j].arrival;
    }
    t.set("average turnaround", total as f64 / n as f64);
    completion
}

pub fn run(input: &Json, t: &Tracer) {
    let quantum = input["quantum"].as_i64();
    t.set("quantum", quantum);
    let mut jobs = Vec::new();
    for job in input["jobs"].as_array() {
        jobs.push(Job { arrival: job[0].as_i64(), burst: job[1].as_i64() });
    }
    round_robin(&jobs, quantum, t);
}
