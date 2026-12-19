//! Token bucket rate limiting: a bucket holds up to `capacity` tokens and gains `rate` tokens at
//! every tick. A request takes a token and is let through; when the bucket is empty it is dropped.
//! Quiet ticks save tokens up to the capacity, so the capacity is the largest burst let through.

use algoviz::prelude::*;

/// Serve requests[k] requests at tick k, starting with a full bucket. Return how many were
/// accepted at each tick.
fn limit(capacity: i64, rate: i64, requests: &[i64], t: &Tracer) -> Vec<i64> {
    let mut bucket = t.array("bucket", vec![1; capacity as usize]); // one slot per token the bucket can hold
    let columns: Vec<String> = (0..requests.len()).map(|k| k.to_string()).collect();
    let mut ticks = t.table("ticks", &["requests", "accepted", "dropped", "tokens"], &columns);
    let chart = t.plot("over time", &["tokens", "requests", "accepted"], "tick", "count");
    let mut tokens = capacity;
    let mut accepted_at = Vec::new();
    let mut warned = false; // the first drop gets a note
    for now in 0..requests.len() {
        // Refill: `rate` tokens a tick, but never more than the bucket holds.
        let mut added = 0;
        while added < rate && tokens < capacity {
            bucket.set(tokens, 1);
            tokens += 1;
            added += 1;
        }

        let arriving = requests[now];
        ticks.set(0, now, arriving);
        let mut accepted = 0;
        for _ in 0..arriving {
            if tokens > 0 {
                tokens -= 1; // the request spends a token and goes through
                bucket.extent(tokens, capacity);
                accepted += 1;
            }
        }
        let dropped = arriving - accepted;
        if dropped > 0 && !warned {
            t.note(format!("The bucket ran dry at tick {now}: {dropped} of {arriving} requests are dropped"));
            warned = true;
        }
        ticks.set(1, now, accepted);
        ticks.set(2, now, dropped);
        ticks.set(3, now, tokens);
        if accepted > 0 {
            ticks.mark(1, now, "target");
        }
        if dropped > 0 {
            ticks.mark(2, now, "rejected");
        }
        chart.add("tokens", now, tokens);
        chart.add("requests", now, arriving);
        chart.add("accepted", now, accepted);
        accepted_at.push(accepted);
    }
    let total: i64 = accepted_at.iter().sum();
    let asked: i64 = requests.iter().sum();
    t.set("accepted", total);
    t.set("dropped", asked - total);
    accepted_at
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Accepted");
    t.legend("rejected", "Dropped");
    limit(input["capacity"].as_i64(), input["rate"].as_i64(), &input["requests"].as_i64_vec(), t);
}
