// Interval partitioning: put every lecture in a room using as few rooms as possible.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public final class IntervalPartitioning {
    private IntervalPartitioning() {}

    private static final int FROM = 0, TO = 1, ROOM = 2; // the columns of the table

    /** Lectures are named A, B, C, ... in input order. */
    public static String name(int k) {
        return String.valueOf((char) ('A' + k));
    }

    /**
     * Give each lecture a room, numbered from 1, so that no two lectures in a room overlap.
     * Return the room of each lecture in input order.
     *
     * <p>There is at least one lecture, and every lecture finishes after it starts. A room is free
     * again at the moment its lecture finishes.
     */
    public static int[] partition(int[] starts, int[] finishes, Tracer t) {
        int n = starts.length;
        List<Integer> order = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            order.add(k);
        }
        // Earliest start first; ties stay in input order, because List.sort is a stable sort.
        order.sort(Comparator.comparingInt(k -> starts[k]));
        List<String> names = new ArrayList<>();
        for (int k : order) {
            names.add(name(k));
        }
        TracedGrid lectures = t.table("lectures", names, List.of("from", "to", "room"));
        // The timetable draws each lecture as a bar from its start to its finish. Waiting lectures sit
        // one to a line, in table order; a lecture moves up to the line of its room when it gets one.
        // Room r is line r from the top, and no more rooms are open than lectures have been placed,
        // so the rooms never reach a lecture that is still waiting.
        int last = 0;
        for (int finish : finishes) {
            last = Math.max(last, finish);
        }
        TracedPlane timetable = t.plane("timetable", Json.parse("{\"x_min\": 0, \"x_max\": " + last
                + ", \"y_min\": 0, \"y_max\": " + (n + 1) + ", \"x_label\": \"time\"}"));
        for (int row = 0; row < n; row++) {
            int k = order.get(row);
            lectures.set(row, FROM, starts[k]);
            lectures.set(row, TO, finishes[k]);
            double line = n - row;
            timetable.add(starts[k], line, name(k), "dot"); // point number `row`
            timetable.path(name(k), List.of(new double[] {starts[k], line}, new double[] {finishes[k], line}), false, null);
        }
        TracedPriorityQueue rooms = t.priorityQueue("rooms"); // each room in use, by the time it becomes free

        int[] roomOf = new int[n];
        int opened = 0;
        for (int row = 0; row < n; row++) {
            int start = lectures.get(row, FROM);
            int finish = lectures.get(row, TO);
            int room;
            if (!rooms.isEmpty() && rooms.minPriority() <= start) {
                room = rooms.pop(); // the room that is free soonest is free already
            } else {
                opened++; // every room is busy at this start time: open another
                room = opened;
                t.set("rooms", opened);
            }
            rooms.push(room, finish);
            lectures.set(row, ROOM, room);
            roomOf[order.get(row)] = room;
            double line = n + 1 - room;
            timetable.move(row, start, line);
            timetable.group(row, room - 1);
            timetable.path(name(order.get(row)), List.of(new double[] {start, line}, new double[] {finish, line}), false,
                    "path");
        }
        return roomOf;
    }

    public static void run(Json input, Tracer t) {
        partition(input.get("starts").asIntArray(), input.get("finishes").asIntArray(), t);
    }
}
