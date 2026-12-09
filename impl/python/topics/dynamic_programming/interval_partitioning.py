"""Interval partitioning: put every lecture in a room using as few rooms as possible."""

from algoviz import Tracer

FROM, TO, ROOM = 0, 1, 2  # the columns of the table


def name(k: int) -> str:
    """Lectures are named A, B, C, ... in input order."""
    return chr(ord("A") + k)


def partition(starts: list[int], finishes: list[int], t: Tracer) -> list[int]:
    """Give each lecture a room, numbered from 1, so that no two lectures in a room overlap.
    Return the room of each lecture in input order.

    There is at least one lecture, and every lecture finishes after it starts. A room is free
    again at the moment its lecture finishes."""
    n = len(starts)
    order = sorted(range(n), key=lambda k: starts[k])  # earliest start first; ties stay in input order
    lectures = t.table("lectures", [name(k) for k in order], ["from", "to", "room"])
    # The timetable draws each lecture as a bar from its start to its finish. Waiting lectures sit
    # one to a line, in table order; a lecture moves up to the line of its room when it gets one.
    # Room r is line r from the top, and no more rooms are open than lectures have been placed,
    # so the rooms never reach a lecture that is still waiting.
    timetable = t.plane("timetable", {"x_min": 0, "x_max": max(finishes), "y_min": 0, "y_max": n + 1,
                                      "x_label": "time"})
    for row in range(n):
        lectures.set(row, FROM, starts[order[row]])
        lectures.set(row, TO, finishes[order[row]])
        line = float(n - row)
        timetable.add(float(starts[order[row]]), line, name(order[row]))  # point number `row`
        timetable.path(name(order[row]), [(float(starts[order[row]]), line), (float(finishes[order[row]]), line)])
    rooms = t.priority_queue("rooms")  # each room in use, by the time it becomes free

    room_of = [0] * n
    opened = 0
    for row in range(n):
        start = lectures.get(row, FROM)
        finish = lectures.get(row, TO)
        if not rooms.empty() and rooms.min_priority() <= start:
            room = rooms.pop()  # the room that is free soonest is free already
        else:
            opened += 1  # every room is busy at this start time: open another
            room = opened
            t.set("rooms", opened)
        rooms.push(room, finish)
        lectures.set(row, ROOM, room)
        room_of[order[row]] = room
        line = float(n + 1 - room)
        timetable.move(row, float(start), line)
        timetable.group(row, room - 1)
        timetable.path(name(order[row]), [(float(start), line), (float(finish), line)], state="path")
    return room_of


def run(input: dict, t: Tracer) -> None:
    partition(input["starts"], input["finishes"], t)
