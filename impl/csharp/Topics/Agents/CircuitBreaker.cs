// Circuit breaker: a guard in front of a tool that may be down. While closed it lets calls through and
// counts failures in a row; at a threshold it opens, and calls fail at once without touching the tool;
// after a cool-down it goes half-open and lets a single probe through, which closes it on success and
// opens it again on failure. The tool is a stand-in: a script says in which steps it is down, and a
// failed call costs a fixed timeout.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class CircuitBreaker
{
    public enum State { Closed, Open, HalfOpen }

    private const int Tool = 0, BreakerRow = 1, Call = 2, Failures = 3; // the rows of the timeline

    private static string NameOf(State state) =>
        state == State.Closed ? "closed" : state == State.Open ? "open" : "half-open";

    /// <summary>A stand-in for calling a remote tool: it fails in every step the script marks as down,
    /// and otherwise in `flake` percent of calls.</summary>
    public static bool FlakyTool(int[] health, int step, int flake, Prng prng)
    {
        if (health[step] == 0)
        {
            return false;
        }
        if (flake > 0 && prng.NextInt(100) < flake)
        {
            return false;
        }
        return true;
    }

    /// <summary>`threshold` failures in a row open the breaker; an open breaker waits `cooldown` steps
    /// before it lets a probe through.</summary>
    public sealed class Breaker
    {
        private readonly Tracer _t;
        private readonly int _threshold;
        private readonly int _cooldown;
        private int _openedAt;

        public Breaker(Tracer t, int threshold, int cooldown)
        {
            _t = t;
            _threshold = threshold;
            _cooldown = cooldown;
            t.Set("breaker", NameOf(State.Closed));
        }

        public State State { get; private set; } = State.Closed;
        public int Failures { get; private set; } // in a row

        /// <summary>May a call go to the tool now? An open breaker turns half-open once the cool-down is
        /// over.</summary>
        public bool Allows(int now)
        {
            if (State == State.Open && now - _openedAt > _cooldown)
            {
                Move(State.HalfOpen);
            }
            return State != State.Open;
        }

        /// <summary>Take note of how a call that reached the tool ended.</summary>
        public void Record(bool succeeded, int now)
        {
            if (succeeded)
            {
                Failures = 0;
                if (State == State.HalfOpen)
                {
                    Move(State.Closed);
                }
                return;
            }
            Failures++;
            if (State == State.HalfOpen || Failures >= _threshold)
            {
                _openedAt = now;
                Move(State.Open);
            }
        }

        private void Move(State state)
        {
            State = state;
            _t.Set("breaker", NameOf(state));
        }
    }

    /// <summary>Make one call in every step. Return what happened to each ("ok", "fail", or "fast" for a
    /// call the breaker turned away), how many calls reached the tool, how many of those failed, and the
    /// time spent waiting for failures.</summary>
    public static (List<string> Outcomes, int Reached, int Failed, int Waited) CallTool(TracedGrid timeline, Tracer t,
        Breaker? breaker, int[] health, int flake, int timeout, Prng prng)
    {
        var outcomes = new List<string>();
        int reached = 0;
        int failed = 0;
        int waited = 0;
        int failures = 0; // in a row, for the run without a breaker
        for (int step = 0; step < health.Length; step++)
        {
            if (breaker != null)
            {
                bool allowed = breaker.Allows(step);
                State state = breaker.State;
                timeline.SetText(BreakerRow, step, state == State.Closed ? "C" : state == State.Open ? "O" : "H");
                if (state != State.Closed)
                {
                    timeline.Mark(BreakerRow, step, state == State.Open ? "frontier" : "active");
                }
                if (!allowed)
                {
                    outcomes.Add("fast");
                    timeline.SetText(Call, step, "fast");
                    timeline.Mark(Call, step, "visited");
                    continue;
                }
            }
            bool succeeded = FlakyTool(health, step, flake, prng);
            reached++;
            t.Set("calls that reached the tool", reached);
            if (succeeded)
            {
                failures = 0;
                outcomes.Add("ok");
                timeline.SetText(Call, step, "ok");
                timeline.Mark(Call, step, "done");
            }
            else
            {
                failures++;
                failed++;
                waited += timeout;
                outcomes.Add("fail");
                timeline.SetText(Call, step, "fail");
                timeline.Mark(Call, step, "rejected");
                t.Set("time spent waiting", waited);
            }
            if (breaker != null)
            {
                breaker.Record(succeeded, step);
                failures = breaker.Failures;
            }
            timeline.Set(Failures, step, failures);
        }
        return (outcomes, reached, failed, waited);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Tool is down");
        t.Legend("frontier", "Breaker open");
        t.Legend("active", "Half-open: one probe");
        t.Legend("done", "Served");
        t.Legend("rejected", "Failed after a timeout");
        t.Legend("visited", "Turned away at once");
        int[] health = input.GetProperty("health").EnumerateArray().Select(up => up.GetInt32()).ToArray();
        int steps = health.Length;
        int threshold = input.GetProperty("threshold").GetInt32();
        int timeout = input.GetProperty("timeout").GetInt32();
        TracedGrid timeline = t.Table("calls", ["tool up", "breaker", "call", "failures in a row"],
            Enumerable.Range(0, steps).Select(step => step.ToString()).ToList());
        for (int step = 0; step < steps; step++)
        {
            timeline.Set(Tool, step, health[step]);
            if (health[step] == 0)
            {
                timeline.Mark(Tool, step, "target");
            }
        }
        Breaker? breaker = threshold > 0 ? new Breaker(t, threshold, input.GetProperty("cooldown").GetInt32()) : null;
        t.Set("calls that reached the tool", 0);
        t.Set("time spent waiting", 0);
        var (_, reached, failed, waited) = CallTool(timeline, t, breaker, health, input.GetProperty("flake").GetInt32(),
            timeout, new Prng(input.GetProperty("seed").GetUInt64()));
        if (breaker == null)
        {
            t.Note($"With no breaker all {steps} calls reached the tool: {failed} failed, each after a timeout of "
                + $"{timeout}, {waited} in all");
        }
        else
        {
            t.Note($"The breaker turned away {steps - reached} of {steps} calls at once. {reached} reached the tool and "
                + $"{failed} of those failed, costing {waited} in timeouts");
        }
    }
}
