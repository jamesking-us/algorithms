//! Multilevel feedback queue: several ready queues, each with a longer quantum than the one above.
//! A job that uses its whole quantum moves down a queue; one that stops early to wait for I/O
//! stays where it is; every so often all jobs are boosted back to the top.

use algoviz::prelude::*;

struct Job {
    arrival: i64,
    bursts: Vec<i64>, // CPU bursts, with a wait for I/O between each two
    io: i64,          // how long each wait for I/O lasts
}

/// Time enough for every job to finish: the CPU only idles before the last arrival or
/// while some job waits for I/O.
fn horizon(jobs: &[Job]) -> i64 {
    let mut total = 0;
    for job in jobs {
        total = total.max(job.arrival);
    }
    for job in jobs {
        for &burst in &job.bursts {
            total += burst;
        }
        total += job.io * (job.bursts.len() as i64 - 1);
    }
    total
}

/// Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
/// the queue it was taken from. A boost every `boost` units (0 for never) lifts every job to
/// queue 0. Return each job's completion time.
fn mlfq(jobs: &[Job], quanta: &[i64], boost: i64, columns: i64, t: &Tracer) -> Vec<i64> {
    let n = jobs.len();
    let levels = quanta.len();
    let names: Vec<String> = (0..n).map(|j| format!("P{}", j + 1)).collect();
    let times: Vec<String> = (0..columns).map(|time| time.to_string()).collect();
    let mut gantt = t.table("gantt", &names, &times);
    let mut queues: Vec<TracedQueue> = (0..levels).map(|k| t.queue(&format!("queue {k}"))).collect();
    let mut level = vec![0usize; n]; // the queue each job belongs to
    let mut burst = vec![0usize; n]; // which of its CPU bursts each job is on
    let mut left: Vec<i64> = jobs.iter().map(|job| job.bursts[0]).collect(); // units left in the current burst
    let mut wake = vec![-1i64; n]; // when a job waiting for I/O becomes ready again, or -1
    let mut completion = vec![0i64; n];
    let mut time = 0;
    let mut finished = 0;
    let mut running: Option<usize> = None; // the job on the CPU, if any
    let mut used = 0; // units of its quantum the running job has used
    while finished < n {
        if boost > 0 && time > 0 && time % boost == 0 {
            t.note(format!("Time {time}: priority boost, every job goes back to queue 0"));
            for k in 1..levels {
                while !queues[k].is_empty() {
                    let lifted = queues[k].pop();
                    queues[0].push(lifted);
                }
            }
            level.fill(0);
            used = 0;
        }
        for j in 0..n {
            if jobs[j].arrival == time || wake[j] == time {
                // arrives, or its I/O is done
                wake[j] = -1;
                queues[level[j]].push(j as i64 + 1);
            }
        }
        // A job in a higher queue takes the CPU at once; the running job keeps its queue.
        if let Some(r) = running {
            for k in 0..level[r] {
                if !queues[k].is_empty() {
                    t.note(format!("A job is waiting in queue {k}, above P{}: preempt P{}", r + 1, r + 1));
                    queues[level[r]].push(r as i64 + 1);
                    running = None;
                    break;
                }
            }
        }
        if running.is_none() {
            for queue in queues.iter_mut() {
                if !queue.is_empty() {
                    running = Some((queue.pop() - 1) as usize);
                    used = 0;
                    break;
                }
            }
        }
        let Some(r) = running else {
            time += 1; // every job is waiting for I/O or has not arrived
            continue;
        };

        gantt.set(r, time, level[r]);
        gantt.mark(r, time, "visited");
        left[r] -= 1;
        used += 1;
        time += 1;
        let job = &jobs[r];
        if left[r] == 0 {
            burst[r] += 1;
            if burst[r] == job.bursts.len() {
                gantt.mark(r, time - 1, "done");
                completion[r] = time;
                finished += 1;
            } else {
                // It gives up the CPU to wait for I/O, so it stays in its queue.
                left[r] = job.bursts[burst[r]];
                wake[r] = time + job.io;
                if burst[r] == 1 {
                    t.note(format!("P{} stops to wait for I/O, so it stays in queue {}", r + 1, level[r]));
                }
            }
            running = None;
        } else if used == quanta[level[r]] {
            if level[r] < levels - 1 {
                level[r] += 1;
                t.note(format!("P{} used its whole quantum of {used}: down to queue {}", r + 1, level[r]));
            }
            queues[level[r]].push(r as i64 + 1);
            running = None;
        }
    }
    completion
}

pub fn run(input: &Json, t: &Tracer) {
    let mut jobs = Vec::new();
    for job in input["jobs"].as_array() {
        jobs.push(Job { arrival: job["arrival"].as_i64(), bursts: job["bursts"].as_i64_vec(), io: job["io"].as_i64() });
    }
    let quanta = input["quanta"].as_i64_vec();
    let boost = input["boost"].as_i64();
    let mut shown = String::new();
    for (k, quantum) in quanta.iter().enumerate() {
        shown += &format!("{}{quantum}", if k > 0 { " " } else { "" });
    }
    t.set("quanta", shown);
    if boost > 0 {
        t.set("boost every", boost);
    } else {
        t.set("boost every", "never");
    }
    // A first run that records nothing finds how many time units the chart needs.
    let silent = Tracer::none();
    let finish = mlfq(&jobs, &quanta, boost, horizon(&jobs), &silent);
    let end = *finish.iter().max().unwrap();
    mlfq(&jobs, &quanta, boost, end, t);
}
