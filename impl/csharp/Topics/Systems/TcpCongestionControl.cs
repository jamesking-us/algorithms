// TCP congestion control: the sender keeps a congestion window, cwnd, of segments it may have in
// flight in one round trip. Slow start doubles it every round trip until it reaches ssthresh;
// congestion avoidance then adds one segment a round trip. Three duplicate acknowledgements mean one
// segment was lost but later ones got through: Reno halves the window (fast recovery), Tahoe starts
// again from one. A timeout means nothing got through: back to one segment and slow start.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class TcpCongestionControl
{
    private const int Cwnd = 0, Ssthresh = 1; // the rows of the window table

    /// <summary>Run for rtts round trips and return the window used in each. The path drops segments when
    /// more than capacity are in flight; a timeout happens in the round trips listed in timeouts. variant
    /// is "reno" or "tahoe".</summary>
    public static List<int> CongestionControl(int rtts, int ssthresh, int capacity, IReadOnlyList<int> timeouts,
        string variant, Tracer t)
    {
        var columns = Enumerable.Range(1, rtts).Select(r => r.ToString()).ToList();
        TracedGrid window = t.Table("window", ["cwnd", "ssthresh"], columns);
        TracedPlot chart = t.Plot("congestion window", ["cwnd", "ssthresh"], "round trip", "segments");
        int cwnd = 1;
        var used = new List<int>();
        int sent = 0;
        bool avoiding = false; // in congestion avoidance rather than slow start
        for (int r = 1; r <= rtts; r++)
        {
            int column = r - 1;
            window.Set(Cwnd, column, cwnd);
            window.Set(Ssthresh, column, ssthresh);
            chart.Add("cwnd", r, cwnd);
            chart.Add("ssthresh", r, ssthresh);
            used.Add(cwnd);
            sent += cwnd;
            t.Set("segments sent", sent);
            if (timeouts.Contains(r))
            {
                window.Mark(Cwnd, column, "pivot");
                ssthresh = Math.Max(cwnd / 2, 2);
                t.Note($"Timeout in round trip {r}: no acknowledgements came back. ssthresh = {ssthresh}, " +
                       "and cwnd starts again from 1");
                cwnd = 1;
                avoiding = false;
            }
            else if (cwnd > capacity)
            {
                window.Mark(Cwnd, column, "rejected");
                ssthresh = Math.Max(cwnd / 2, 2);
                if (variant == "reno")
                {
                    t.Note($"{cwnd} segments overflow the path: three duplicate acknowledgements. " +
                           $"Fast recovery halves cwnd to ssthresh = {ssthresh}");
                    cwnd = ssthresh;
                    avoiding = true;
                }
                else
                {
                    t.Note($"{cwnd} segments overflow the path: three duplicate acknowledgements. " +
                           $"ssthresh = {ssthresh}, and Tahoe starts again from 1");
                    cwnd = 1;
                    avoiding = false;
                }
            }
            else if (cwnd < ssthresh)
            {
                window.Mark(Cwnd, column, "frontier");
                cwnd = Math.Min(2 * cwnd, ssthresh); // every acknowledgement adds a segment: doubling
            }
            else
            {
                window.Mark(Cwnd, column, "visited");
                if (!avoiding)
                {
                    t.Note($"cwnd has reached ssthresh = {ssthresh}: congestion avoidance adds one segment " +
                           "a round trip");
                    avoiding = true;
                }
                cwnd++;
            }
        }
        return used;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Slow start");
        t.Legend("visited", "Congestion avoidance");
        t.Legend("rejected", "Three duplicate acks");
        t.Legend("pivot", "Timeout");
        var timeouts = input.GetProperty("timeouts").EnumerateArray().Select(r => r.GetInt32()).ToList();
        CongestionControl(input.GetProperty("rtts").GetInt32(), input.GetProperty("ssthresh").GetInt32(),
            input.GetProperty("capacity").GetInt32(), timeouts, input.GetProperty("variant").GetString()!, t);
    }
}
