//! Disk scheduling: the head of a disk serves a queue of cylinder requests. FCFS takes them in the
//! order they came, SSTF always the nearest, SCAN sweeps to the end of the disk and back like an
//! elevator, and C-SCAN sweeps one way only, jumping back to the start for the next sweep.

use algoviz::prelude::*;

const POLICIES: [&str; 4] = ["FCFS", "SSTF", "SCAN", "C-SCAN"];
const UP: i64 = 1;
const DOWN: i64 = -1;
const EITHER: i64 = 0;

/// The waiting request closest to the head, looking only up, only down or either way.
/// Ties go to the request that came first. None if there is none.
fn nearest(queue: &TracedArray, served: &[bool], head: i64, direction: i64) -> Option<usize> {
    let mut best: Option<usize> = None;
    let mut best_distance = 0;
    for i in 0..queue.size() {
        if served[i] {
            continue;
        }
        let cylinder = queue.get(i);
        if (direction == UP && cylinder < head) || (direction == DOWN && cylinder > head) {
            continue;
        }
        let distance = (cylinder - head).abs();
        if best.is_none() || distance < best_distance {
            best = Some(i);
            best_distance = distance;
        }
    }
    best
}

/// Serve every request under one policy, plotting the head's cylinder against the distance it
/// has travelled. Return the total seek distance.
fn serve(
    policy: &str,
    queue: &TracedArray,
    cylinders: i64,
    start: i64,
    mut direction: i64,
    chart: &TracedPlot,
    t: &Tracer,
) -> i64 {
    let n = queue.size();
    let mut served = vec![false; n];
    let mut head = start;
    let mut moved = 0;
    chart.add(policy, moved, head);
    let mut left = n;
    let mut fcfs_next = 0;
    while left > 0 {
        let k = if policy == "FCFS" {
            let k = fcfs_next;
            queue.get(k);
            fcfs_next += 1;
            Some(k)
        } else if policy == "SSTF" {
            nearest(queue, &served, head, EITHER)
        } else {
            nearest(queue, &served, head, direction)
        };
        let Some(k) = k else {
            // Nothing is left ahead: run on to the edge of the disk.
            let edge = if direction == UP { cylinders - 1 } else { 0 };
            moved += (edge - head).abs();
            head = edge;
            chart.add(policy, moved, head);
            if policy == "SCAN" {
                t.note(format!("SCAN: no request left ahead, so the head runs on to cylinder {edge} and turns round"));
                direction = -direction;
            } else {
                let other = if direction == UP { 0 } else { cylinders - 1 };
                t.note(format!(
                    "C-SCAN: the head runs on to cylinder {edge} and returns to cylinder {other} without serving"
                ));
                moved += (other - head).abs();
                head = other;
                chart.add(policy, moved, head);
            }
            continue;
        };
        let cylinder = queue.peek(k);
        moved += (cylinder - head).abs();
        head = cylinder;
        served[k] = true;
        left -= 1;
        queue.mark(k, "done");
        chart.add(policy, moved, head);
    }
    t.set(format!("{policy} seek"), moved);
    moved
}

/// Run the four policies on the same queue. Return each one's total seek distance.
fn compare(requests: Vec<i64>, cylinders: i64, start: i64, direction: i64, t: &Tracer) -> Vec<i64> {
    let queue = t.array("requests", requests);
    let chart = t.plot("head", &POLICIES, "distance travelled", "cylinder");
    let explanations = [
        "First come, first served: the requests in the order they came",
        "Shortest seek time first: always the nearest request, in either direction",
        "SCAN: keep moving one way, serving what is passed, to the end of the disk; then turn",
        "C-SCAN: serve in one direction only; from the end, return to the other end without serving",
    ];
    let mut seeks = Vec::new();
    for p in 0..POLICIES.len() {
        if p > 0 {
            for i in 0..queue.size() {
                queue.mark(i, "idle"); // every request waits again
            }
        }
        t.note(explanations[p]);
        seeks.push(serve(POLICIES[p], &queue, cylinders, start, direction, &chart, t));
    }
    seeks
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Served");
    let direction = if input["direction"].as_str() == "up" { UP } else { DOWN };
    compare(input["requests"].as_i64_vec(), input["cylinders"].as_i64(), input["head"].as_i64(), direction, t);
}
