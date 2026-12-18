// Continuous batching: an inference server runs a fixed number of requests side by side, one token
// for each of them per step. Static batching fills the slots once and admits nobody until the whole
// batch has finished, so a slot whose request ended early sits idle. Continuous batching gives a slot
// to the next waiting request in the step it becomes free.
//
// Nothing is generated here: a request is an arrival time and a number of output tokens, both made up.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class ContinuousBatching
{
    private const int Arrives = 0, Tokens = 1, Static = 2, Continuous = 3; // the rows of the requests table
    private static readonly string[] Rows = ["arrives", "tokens", "static latency", "continuous latency"];
    private const int Free = -1;

    public sealed record Request(int Arrives, int Tokens);

    /// <summary>total / count to one decimal place, written the same way in every language.</summary>
    public static string Tenths(int total, int count)
    {
        int scaled = (total * 10 + count / 2) / count;
        return $"{scaled / 10}.{scaled % 10}";
    }

    /// <summary>Run every request to its end. Returns each one's finishing step.</summary>
    public static int[] Serve(List<Request> requests, int slots, bool continuous,
        TracedGrid timeline, TracedQueue waiting, TracedGrid summary, Tracer t)
    {
        int n = requests.Count;
        int[] running = Enumerable.Repeat(Free, slots).ToArray(); // the request in each slot
        int[] left = requests.Select(request => request.Tokens).ToArray(); // tokens each request still has to write
        int[] finished = new int[n];
        int arrived = 0;
        int done = 0;
        int step = 0;
        while (done < n)
        {
            t.Set("step", step);
            while (arrived < n && requests[arrived].Arrives <= step)
            {
                waiting.Push(arrived + 1);
                arrived++;
            }

            // Admission. Static batching waits until every slot is free; continuous batching fills any free slot.
            bool batchOver = running.All(request => request == Free);
            for (int s = 0; s < slots; s++)
            {
                if (running[s] == Free && (continuous || batchOver) && !waiting.IsEmpty)
                {
                    running[s] = waiting.Pop() - 1;
                }
            }

            // One step of the model: every running request writes one token.
            for (int s = 0; s < slots; s++)
            {
                int request = running[s];
                if (request != Free)
                {
                    timeline.Set(s, step, request + 1);
                    left[request]--;
                    if (left[request] == 0)
                    {
                        timeline.Mark(s, step, "done");
                        finished[request] = step + 1;
                        done++;
                        summary.Set(continuous ? Continuous : Static, request, finished[request] - requests[request].Arrives);
                    }
                }
                else if (!waiting.IsEmpty)
                {
                    timeline.Mark(s, step, "rejected"); // a free slot while somebody waits
                }
            }
            for (int s = 0; s < slots; s++)
            {
                if (running[s] != Free && left[running[s]] == 0)
                {
                    running[s] = Free;
                }
            }
            step++;
        }
        return finished;
    }

    private static int TotalLatency(List<Request> requests, int[] finished) =>
        requests.Select((request, i) => finished[i] - request.Arrives).Sum();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Last token of a request");
        t.Legend("rejected", "Idle slot while a request waits");
        List<Request> requests = input.GetProperty("requests").EnumerateArray()
            .Select(item => new Request(item[0].GetInt32(), item[1].GetInt32())).ToList();
        int slots = input.GetProperty("slots").GetInt32();
        int n = requests.Count;
        List<string> numbers = Enumerable.Range(1, n).Select(i => i.ToString()).ToList();
        TracedGrid summary = t.Table("requests", Rows, numbers);
        for (int i = 0; i < n; i++)
        {
            summary.Set(Arrives, i, requests[i].Arrives);
            summary.Set(Tokens, i, requests[i].Tokens);
        }

        // A first run of each policy without drawing tells how many steps the timelines need.
        Tracer quiet = Tracer.None();
        List<string> slotNames = Enumerable.Range(1, slots).Select(s => $"slot {s}").ToList();
        List<string> longest = Enumerable.Repeat("", requests[n - 1].Arrives + requests.Sum(request => request.Tokens)).ToList();
        int horizon = 0;
        foreach (bool continuous in new[] { false, true })
        {
            int[] finished = Serve(requests, slots, continuous, quiet.Table("timeline", slotNames, longest),
                quiet.Queue("waiting"), quiet.Table("requests", Rows, numbers), quiet);
            horizon = Math.Max(horizon, finished.Max());
        }
        List<string> steps = Enumerable.Range(0, horizon).Select(c => c.ToString()).ToList();
        TracedQueue waiting = t.Queue("waiting");

        t.Note("Static batching: nobody is admitted until every request of the batch has finished");
        TracedGrid staticTimeline = t.Table("static", slotNames, steps);
        int[] fixedBatches = Serve(requests, slots, false, staticTimeline, waiting, summary, t);
        t.Set("static: all finished at", fixedBatches.Max());
        t.Set("static: mean latency", Tenths(TotalLatency(requests, fixedBatches), n));

        t.Note("Continuous batching: a free slot is filled in the same step");
        TracedGrid continuousTimeline = t.Table("continuous", slotNames, steps);
        int[] rolling = Serve(requests, slots, true, continuousTimeline, waiting, summary, t);
        t.Set("continuous: all finished at", rolling.Max());
        t.Set("continuous: mean latency", Tenths(TotalLatency(requests, rolling), n));
    }
}
