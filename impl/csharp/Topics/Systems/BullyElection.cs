// Bully leader election: every process has a distinct id, and the live process with the highest id
// should be coordinator. A process that finds the coordinator gone sends an election message to every
// process with a higher id. Any of them that is alive answers, which tells the sender to stand aside,
// and holds an election of its own. A process that hears no answer before its timeout has the highest
// live id: it becomes coordinator and announces it to everyone below.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class BullyElection
{
    private enum State { Idle, Electing, Waiting, Coordinator, Down }

    private enum Kind { Election, Answer, Announce }

    private static readonly string[] KindNames = ["election", "answer", "coordinator"];

    private sealed record Message(Kind Kind, int Sender, int Receiver, int Arrives);

    /// <summary>A process goes down at tick Down and comes back at tick Up, or never if Up is -1.</summary>
    public sealed record Crash(int Process, int Down, int Up);

    /// <summary>A process finds the coordinator gone at tick At.</summary>
    public sealed record Detection(int Process, int At);

    public sealed class Bully
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly Prng _prng;
        private readonly int _delay; // a message takes 1 .. delay ticks
        private readonly int _timeout; // how long to wait for an answer: at least a round trip, 2 * delay
        private readonly int _n; // process p has id p + 1
        private int _now;
        private readonly State[] _state;
        private readonly int[] _coordinator; // whom each process takes to be coordinator
        private readonly int[] _deadline;
        private List<Message> _inFlight = []; // in the order they were sent

        public Bully(TracedGraph g, Tracer t, Prng prng, int delay, int timeout)
        {
            _g = g;
            _t = t;
            _prng = prng;
            _delay = delay;
            _timeout = timeout;
            _n = g.Size;
            _state = new State[_n];
            _coordinator = Enumerable.Repeat(_n - 1, _n).ToArray();
            _deadline = Enumerable.Repeat(-1, _n).ToArray();
            for (int p = 0; p < _n; p++)
            {
                g.SetValue(p, _n); // everyone starts out following the highest id
            }
            _state[_n - 1] = State.Coordinator;
            g.MarkNode(_n - 1, "done");
        }

        private void Send(Kind kind, int sender, int receiver)
        {
            int arrives = _now + 1 + _prng.NextInt(_delay);
            _inFlight.Add(new Message(kind, sender, receiver, arrives));
            _g.LabelEdge(sender, receiver, KindNames[(int)kind]);
        }

        /// <summary>Label the link between u and v with the oldest message still on it, if any.</summary>
        private void ShowLink(int u, int v)
        {
            foreach (Message m in _inFlight)
            {
                if ((m.Sender == u && m.Receiver == v) || (m.Sender == v && m.Receiver == u))
                {
                    _g.LabelEdge(u, v, KindNames[(int)m.Kind]);
                    return;
                }
            }
            _g.LabelEdge(u, v, null);
        }

        /// <summary>Challenge every process with a higher id, and wait for an answer.</summary>
        private void StartElection(int p)
        {
            _state[p] = State.Electing;
            _g.MarkNode(p, "frontier");
            _deadline[p] = _now + _timeout;
            for (int q = p + 1; q < _n; q++)
            {
                Send(Kind.Election, p, q);
            }
        }

        private void BecomeCoordinator(int p)
        {
            _state[p] = State.Coordinator;
            _deadline[p] = -1;
            _coordinator[p] = p;
            _g.MarkNode(p, "done");
            _g.SetValue(p, p + 1);
            for (int q = 0; q < p; q++)
            {
                Send(Kind.Announce, p, q);
            }
        }

        private void Deliver(Message m)
        {
            ShowLink(m.Sender, m.Receiver);
            int r = m.Receiver;
            if (_state[r] == State.Down)
            {
                return; // lost: nobody is listening
            }
            _g.Inspect(m.Sender, r);
            if (m.Kind == Kind.Election)
            {
                Send(Kind.Answer, r, m.Sender); // "I am alive and outrank you"
                if (_state[r] is State.Idle or State.Coordinator)
                {
                    StartElection(r);
                }
            }
            else if (m.Kind == Kind.Answer)
            {
                if (_state[r] == State.Electing)
                {
                    _state[r] = State.Waiting; // someone higher is alive: wait for its announcement
                    _g.MarkNode(r, "visited");
                    _deadline[r] = _now + 2 * _timeout; // the winner's own timeout and a round trip
                }
            }
            else
            {
                if (m.Sender < r)
                {
                    if (_state[r] is State.Idle or State.Coordinator)
                    {
                        _t.Note($"{_g.Label(m.Sender)} claims to be coordinator, but {_g.Label(r)} has a higher id and challenges it");
                        StartElection(r);
                    }
                    return;
                }
                _state[r] = State.Idle;
                _deadline[r] = -1;
                _coordinator[r] = m.Sender;
                _g.MarkNode(r, "idle");
                _g.SetValue(r, m.Sender + 1);
            }
        }

        /// <summary>Is there anything to see at this tick: a message arriving, a timer firing, a crash?</summary>
        private bool Busy(IReadOnlyList<Crash> crashes, IReadOnlyList<Detection> detections)
        {
            if (_inFlight.Any(m => m.Arrives == _now) || _deadline.Contains(_now))
            {
                return true;
            }
            return crashes.Any(c => c.Down == _now || c.Up == _now) || detections.Any(d => d.At == _now);
        }

        /// <summary>One unit of time: crashes and restarts, then processes that notice the coordinator is
        /// gone, then messages that arrive, then timers that run out.</summary>
        public void Tick(IReadOnlyList<Crash> crashes, IReadOnlyList<Detection> detections)
        {
            _now++;
            if (Busy(crashes, detections))
            {
                _t.Set("time", _now);
            }
            foreach (Crash crash in crashes)
            {
                if (crash.Down == _now)
                {
                    _state[crash.Process] = State.Down;
                    _deadline[crash.Process] = -1;
                    _g.MarkNode(crash.Process, "rejected");
                    _t.Note($"{_g.Label(crash.Process)} crashes");
                }
                else if (crash.Up == _now)
                {
                    _t.Note($"{_g.Label(crash.Process)} restarts and holds an election at once");
                    StartElection(crash.Process);
                }
            }
            foreach (Detection detection in detections)
            {
                if (detection.At == _now && _state[detection.Process] == State.Idle)
                {
                    _t.Note($"{_g.Label(detection.Process)} gets no reply from coordinator " +
                            $"{_g.Label(_coordinator[detection.Process])} and starts an election");
                    StartElection(detection.Process);
                }
            }
            var arriving = _inFlight.Where(m => m.Arrives == _now).ToList();
            _inFlight = _inFlight.Where(m => m.Arrives != _now).ToList();
            foreach (Message m in arriving)
            {
                Deliver(m);
            }
            for (int p = 0; p < _n; p++)
            {
                if (_deadline[p] != _now)
                {
                    continue;
                }
                if (_state[p] == State.Electing)
                {
                    _t.Note($"No answer reached {_g.Label(p)} within {_timeout} ticks: no live process outranks it, so it is coordinator");
                    BecomeCoordinator(p);
                }
                else if (_state[p] == State.Waiting)
                {
                    _t.Note($"{_g.Label(p)} was answered but never told who won: the process above it must have failed, so it starts again");
                    StartElection(p);
                }
            }
        }
    }

    /// <summary>Run the processes for the given number of ticks and return them.</summary>
    public static Bully Elect(TracedGraph g, Tracer t, ulong seed, int delay, int timeout, int ticks,
        IReadOnlyList<Crash> crashes, IReadOnlyList<Detection> detections)
    {
        var bully = new Bully(g, t, new Prng(seed), delay, timeout);
        for (int k = 0; k < ticks; k++)
        {
            bully.Tick(crashes, detections);
        }
        return bully;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Electing");
        t.Legend("visited", "Outranked");
        t.Legend("done", "Coordinator");
        t.Legend("rejected", "Down");
        TracedGraph g = t.Graph("processes", input.GetProperty("graph"));
        var crashes = input.GetProperty("crashes").EnumerateArray()
            .Select(c => new Crash(c[0].GetInt32(), c[1].GetInt32(), c[2].GetInt32())).ToList();
        var detections = input.GetProperty("detections").EnumerateArray()
            .Select(d => new Detection(d[0].GetInt32(), d[1].GetInt32())).ToList();
        Elect(g, t, input.GetProperty("seed").GetUInt64(), input.GetProperty("delay").GetInt32(),
            input.GetProperty("timeout").GetInt32(), input.GetProperty("ticks").GetInt32(), crashes, detections);
    }
}
