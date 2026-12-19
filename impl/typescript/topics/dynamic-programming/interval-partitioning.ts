// Interval partitioning: put every lecture in a room using as few rooms as possible.
import type { Tracer } from '#algoviz';

const FROM = 0; // the columns of the table
const TO = 1;
const ROOM = 2;

/** Lectures are named A, B, C, ... in input order. */
function name(k: number): string {
  return String.fromCharCode('A'.charCodeAt(0) + k);
}

/**
 * Give each lecture a room, numbered from 1, so that no two lectures in a room overlap.
 * Return the room of each lecture in input order.
 *
 * There is at least one lecture, and every lecture finishes after it starts. A room is free
 * again at the moment its lecture finishes.
 */
export function partition(starts: number[], finishes: number[], t: Tracer): number[] {
  const n = starts.length;
  const order = [...starts.keys()].sort((x, y) => starts[x] - starts[y]); // earliest start first; ties stay in input order
  const lectures = t.table('lectures', order.map(name), ['from', 'to', 'room']);
  // The timetable draws each lecture as a bar from its start to its finish. Waiting lectures sit
  // one to a line, in table order; a lecture moves up to the line of its room when it gets one.
  // Room r is line r from the top, and no more rooms are open than lectures have been placed,
  // so the rooms never reach a lecture that is still waiting.
  const timetable = t.plane('timetable', { x_min: 0, x_max: Math.max(...finishes), y_min: 0, y_max: n + 1, x_label: 'time' });
  for (let row = 0; row < n; row++) {
    lectures.set(row, FROM, starts[order[row]]);
    lectures.set(row, TO, finishes[order[row]]);
    const line = n - row;
    timetable.add(starts[order[row]], line, name(order[row])); // point number `row`
    timetable.path(name(order[row]), [[starts[order[row]], line], [finishes[order[row]], line]]);
  }
  const rooms = t.priorityQueue('rooms'); // each room in use, by the time it becomes free

  const roomOf = new Array<number>(n).fill(0);
  let opened = 0;
  for (let row = 0; row < n; row++) {
    const start = lectures.get(row, FROM);
    const finish = lectures.get(row, TO);
    let room: number;
    if (!rooms.empty() && rooms.minPriority() <= start) {
      room = rooms.pop(); // the room that is free soonest is free already
    } else {
      opened++; // every room is busy at this start time: open another
      room = opened;
      t.set('rooms', opened);
    }
    rooms.push(room, finish);
    lectures.set(row, ROOM, room);
    roomOf[order[row]] = room;
    const line = n + 1 - room;
    timetable.move(row, start, line);
    timetable.group(row, room - 1);
    timetable.path(name(order[row]), [[start, line], [finish, line]], false, 'path');
  }
  return roomOf;
}

export function run(input: { starts: number[]; finishes: number[] }, t: Tracer): void {
  partition(input.starts, input.finishes, t);
}
