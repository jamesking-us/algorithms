// Raft leader election: servers count time in terms. A follower that hears nothing from a leader
// for a randomized timeout becomes a candidate for the next term, votes for itself and asks the
// others for their votes. Each server votes at most once per term, so at most one candidate can win
// a majority; the winner sends heartbeats that keep the others from starting elections. If the vote
// splits, the candidates time out again, at different random moments, and the next term decides.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class RaftLeaderElection
{
    private enum Role { Follower, Candidate, Leader, Down }

    private enum Kind { Request, Vote, Heartbeat }

    private const int VotedFor = 0, Votes = 1, Timeout = 2; // the columns of the servers table

    private sealed record Message(Kind Kind, int Sender, int Receiver, int Term, bool Granted, int Arrives);

    /// <summary>A server goes down at tick Down and comes back at tick Up.</summary>
    public sealed record Crash(int Server, int Down, int Up);

    public sealed class Raft
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly Prng _prng;
        private readonly int _timeout; // an election timeout lasts timeout + a random 0 .. spread - 1 ticks
        private readonly int _spread;
        private readonly int _heartbeat; // ticks between a leader's heartbeats
        private readonly int _delay; // a message takes 1 .. delay ticks
        private readonly int _n;
        private int _now;
        private readonly int[] _term;
        private readonly Role[] _role;
        private readonly int[] _votedFor;
        private readonly int[] _votes;
        private readonly int[] _deadline; // when the election timer fires
        private readonly int[] _nextHeartbeat;
        private List<Message> _inFlight = []; // in the order they were sent
        private readonly TracedGrid _servers;

        public Raft(TracedGraph g, Tracer t, Prng prng, int timeout, int spread, int heartbeat, int delay)
        {
            _g = g;
            _t = t;
            _prng = prng;
            _timeout = timeout;
            _spread = spread;
            _heartbeat = heartbeat;
            _delay = delay;
            _n = g.Size;
            _term = new int[_n];
            _role = new Role[_n];
            _votedFor = Enumerable.Repeat(-1, _n).ToArray();
            _votes = new int[_n];
            _deadline = new int[_n];
            _nextHeartbeat = new int[_n];
            _servers = t.Table("servers", Enumerable.Range(0, _n).Select(g.Label).ToList(), ["voted for", "votes", "timeout"]);
            for (int i = 0; i < _n; i++)
            {
                g.SetValue(i, 0); // every server starts in term 0
                ResetTimer(i);
            }
        }

        /// <summary>Wait a fresh random time before suspecting the leader is gone.</summary>
        private void ResetTimer(int i)
        {
            _deadline[i] = _now + _timeout + _prng.NextInt(_spread);
            _servers.Set(i, Timeout, _deadline[i]);
        }

        private void Send(Kind kind, int sender, int receiver, bool granted = false)
        {
            int arrives = _now + 1 + _prng.NextInt(_delay);
            _inFlight.Add(new Message(kind, sender, receiver, _term[sender], granted, arrives));
        }

        /// <summary>Server i is in a new term and has not voted in it.</summary>
        private void ForgetVote(int i)
        {
            int v = _votedFor[i];
            if (v == -1)
            {
                return;
            }
            if (v != i && _votedFor[v] != i)
            {
                _g.MarkEdge(i, v, "idle");
            }
            _votedFor[i] = -1;
            _servers.Clear(i, VotedFor);
        }

        /// <summary>A message carries a newer term: adopt it and become a follower.</summary>
        private void AdoptTerm(int i, int term)
        {
            _term[i] = term;
            _g.SetValue(i, term);
            ForgetVote(i);
            if (_role[i] != Role.Follower)
            {
                if (_role[i] == Role.Leader)
                {
                    ResetTimer(i);
                }
                _role[i] = Role.Follower;
                _g.MarkNode(i, "idle");
                _servers.Clear(i, Votes);
            }
        }

        private void StartElection(int i)
        {
            _term[i]++;
            _g.SetValue(i, _term[i]);
            ForgetVote(i);
            _role[i] = Role.Candidate;
            _g.MarkNode(i, "frontier");
            _votedFor[i] = i; // a candidate votes for itself
            _servers.Set(i, VotedFor, i + 1);
            _votes[i] = 1;
            _servers.Set(i, Votes, 1);
            ResetTimer(i);
            for (int j = 0; j < _n; j++)
            {
                if (j != i)
                {
                    Send(Kind.Request, i, j);
                }
            }
        }

        private void BecomeLeader(int i)
        {
            _role[i] = Role.Leader;
            _g.MarkNode(i, "done");
            _servers.Clear(i, Timeout); // a leader does not wait for anyone
            _t.Note($"{_g.Label(i)} has {_votes[i]} of {_n} votes: leader of term {_term[i]}");
            _nextHeartbeat[i] = _now;
        }

        private void Deliver(Message m)
        {
            int r = m.Receiver;
            if (_role[r] == Role.Down)
            {
                return; // lost: nobody is listening
            }
            _g.Inspect(m.Sender, r);
            if (m.Term > _term[r])
            {
                AdoptTerm(r, m.Term);
            }
            if (m.Kind == Kind.Request)
            {
                bool granted = m.Term == _term[r] && (_votedFor[r] == -1 || _votedFor[r] == m.Sender);
                if (granted)
                {
                    _votedFor[r] = m.Sender;
                    _servers.Set(r, VotedFor, m.Sender + 1);
                    _g.MarkEdge(r, m.Sender, "tree");
                    ResetTimer(r);
                }
                Send(Kind.Vote, r, m.Sender, granted);
            }
            else if (m.Kind == Kind.Vote)
            {
                if (_role[r] == Role.Candidate && m.Term == _term[r] && m.Granted)
                {
                    _votes[r]++;
                    _servers.Set(r, Votes, _votes[r]);
                    if (2 * _votes[r] > _n)
                    {
                        BecomeLeader(r);
                    }
                }
            }
            else if (m.Term == _term[r]) // a heartbeat from the leader of this term
            {
                if (_role[r] == Role.Candidate)
                {
                    _role[r] = Role.Follower; // someone else won
                    _g.MarkNode(r, "idle");
                    _servers.Clear(r, Votes);
                }
                ResetTimer(r);
            }
        }

        /// <summary>Is there anything to see at this tick: a message arriving, a timer firing, a crash?</summary>
        private bool Busy(IReadOnlyList<Crash> crashes)
        {
            if (_inFlight.Any(m => m.Arrives == _now))
            {
                return true;
            }
            for (int i = 0; i < _n; i++)
            {
                if ((_role[i] == Role.Follower || _role[i] == Role.Candidate) && _deadline[i] == _now)
                {
                    return true;
                }
            }
            return crashes.Any(crash => crash.Down == _now || crash.Up == _now);
        }

        /// <summary>One unit of time: crashes and restarts, then messages that arrive, then timers that
        /// fire, then heartbeats that are due.</summary>
        public void Tick(IReadOnlyList<Crash> crashes)
        {
            _now++;
            if (Busy(crashes))
            {
                _t.Set("time", _now);
            }
            foreach (Crash crash in crashes)
            {
                int server = crash.Server;
                if (crash.Down == _now)
                {
                    _role[server] = Role.Down;
                    _g.MarkNode(server, "rejected");
                    _servers.Clear(server, Votes);
                    _servers.Clear(server, Timeout);
                    _t.Note($"{_g.Label(server)} crashes");
                }
                else if (crash.Up == _now)
                {
                    _role[server] = Role.Follower; // it remembers its term and its vote, nothing else
                    _g.MarkNode(server, "idle");
                    ResetTimer(server);
                    _t.Note($"{_g.Label(server)} restarts as a follower in term {_term[server]}");
                }
            }
            var arriving = _inFlight.Where(m => m.Arrives == _now).ToList();
            _inFlight = _inFlight.Where(m => m.Arrives != _now).ToList();
            foreach (Message m in arriving)
            {
                Deliver(m);
            }
            var standing = Enumerable.Range(0, _n)
                .Where(i => _role[i] == Role.Follower && _deadline[i] == _now).Select(_g.Label).ToList();
            if (standing.Count == 1)
            {
                _t.Note($"{standing[0]} hears from no leader before its timeout and stands for election");
            }
            else if (standing.Count > 1)
            {
                _t.Note($"{string.Join(", ", standing)} hear from no leader before their timeouts and stand for election");
            }
            var retrying = Enumerable.Range(0, _n)
                .Where(i => _role[i] == Role.Candidate && _deadline[i] == _now).Select(_g.Label).ToList();
            if (retrying.Count > 0)
            {
                _t.Note($"Split vote: {string.Join(", ", retrying)} won no majority in time and stand again in a new term");
            }
            for (int i = 0; i < _n; i++)
            {
                if ((_role[i] == Role.Follower || _role[i] == Role.Candidate) && _deadline[i] == _now)
                {
                    StartElection(i);
                }
            }
            for (int i = 0; i < _n; i++)
            {
                if (_role[i] == Role.Leader && _nextHeartbeat[i] == _now)
                {
                    for (int j = 0; j < _n; j++)
                    {
                        if (j != i)
                        {
                            Send(Kind.Heartbeat, i, j);
                        }
                    }
                    _nextHeartbeat[i] = _now + _heartbeat;
                }
            }
        }
    }

    /// <summary>Run the cluster for the given number of ticks and return it.</summary>
    public static Raft Elect(TracedGraph g, Tracer t, ulong seed, int timeout, int spread, int heartbeat, int delay,
        int ticks, IReadOnlyList<Crash> crashes)
    {
        var raft = new Raft(g, t, new Prng(seed), timeout, spread, heartbeat, delay);
        for (int k = 0; k < ticks; k++)
        {
            raft.Tick(crashes);
        }
        return raft;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Candidate");
        t.Legend("done", "Leader");
        t.Legend("rejected", "Down");
        t.Legend("tree", "Vote");
        TracedGraph g = t.Graph("cluster", input.GetProperty("graph"));
        var crashes = input.GetProperty("crashes").EnumerateArray()
            .Select(c => new Crash(c[0].GetInt32(), c[1].GetInt32(), c[2].GetInt32())).ToList();
        Elect(g, t, input.GetProperty("seed").GetUInt64(), input.GetProperty("timeout").GetInt32(),
            input.GetProperty("spread").GetInt32(), input.GetProperty("heartbeat").GetInt32(),
            input.GetProperty("delay").GetInt32(), input.GetProperty("ticks").GetInt32(), crashes);
    }
}
