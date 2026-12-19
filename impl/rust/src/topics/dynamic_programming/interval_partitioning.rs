//! Interval partitioning: put every lecture in a room using as few rooms as possible.

use algoviz::prelude::*;

const FROM: usize = 0; // the columns of the table
const TO: usize = 1;
const ROOM: usize = 2;

/// Lectures are named A, B, C, ... in input order.
fn name(k: usize) -> String {
    ((b'A' + k as u8) as char).to_string()
}

/// Give each lecture a room, numbered from 1, so that no two lectures in a room overlap.
/// Return the room of each lecture in input order.
///
/// There is at least one lecture, and every lecture finishes after it starts. A room is free
/// again at the moment its lecture finishes.
fn partition(starts: &[i64], finishes: &[i64], t: &Tracer) -> Vec<i64> {
    let n = starts.len();
    let mut order: Vec<usize> = (0..n).collect();
    // Earliest start first; ties stay in input order.
    order.sort_by_key(|&i| starts[i]);
    let mut names = Vec::new();
    for &k in &order {
        names.push(name(k));
    }
    let mut lectures = t.table("lectures", &names, &["from", "to", "room"]);
    // The timetable draws each lecture as a bar from its start to its finish. Waiting lectures sit
    // one to a line, in table order; a lecture moves up to the line of its room when it gets one.
    // Room r is line r from the top, and no more rooms are open than lectures have been placed,
    // so the rooms never reach a lecture that is still waiting.
    let last = *finishes.iter().max().unwrap();
    let mut timetable = t.plane(
        "timetable",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(last)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(n + 1)),
            ("x_label", Json::from("time")),
        ]),
    );
    for row in 0..n {
        let k = order[row];
        lectures.set(row, FROM, starts[k]);
        lectures.set(row, TO, finishes[k]);
        let line = (n - row) as f64;
        timetable.add_with(starts[k], line, name(k).as_str(), "dot"); // point number `row`
        timetable.path(
            &name(k),
            &[(starts[k] as f64, line), (finishes[k] as f64, line)],
            false,
            None,
        );
    }
    let mut rooms = t.priority_queue::<i64>("rooms"); // each room in use, by the time it becomes free

    let mut room_of = vec![0; n];
    let mut opened = 0;
    for row in 0..n {
        let start = lectures.get(row, FROM);
        let finish = lectures.get(row, TO);
        let room;
        if !rooms.is_empty() && rooms.min_priority() <= start as f64 {
            room = rooms.pop(); // the room that is free soonest is free already
        } else {
            opened += 1; // every room is busy at this start time: open another
            room = opened;
            t.set("rooms", opened);
        }
        rooms.push(room, finish);
        lectures.set(row, ROOM, room);
        room_of[order[row]] = room;
        let line = (n as i64 + 1 - room) as f64;
        timetable.move_to(row, start, line);
        timetable.group(row, room - 1);
        timetable.path(
            &name(order[row]),
            &[(start as f64, line), (finish as f64, line)],
            false,
            "path",
        );
    }
    room_of
}

pub fn run(input: &Json, t: &Tracer) {
    partition(&input["starts"].as_i64_vec(), &input["finishes"].as_i64_vec(), t);
}
