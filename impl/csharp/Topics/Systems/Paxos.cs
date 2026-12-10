// Paxos, single decree: proposers get a majority of acceptors to agree on one value, even when
// proposals compete and messages are slow. In phase 1 a proposer picks a proposal number and asks the
// acceptors to promise to ignore anything numbered lower; each promise reports the proposal the acceptor
// last accepted. With promises from a majority, in phase 2 the proposer asks them to accept its number
// with a value: the value of the highest-numbered proposal reported, or its own if none was. A value
// accepted by a majority is chosen, and every later proposal carries it.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class Paxos
{
    private enum Phase { Idle, Preparing, Accepting, BackingOff, Learned } // what a proposer is doing

    private enum Kind { Prepare, Promise, Accept, Accepted, Reject }

    private const int Number = 0, Promises = 1, Accepts = 2, Value = 3; // the columns of the proposers table
    private const int Promised = 0, AcceptedNumber = 1, AcceptedValue = 2; // the columns of the acceptors table

    /// <summary>A message about proposal Number. Value is the value to accept, or in a promise the value
    /// already accepted; Other is, in a promise, the number already accepted, in a rejection the number
    /// promised.</summary>
    private sealed record Message(Kind Kind, int Proposer, int Acceptor, int Number, int Value, int Other, int Arrives)
    {
        public string Text() => Kind switch
        {
            Kind.Prepare => $"prepare {Number}",
            Kind.Promise => $"promise {Number}" + (Other > 0 ? $" [{Other}: {Value}]" : ""),
            Kind.Accept => $"accept {Number}: {Value}",
            Kind.Accepted => $"accepted {Number}",
            _ => $"reject {Number} < {Other}",
        };
    }

    public sealed class Cluster
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly int _proposers; // nodes 0 .. proposers - 1 propose; the rest accept
        private readonly int _acceptors;
        private readonly int[] _own; // the value each proposer would like chosen
        private readonly int[][] _delays; // delays[p][a]: ticks a message takes between proposer p and acceptor a
        private readonly int[] _retry; // ticks a rejected proposer waits before it tries a higher number
        private readonly int[] _down; // acceptors that have crashed: messages to them are lost
        private int _now;
        private readonly Phase[] _phase;
        private readonly int[] _number;
        private readonly int[] _highestSeen; // the highest number it has heard of
        private readonly int[] _best; // the highest accepted number reported in promises this round
        private readonly int[] _retryAt;
        private List<Message> _inFlight = []; // in the order they were sent
        private readonly TracedGrid _ptable;
        private readonly TracedGrid _atable;

        public int Majority { get; }

        public int Chosen { get; private set; } // the chosen value once a proposer has learned it; values are positive

        public Cluster(TracedGraph g, Tracer t, int[] values, int[][] delays, int[] retry, int[] down)
        {
            _g = g;
            _t = t;
            _proposers = values.Length;
            _acceptors = g.Size - _proposers;
            Majority = _acceptors / 2 + 1;
            _own = values;
            _delays = delays;
            _retry = retry;
            _down = down;
            _phase = new Phase[_proposers];
            _number = new int[_proposers];
            _highestSeen = new int[_proposers];
            _best = new int[_proposers];
            _retryAt = Enumerable.Repeat(-1, _proposers).ToArray();
            _ptable = t.Table("proposers", Enumerable.Range(0, _proposers).Select(g.Label).ToList(),
                ["number", "promises", "accepts", "value"]);
            // What each acceptor has promised and accepted; an empty cell reads as 0, nothing yet.
            _atable = t.Table("acceptors", Enumerable.Range(_proposers, _acceptors).Select(g.Label).ToList(),
                ["promised", "accepted", "value"]);
            foreach (int a in down)
            {
                g.MarkNode(_proposers + a, "pivot");
            }
        }

        private void Send(Kind kind, int p, int a, int number, int value, int other)
        {
            var m = new Message(kind, p, a, number, value, other, _now + _delays[p][a]);
            _inFlight.Add(m);
            _g.LabelEdge(p, _proposers + a, m.Text());
        }

        /// <summary>Label the link between p and a with the oldest message still on it, if any.</summary>
        private void ShowLink(int p, int a)
        {
            foreach (Message m in _inFlight)
            {
                if (m.Proposer == p && m.Acceptor == a)
                {
                    _g.LabelEdge(p, _proposers + a, m.Text());
                    return;
                }
            }
            _g.LabelEdge(p, _proposers + a, null);
        }

        /// <summary>Phase 1: take a number higher than any seen, and ask every acceptor for a promise.</summary>
        private void Prepare(int p)
        {
            int n = p + 1;
            while (n <= _highestSeen[p])
            {
                n += _proposers; // proposer p owns the numbers p + 1, p + 1 + proposers, ...
            }
            _number[p] = n;
            _highestSeen[p] = n;
            _phase[p] = Phase.Preparing;
            _best[p] = 0;
            _ptable.Set(p, Number, n);
            _ptable.Set(p, Promises, 0);
            _ptable.Clear(p, Accepts);
            _ptable.Clear(p, Value);
            _g.MarkNode(p, "frontier");
            _t.Note($"{_g.Label(p)} starts proposal {n}: it asks the acceptors to promise to ignore any proposal numbered below {n}");
            for (int a = 0; a < _acceptors; a++)
            {
                Send(Kind.Prepare, p, a, n, 0, 0);
            }
        }

        private void OnPrepare(Message m)
        {
            int a = m.Acceptor;
            int promised = _atable.Get(a, Promised);
            if (m.Number > promised)
            {
                _atable.Set(a, Promised, m.Number);
                int accepted = _atable.Get(a, AcceptedNumber);
                int value = _atable.Get(a, AcceptedValue);
                if (accepted == 0)
                {
                    _g.MarkNode(_proposers + a, "visited");
                }
                Send(Kind.Promise, m.Proposer, a, m.Number, value, accepted);
            }
            else
            {
                Send(Kind.Reject, m.Proposer, a, m.Number, 0, promised);
            }
        }

        private void OnPromise(Message m)
        {
            int p = m.Proposer;
            if (_phase[p] != Phase.Preparing || m.Number != _number[p])
            {
                return; // a late reply to a round it has left
            }
            int promises = _ptable.Get(p, Promises) + 1;
            _ptable.Set(p, Promises, promises);
            if (m.Other > _best[p]) // the acceptor had accepted something: remember the highest such
            {
                _best[p] = m.Other;
                _ptable.Set(p, Value, m.Value);
            }
            if (promises < Majority)
            {
                return;
            }
            // Phase 2: propose the value of the highest-numbered proposal reported, or our own.
            string name = _g.Label(p);
            if (_best[p] == 0)
            {
                _ptable.Set(p, Value, _own[p]);
                _t.Note($"{name} has promises from a majority, and none of them has accepted anything: it may propose its own value, {_own[p]}");
            }
            else
            {
                int reported = _ptable.Value(p, Value);
                _t.Note($"{name} has promises from a majority. The highest proposal they report as accepted " +
                        $"is {_best[p]} with value {reported}, so {name} must propose {reported}, not a value " +
                        "of its own");
            }
            int proposed = _ptable.Get(p, Value);
            _phase[p] = Phase.Accepting;
            _ptable.Set(p, Accepts, 0);
            _g.MarkNode(p, "active");
            for (int a = 0; a < _acceptors; a++)
            {
                Send(Kind.Accept, p, a, _number[p], proposed, 0);
            }
        }

        private void OnAccept(Message m)
        {
            int a = m.Acceptor;
            int promised = _atable.Get(a, Promised);
            if (m.Number >= promised)
            {
                _atable.Set(a, Promised, m.Number);
                _atable.Set(a, AcceptedNumber, m.Number);
                _atable.Set(a, AcceptedValue, m.Value);
                _g.MarkNode(_proposers + a, "path");
                Send(Kind.Accepted, m.Proposer, a, m.Number, m.Value, 0);
            }
            else
            {
                Send(Kind.Reject, m.Proposer, a, m.Number, 0, promised);
            }
        }

        private void OnAccepted(Message m)
        {
            int p = m.Proposer;
            if (_phase[p] != Phase.Accepting || m.Number != _number[p])
            {
                return;
            }
            int accepts = _ptable.Get(p, Accepts) + 1;
            _ptable.Set(p, Accepts, accepts);
            if (accepts == Majority)
            {
                _phase[p] = Phase.Learned;
                _g.MarkNode(p, "done");
                if (Chosen == 0)
                {
                    Chosen = m.Value;
                    _t.Set("chosen", m.Value);
                    _t.Note($"A majority has accepted proposal {m.Number}: the value {m.Value} is chosen, and every later proposal will carry it");
                }
                else
                {
                    _t.Note($"A majority has accepted proposal {m.Number} too, with the same value {m.Value}: {_g.Label(p)} learns it");
                }
            }
        }

        private void OnReject(Message m)
        {
            int p = m.Proposer;
            _highestSeen[p] = Math.Max(_highestSeen[p], m.Other);
            if ((_phase[p] != Phase.Preparing && _phase[p] != Phase.Accepting) || m.Number != _number[p])
            {
                return;
            }
            _phase[p] = Phase.BackingOff;
            _retryAt[p] = _now + _retry[p];
            _g.MarkNode(p, "rejected");
            _t.Note($"{_g.Label(_proposers + m.Acceptor)} has promised {m.Other}, so it rejects proposal {m.Number}: " +
                    $"{_g.Label(p)} gives up this round and tries again in {_retry[p]} ticks");
        }

        private void Deliver(Message m)
        {
            ShowLink(m.Proposer, m.Acceptor);
            bool toAcceptor = m.Kind is Kind.Prepare or Kind.Accept;
            if (toAcceptor && _down.Contains(m.Acceptor))
            {
                return; // lost: the acceptor has crashed
            }
            if (toAcceptor)
            {
                _g.Inspect(m.Proposer, _proposers + m.Acceptor);
            }
            else
            {
                _g.Inspect(_proposers + m.Acceptor, m.Proposer);
            }
            switch (m.Kind)
            {
                case Kind.Prepare:
                    OnPrepare(m);
                    break;
                case Kind.Promise:
                    OnPromise(m);
                    break;
                case Kind.Accept:
                    OnAccept(m);
                    break;
                case Kind.Accepted:
                    OnAccepted(m);
                    break;
                default:
                    OnReject(m);
                    break;
            }
        }

        /// <summary>Is there anything to see at this tick: a proposer starting, a message arriving?</summary>
        private bool Busy(int[] starts)
        {
            for (int p = 0; p < _proposers; p++)
            {
                if (starts[p] == _now || _retryAt[p] == _now)
                {
                    return true;
                }
            }
            return _inFlight.Any(m => m.Arrives == _now);
        }

        /// <summary>One unit of time: proposers that start or retry, then messages that arrive.</summary>
        public void Tick(int[] starts)
        {
            _now++;
            if (Busy(starts))
            {
                _t.Set("time", _now);
            }
            for (int p = 0; p < _proposers; p++)
            {
                if (starts[p] == _now || (_retryAt[p] == _now && _phase[p] == Phase.BackingOff))
                {
                    Prepare(p);
                }
            }
            var arriving = _inFlight.Where(m => m.Arrives == _now).ToList();
            _inFlight = _inFlight.Where(m => m.Arrives != _now).ToList();
            foreach (Message m in arriving)
            {
                Deliver(m);
            }
        }
    }

    /// <summary>Run for the given number of ticks and return the state. Proposer p starts at tick
    /// starts[p] (never if -1) and would like values[p] chosen.</summary>
    public static Cluster Decide(TracedGraph g, Tracer t, int[] values, int[] starts, int[][] delays, int[] retry,
        int[] down, int ticks)
    {
        var paxos = new Cluster(g, t, values, delays, retry, down);
        for (int k = 0; k < ticks; k++)
        {
            paxos.Tick(starts);
        }
        return paxos;
    }

    private static int[] Ints(JsonElement array) => array.EnumerateArray().Select(x => x.GetInt32()).ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Preparing");
        t.Legend("active", "Accepting");
        t.Legend("done", "Learned");
        t.Legend("rejected", "Backing off");
        t.Legend("visited", "Promised");
        t.Legend("path", "Accepted");
        t.Legend("pivot", "Down");
        TracedGraph g = t.Graph("cluster", input.GetProperty("graph"));
        int[][] delays = input.GetProperty("delays").EnumerateArray().Select(Ints).ToArray();
        Decide(g, t, Ints(input.GetProperty("values")), Ints(input.GetProperty("starts")), delays,
            Ints(input.GetProperty("retry")), Ints(input.GetProperty("down")), input.GetProperty("ticks").GetInt32());
    }
}
