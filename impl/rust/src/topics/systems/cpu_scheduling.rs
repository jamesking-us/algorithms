//! CPU scheduling: first come first served, shortest job first and shortest remaining time
//! first, run on the same jobs and drawn as one Gantt chart.

use algoviz::prelude::*;

struct Job {
    arrival: i64,
    burst: i64,
}

const POLICIES: [&str; 3] = ["FCFS", "SJF", "SRTF"];

/// When the last job finishes. None of the three policies idles while a job is waiting,
/// so it is the same for all of them.
fn finish_time(jobs: &[Job]) -> i64 {
    let mut sorted: Vec<(i64, i64)> = jobs.iter().map(|job| (job.arrival, job.burst)).collect();
    sorted.sort();
    let mut time = 0;
    for &(arrival, burst) in &sorted {
        time = time.max(arrival) + burst;
    }
    time
}

/// The key the ready queue is ordered by: what each policy means by "next".
fn priority(policy: &str, arrival: i64, burst: i64, remaining: i64) -> i64 {
    if policy == "FCFS" {
        return arrival;
    }
    if policy == "SJF" {
        return burst;
    }
    remaining
}

/// The traced views every policy writes into.
struct Views {
    gantt: TracedGrid,
    waiting: TracedGrid,
    turnarounds: TracedGrid,
    ready: TracedPriorityQueue,
}

/// Run every job to completion under policy number `row`, one time unit at a time, writing
/// the job that holds the CPU into that row of the Gantt chart and each job's times into that
/// column of the two tables. Return each job's waiting time.
fn schedule(jobs: &[Job], row: usize, views: &mut Views, t: &Tracer) -> Vec<i64> {
    let policy = POLICIES[row];
    let n = jobs.len();
    let mut remaining: Vec<i64> = jobs.iter().map(|job| job.burst).collect();
    let mut waits = vec![0i64; n];
    let mut time = 0;
    let mut running: Option<usize> = None; // the job on the CPU, if any
    let mut finished = 0;
    while finished < n {
        for j in 0..n {
            if jobs[j].arrival == time {
                // job j arrives: it joins the ready queue
                views.ready.push(j as i64 + 1, priority(policy, jobs[j].arrival, jobs[j].burst, remaining[j]));
            }
        }
        // Only SRTF takes the CPU away from a running job, and only for strictly less work left.
        if let Some(r) = running
            && policy == "SRTF"
            && !views.ready.is_empty()
            && views.ready.min_priority() < remaining[r] as f64
        {
            t.note(format!(
                "The front of the ready queue needs {} units, fewer than the {} P{} has left: preempt P{}",
                views.ready.min_priority() as i64,
                remaining[r],
                r + 1,
                r + 1
            ));
            views.ready.push(r as i64 + 1, remaining[r]);
            running = None;
        }
        if running.is_none() && !views.ready.is_empty() {
            running = Some((views.ready.pop() - 1) as usize);
        }
        let Some(r) = running else {
            time += 1; // nothing has arrived: the CPU idles
            continue;
        };

        views.gantt.set(row, time, r + 1);
        views.gantt.mark(row, time, "visited");
        remaining[r] -= 1;
        time += 1;
        if remaining[r] == 0 {
            let turnaround = time - jobs[r].arrival;
            waits[r] = turnaround - jobs[r].burst; // time spent ready but not running
            views.gantt.mark(row, time - 1, "done");
            views.waiting.set(r, row, waits[r]);
            views.turnarounds.set(r, row, turnaround);
            finished += 1;
            running = None;
        }
    }
    let mut total = 0;
    for &wait in &waits {
        total += wait;
    }
    t.set(format!("{policy} average wait"), total as f64 / n as f64);
    waits
}

/// Schedule the jobs under each policy in turn. Return the waiting times, one list per policy.
fn compare(jobs: &[Job], t: &Tracer) -> Vec<Vec<i64>> {
    let mut described = Vec::new();
    let mut names = Vec::new();
    for (j, job) in jobs.iter().enumerate() {
        described.push(format!("P{} arrives at {}, needs {}", j + 1, job.arrival, job.burst));
        names.push(format!("P{}", j + 1));
    }
    let waiting = t.table("waiting time", &described, &POLICIES);
    let turnarounds = t.table("turnaround time", &names, &POLICIES);
    let times: Vec<String> = (0..finish_time(jobs)).map(|time| time.to_string()).collect();
    let gantt = t.table("gantt", &POLICIES, &times);
    let ready = t.priority_queue("ready");
    let mut views = Views { gantt, waiting, turnarounds, ready };

    let mut waits = Vec::new();
    let explanations = [
        "First come, first served: the ready queue is ordered by arrival time",
        "Shortest job first: ordered by burst length, and a running job is never interrupted",
        "Shortest remaining time first: ordered by time left, and a newcomer with less left preempts",
    ];
    for row in 0..POLICIES.len() {
        t.note(explanations[row]);
        waits.push(schedule(jobs, row, &mut views, t));
    }
    waits
}

pub fn run(input: &Json, t: &Tracer) {
    let mut jobs = Vec::new();
    for job in input["jobs"].as_array() {
        jobs.push(Job { arrival: job[0].as_i64(), burst: job[1].as_i64() });
    }
    compare(&jobs, t);
}
