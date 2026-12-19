//! Sliding-window protocol, Go-Back-N: the sender may have up to `window` frames sent but not yet
//! acknowledged. The receiver accepts frames only in order and answers each arrival with a cumulative
//! acknowledgement, the number of the next frame it expects. When the oldest unacknowledged frame
//! times out, the sender goes back and sends it and every frame after it again.

use std::collections::VecDeque;

use algoviz::prelude::*;

/// Send the characters of data, one frame each, over a link that takes `delay` ticks each way and can
/// send one frame a tick. lost_frames lists (frame, attempt) transmissions that are lost; lost_acks
/// lists frames whose first arrival's acknowledgement is lost. Return what the receiver delivered and
/// the number of transmissions.
fn go_back_n(
    data: &str,
    window: i64,
    delay: i64,
    timeout: i64,
    lost_frames: &[(i64, i64)],
    lost_acks: &[i64],
    t: &Tracer,
) -> (String, i64) {
    let n = data.len() as i64;
    let bytes = data.as_bytes();
    let frames = t.text("frames", data);
    let mut delivered = t.text("delivered", "");
    let mut channel = t.queue::<i64>("to receiver"); // frame numbers on their way
    let mut acks = t.queue::<i64>("to sender"); // acknowledgement numbers on their way
    let mut channel_arrives: VecDeque<i64> = VecDeque::new();
    let mut acks_arrives: VecDeque<i64> = VecDeque::new();
    let mut sent = vec![0i64; n as usize]; // transmissions of each frame
    let mut ack_lost = vec![false; lost_acks.len()]; // which lost acknowledgements have happened
    let mut send_base: i64 = 0; // the oldest frame not yet acknowledged
    let mut next_frame: i64 = 0; // the next frame to send
    let mut expected: i64 = 0; // the receiver's next frame
    let mut deadline: i64 = -1; // when the timer for frame `send_base` fires; -1 when it is not running
    let mut transmissions = 0;
    let mut discarding = false;
    frames.range("window", send_base, (send_base + window).min(n) - 1);
    frames.pointer("next", next_frame);
    let mut now = 0;
    while send_base < n {
        now += 1;
        t.set("time", now);

        // Acknowledgements arrive at the sender. Each one acknowledges every frame before it.
        while acks_arrives.front() == Some(&now) {
            acks_arrives.pop_front();
            let ack = acks.pop();
            if ack > send_base {
                for k in send_base..ack {
                    frames.mark(k, "done");
                }
                send_base = ack;
                frames.range("window", send_base, (send_base + window).min(n) - 1);
                deadline = if send_base < next_frame { now + timeout } else { -1 }; // restart the timer, or stop it
                t.set("timer", if deadline >= 0 { Json::from(deadline) } else { Json::Null });
            }
        }

        // Frames arrive at the receiver, which takes only the one it expects.
        while channel_arrives.front() == Some(&now) {
            channel_arrives.pop_front();
            let frame = channel.pop();
            if frame == expected {
                delivered.append(&(bytes[frame as usize] as char).to_string());
                expected += 1;
                discarding = false;
            } else if frame < expected {
                t.note(format!(
                    "Frame {frame} arrives again: the receiver has it already, so it discards the copy and acknowledges {expected} again"
                ));
            } else if !discarding {
                t.note(format!(
                    "Frame {frame} arrives but frame {expected} is missing: the receiver discards it and acknowledges {expected} again"
                ));
                discarding = true;
            }
            let mut lost = None;
            for k in 0..lost_acks.len() {
                if lost_acks[k] == frame && !ack_lost[k] {
                    lost = Some(k);
                    break;
                }
            }
            if let Some(lost) = lost {
                ack_lost[lost] = true;
                t.note(format!("The acknowledgement {expected} is lost on the way back"));
            } else {
                acks.push(expected);
                acks_arrives.push_back(now + delay);
            }
        }

        // The timer for the oldest unacknowledged frame fires: go back and send it all again.
        if deadline >= 0 && now >= deadline {
            if next_frame - 1 == send_base {
                t.note(format!("Timeout: frame {send_base} was never acknowledged. Send it again"));
            } else {
                t.note(format!(
                    "Timeout: frame {send_base} was never acknowledged. Go back and send frames {send_base} to {} again",
                    next_frame - 1
                ));
            }
            for k in send_base..next_frame {
                frames.mark(k, "idle");
            }
            next_frame = send_base;
            frames.pointer("next", next_frame);
            deadline = now + timeout;
            t.set("timer", deadline);
        }

        // Send the next frame if the window has room: one frame a tick.
        if next_frame < send_base + window && next_frame < n {
            sent[next_frame as usize] += 1;
            transmissions += 1;
            t.set("transmissions", transmissions);
            let attempt = (next_frame, sent[next_frame as usize]);
            if lost_frames.contains(&attempt) {
                frames.mark(next_frame, "rejected"); // it never arrives
            } else {
                frames.mark(next_frame, "frontier");
                channel.push(next_frame);
                channel_arrives.push_back(now + delay);
            }
            if deadline < 0 {
                deadline = now + timeout; // the timer runs for the oldest frame in flight
                t.set("timer", deadline);
            }
            next_frame += 1;
            frames.pointer("next", if next_frame < n { next_frame } else { -1 });
        }
    }
    t.note(format!("All {n} frames delivered in {now} ticks with {transmissions} transmissions"));
    (delivered.as_str().to_string(), transmissions)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "In flight");
    t.legend("done", "Acknowledged");
    t.legend("rejected", "Lost");
    let lost_frames: Vec<(i64, i64)> =
        input["lost_frames"].as_array().iter().map(|lost| (lost[0].as_i64(), lost[1].as_i64())).collect();
    go_back_n(
        input["data"].as_str(),
        input["window"].as_i64(),
        input["delay"].as_i64(),
        input["timeout"].as_i64(),
        &lost_frames,
        &input["lost_acks"].as_i64_vec(),
        t,
    );
}
