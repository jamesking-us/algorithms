// Disk scheduling: the head of a disk serves a queue of cylinder requests. FCFS takes them in the
// order they came, SSTF always the nearest, SCAN sweeps to the end of the disk and back like an
// elevator, and C-SCAN sweeps one way only, jumping back to the start for the next sweep.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class ElevatorDiskScheduling
{
    public static readonly string[] Policies = ["FCFS", "SSTF", "SCAN", "C-SCAN"];
    private const int Up = 1, Down = -1, Either = 0;

    /// <summary>The waiting request closest to the head, looking only up, only down or either way.
    /// Ties go to the request that came first. -1 if there is none.</summary>
    private static int Nearest(TracedArray queue, bool[] served, int head, int direction)
    {
        int best = -1;
        int bestDistance = 0;
        for (int i = 0; i < queue.Length; i++)
        {
            if (served[i])
            {
                continue;
            }
            int cylinder = queue.Get(i);
            if ((direction == Up && cylinder < head) || (direction == Down && cylinder > head))
            {
                continue;
            }
            int distance = Math.Abs(cylinder - head);
            if (best < 0 || distance < bestDistance)
            {
                best = i;
                bestDistance = distance;
            }
        }
        return best;
    }

    /// <summary>Serve every request under one policy, plotting the head's cylinder against the
    /// distance it has travelled. Return the total seek distance.</summary>
    private static int Serve(string policy, TracedArray queue, int cylinders, int start, int direction, TracedPlot chart, Tracer t)
    {
        int n = queue.Length;
        bool[] served = new bool[n];
        int head = start;
        int moved = 0;
        chart.Add(policy, moved, head);
        int left = n;
        int fcfsNext = 0;
        while (left > 0)
        {
            int k;
            if (policy == "FCFS")
            {
                k = fcfsNext;
                queue.Get(k);
                fcfsNext++;
            }
            else if (policy == "SSTF")
            {
                k = Nearest(queue, served, head, Either);
            }
            else
            {
                k = Nearest(queue, served, head, direction);
            }
            if (k < 0)
            {
                // Nothing is left ahead: run on to the edge of the disk.
                int edge = direction == Up ? cylinders - 1 : 0;
                moved += Math.Abs(edge - head);
                head = edge;
                chart.Add(policy, moved, head);
                if (policy == "SCAN")
                {
                    t.Note($"SCAN: no request left ahead, so the head runs on to cylinder {edge} and turns round");
                    direction = -direction;
                }
                else
                {
                    int other = direction == Up ? 0 : cylinders - 1;
                    t.Note($"C-SCAN: the head runs on to cylinder {edge} and returns to cylinder {other} without serving");
                    moved += Math.Abs(other - head);
                    head = other;
                    chart.Add(policy, moved, head);
                }
                continue;
            }
            int cylinder = queue.Peek(k);
            moved += Math.Abs(cylinder - head);
            head = cylinder;
            served[k] = true;
            left--;
            queue.Mark(k, "done");
            chart.Add(policy, moved, head);
        }
        t.Set($"{policy} seek", moved);
        return moved;
    }

    /// <summary>Run the four policies on the same queue. Return each one's total seek distance.</summary>
    public static List<int> Compare(IReadOnlyList<int> requests, int cylinders, int start, int direction, Tracer t)
    {
        TracedArray queue = t.Array("requests", requests);
        TracedPlot chart = t.Plot("head", Policies, "distance travelled", "cylinder");
        string[] explanations =
        [
            "First come, first served: the requests in the order they came",
            "Shortest seek time first: always the nearest request, in either direction",
            "SCAN: keep moving one way, serving what is passed, to the end of the disk; then turn",
            "C-SCAN: serve in one direction only; from the end, return to the other end without serving",
        ];
        var seeks = new List<int>();
        for (int p = 0; p < Policies.Length; p++)
        {
            if (p > 0)
            {
                for (int i = 0; i < queue.Length; i++)
                {
                    queue.Mark(i, "idle"); // every request waits again
                }
            }
            t.Note(explanations[p]);
            seeks.Add(Serve(Policies[p], queue, cylinders, start, direction, chart, t));
        }
        return seeks;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Served");
        int direction = input.GetProperty("direction").GetString() == "up" ? Up : Down;
        var requests = input.GetProperty("requests").EnumerateArray().Select(r => r.GetInt32()).ToList();
        Compare(requests, input.GetProperty("cylinders").GetInt32(), input.GetProperty("head").GetInt32(), direction, t);
    }
}
