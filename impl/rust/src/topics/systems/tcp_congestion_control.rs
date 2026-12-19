//! TCP congestion control: the sender keeps a congestion window, cwnd, of segments it may have in
//! flight in one round trip. Slow start doubles it every round trip until it reaches ssthresh;
//! congestion avoidance then adds one segment a round trip. Three duplicate acknowledgements mean one
//! segment was lost but later ones got through: Reno halves the window (fast recovery), Tahoe starts
//! again from one. A timeout means nothing got through: back to one segment and slow start.

use algoviz::prelude::*;

const CWND: usize = 0; // the rows of the window table
const SSTHRESH: usize = 1;

/// Run for `rtts` round trips and return the window used in each. The path drops segments when more
/// than `capacity` are in flight; a timeout happens in the round trips listed in `timeouts`. variant
/// is "reno" or "tahoe".
fn congestion_control(
    rtts: i64,
    mut ssthresh: i64,
    capacity: i64,
    timeouts: &[i64],
    variant: &str,
    t: &Tracer,
) -> Vec<i64> {
    let columns: Vec<String> = (1..=rtts).map(|r| r.to_string()).collect();
    let mut window = t.table("window", &["cwnd", "ssthresh"], &columns);
    let chart = t.plot("congestion window", &["cwnd", "ssthresh"], "round trip", "segments");
    let mut cwnd: i64 = 1;
    let mut used = Vec::new();
    let mut sent = 0;
    let mut avoiding = false; // in congestion avoidance rather than slow start
    for r in 1..=rtts {
        let column = r - 1;
        window.set(CWND, column, cwnd);
        window.set(SSTHRESH, column, ssthresh);
        chart.add("cwnd", r, cwnd);
        chart.add("ssthresh", r, ssthresh);
        used.push(cwnd);
        sent += cwnd;
        t.set("segments sent", sent);
        if timeouts.contains(&r) {
            window.mark(CWND, column, "pivot");
            ssthresh = (cwnd / 2).max(2);
            t.note(format!(
                "Timeout in round trip {r}: no acknowledgements came back. ssthresh = {ssthresh}, and cwnd starts again from 1"
            ));
            cwnd = 1;
            avoiding = false;
        } else if cwnd > capacity {
            window.mark(CWND, column, "rejected");
            ssthresh = (cwnd / 2).max(2);
            if variant == "reno" {
                t.note(format!(
                    "{cwnd} segments overflow the path: three duplicate acknowledgements. Fast recovery halves cwnd to ssthresh = {ssthresh}"
                ));
                cwnd = ssthresh;
                avoiding = true;
            } else {
                t.note(format!(
                    "{cwnd} segments overflow the path: three duplicate acknowledgements. ssthresh = {ssthresh}, and Tahoe starts again from 1"
                ));
                cwnd = 1;
                avoiding = false;
            }
        } else if cwnd < ssthresh {
            window.mark(CWND, column, "frontier");
            cwnd = (2 * cwnd).min(ssthresh); // every acknowledgement adds a segment: doubling
        } else {
            window.mark(CWND, column, "visited");
            if !avoiding {
                t.note(format!(
                    "cwnd has reached ssthresh = {ssthresh}: congestion avoidance adds one segment a round trip"
                ));
                avoiding = true;
            }
            cwnd += 1;
        }
    }
    used
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Slow start");
    t.legend("visited", "Congestion avoidance");
    t.legend("rejected", "Three duplicate acks");
    t.legend("pivot", "Timeout");
    congestion_control(
        input["rtts"].as_i64(),
        input["ssthresh"].as_i64(),
        input["capacity"].as_i64(),
        &input["timeouts"].as_i64_vec(),
        input["variant"].as_str(),
        t,
    );
}
