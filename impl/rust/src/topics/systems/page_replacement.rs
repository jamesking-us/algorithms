//! Page replacement: when a page is needed and every frame is full, FIFO evicts the page loaded
//! longest ago, LRU the page used longest ago, and the optimal policy the page not needed for the
//! longest time to come.

use algoviz::prelude::*;

const POLICIES: [&str; 3] = ["FIFO", "LRU", "optimal"];

/// The next position after `now` at which `page` is referenced, or references.len() if never.
fn next_use(references: &[i64], now: usize, page: i64) -> usize {
    for (i, &reference) in references.iter().enumerate().skip(now + 1) {
        if reference == page {
            return i;
        }
    }
    references.len()
}

/// The frame whose page is evicted. Every frame is full.
fn victim(
    policy: &str,
    references: &[i64],
    now: usize,
    pages: &[i64],
    last_used: &[usize],
    order: &mut Option<TracedQueue>,
    t: &Tracer,
) -> usize {
    let frame_count = pages.len();
    if policy == "FIFO" {
        let oldest = order.as_mut().unwrap().pop();
        let mut frame = 0;
        while pages[frame] != oldest {
            frame += 1;
        }
        return frame;
    }
    if policy == "LRU" {
        let mut frame = 0;
        for f in 1..frame_count {
            if last_used[f] < last_used[frame] {
                frame = f;
            }
        }
        t.note(format!("Evict page {}: its last use, at reference {}, is the oldest", pages[frame], last_used[frame]));
        return frame;
    }
    let mut frame = 0;
    let mut farthest = next_use(references, now, pages[0]);
    for f in 1..frame_count {
        let upcoming = next_use(references, now, pages[f]);
        if upcoming > farthest {
            frame = f;
            farthest = upcoming;
        }
    }
    if farthest == references.len() {
        t.note(format!("Evict page {}: it is never needed again", pages[frame]));
    } else {
        t.note(format!("Evict page {}: it is next needed at reference {farthest}, the furthest ahead", pages[frame]));
    }
    frame
}

/// Serve every reference under one policy. Column i of the table shows the frames after
/// reference i, with a fault or a hit marked. Return the number of faults.
fn simulate(policy: &str, references: &[i64], frame_count: usize, t: &Tracer) -> i64 {
    let rows: Vec<String> = (0..frame_count).map(|f| format!("frame {f}")).collect();
    let columns: Vec<String> = references.iter().map(|page| page.to_string()).collect();
    let mut table = t.table(policy, &rows, &columns);
    let mut order: Option<TracedQueue> = None; // pages in the order they were loaded
    if policy == "FIFO" {
        order = Some(t.queue("FIFO queue"));
    }
    let mut pages = vec![-1i64; frame_count]; // the page in each frame, or -1 for an empty frame
    let mut last_used = vec![0usize; frame_count]; // for LRU: when each frame's page was last referenced
    let mut faults = 0;
    for now in 0..references.len() {
        let page = references[now];
        let mut frame: Option<usize> = None;
        for f in 0..frame_count {
            if pages[f] == page {
                frame = Some(f);
                break;
            }
        }
        let hit = frame.is_some();
        if !hit {
            faults += 1;
            t.set(format!("{policy} faults"), faults);
            for f in 0..frame_count {
                if pages[f] < 0 {
                    frame = Some(f); // an empty frame needs no eviction
                    break;
                }
            }
            if frame.is_none() {
                frame = Some(victim(policy, references, now, &pages, &last_used, &mut order, t));
            }
            pages[frame.unwrap()] = page;
            if let Some(queue) = order.as_mut() {
                queue.push(page);
            }
        }
        let frame = frame.unwrap();
        last_used[frame] = now;

        for f in 0..frame_count {
            // draw this step's column
            if pages[f] >= 0 {
                table.set(f, now, pages[f]);
            }
        }
        table.mark(frame, now, if hit { "target" } else { "frontier" }); // a hit finds its page; a fault brings one in
    }
    faults
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Fault");
    t.legend("target", "Hit");
    let references = input["references"].as_i64_vec();
    let frames = input["frames"].as_usize();
    for policy in POLICIES {
        simulate(policy, &references, frames, t);
    }
}
