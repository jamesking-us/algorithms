// Interval partitioning: put every lecture in a room using as few rooms as possible.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class IntervalPartitioning
{
    private const int From = 0, To = 1, Room = 2; // the columns of the table

    /// <summary>Lectures are named A, B, C, ... in input order.</summary>
    public static string Name(int k) => ((char)('A' + k)).ToString();

    /// <summary>
    /// Give each lecture a room, numbered from 1, so that no two lectures in a room overlap.
    /// Return the room of each lecture in input order.
    /// There is at least one lecture, and every lecture finishes after it starts. A room is free
    /// again at the moment its lecture finishes.
    /// </summary>
    public static int[] Partition(int[] starts, int[] finishes, Tracer t)
    {
        int n = starts.Length;
        // Earliest start first; ties stay in input order, because OrderBy is a stable sort.
        int[] order = Enumerable.Range(0, n).OrderBy(k => starts[k]).ToArray();
        TracedGrid lectures = t.Table("lectures", order.Select(Name).ToList(), ["from", "to", "room"]);
        // The timetable draws each lecture as a bar from its start to its finish. Waiting lectures sit
        // one to a line, in table order; a lecture moves up to the line of its room when it gets one.
        // Room r is line r from the top, and no more rooms are open than lectures have been placed,
        // so the rooms never reach a lecture that is still waiting.
        TracedPlane timetable = t.Plane("timetable", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = finishes.Max(), y_min = 0, y_max = n + 1, x_label = "time" }));
        for (int row = 0; row < n; row++)
        {
            int k = order[row];
            lectures.Set(row, From, starts[k]);
            lectures.Set(row, To, finishes[k]);
            double y = n - row;
            timetable.Add(starts[k], y, Name(k)); // point number `row`
            timetable.Path(Name(k), [(starts[k], y), (finishes[k], y)]);
        }
        TracedPriorityQueue rooms = t.PriorityQueue("rooms"); // each room in use, by the time it becomes free

        int[] roomOf = new int[n];
        int opened = 0;
        for (int row = 0; row < n; row++)
        {
            int start = lectures.Get(row, From);
            int finish = lectures.Get(row, To);
            int room;
            if (!rooms.IsEmpty && rooms.MinPriority <= start)
            {
                room = rooms.Pop(); // the room that is free soonest is free already
            }
            else
            {
                opened++; // every room is busy at this start time: open another
                room = opened;
                t.Set("rooms", opened);
            }
            rooms.Push(room, finish);
            lectures.Set(row, Room, room);
            roomOf[order[row]] = room;
            double line = n + 1 - room;
            timetable.Move(row, start, line);
            timetable.Group(row, room - 1);
            timetable.Path(Name(order[row]), [(start, line), (finish, line)], state: "path");
        }
        return roomOf;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Partition(Integers(input.GetProperty("starts")), Integers(input.GetProperty("finishes")), t);

    private static int[] Integers(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToArray();
}
