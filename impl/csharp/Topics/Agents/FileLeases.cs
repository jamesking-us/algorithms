// File leases with heartbeats: before editing a file an agent claims a lease on it. A lease has an owner
// and an expiry time; the owner pushes the expiry back with a heartbeat, and anyone else who wants the
// file waits. A lease that is not renewed expires and passes to the next in line, so a crashed owner
// cannot block the file for ever. Every grant also raises the file's fencing number, and a write must
// carry the number of the grant it was made under: a write from an owner whose lease has since been given
// to another carries an old number and is rejected. The agents are a script of timed actions.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class FileLeases
{
    private const int Owner = 0, Expires = 1, Fencing = 2, Content = 3; // the columns of the files table

    /// <summary>The lease service and the file store behind it. `rows[agent][file]` is that pair's row
    /// of the timeline. A lease lasts `ttl` without a heartbeat; `fencing` says whether the store checks
    /// the fencing number of a write.</summary>
    public sealed class Leases
    {
        private readonly TracedGrid _files;
        private readonly TracedGrid _timeline;
        private readonly Tracer _t;
        private readonly IReadOnlyList<string> _agents;
        private readonly IReadOnlyList<string> _names;
        private readonly int[][] _rows;
        private readonly int _ttl;
        private readonly bool _fencing;
        private readonly int[] _owner;
        private readonly int[] _expires;
        private readonly int[] _grants; // the file's fencing number: how many times it has been granted
        private readonly int[] _content;
        private readonly List<int>[] _waiting;
        // What each agent believes about each file: that it holds the lease, under which grant, and
        // what the file contained when it last read or wrote it.
        private readonly bool[][] _believes;
        private readonly int[][] _token;
        private readonly int[][] _copy;

        public Leases(TracedGrid files, TracedGrid timeline, Tracer t, IReadOnlyList<string> agents,
            IReadOnlyList<string> names, int[] content, int[][] rows, int ttl, bool fencing)
        {
            _files = files;
            _timeline = timeline;
            _t = t;
            _agents = agents;
            _names = names;
            _rows = rows;
            _ttl = ttl;
            _fencing = fencing;
            int count = names.Count;
            _owner = new int[count];
            Array.Fill(_owner, -1);
            _expires = new int[count];
            _grants = new int[count];
            _content = (int[])content.Clone();
            _waiting = Enumerable.Range(0, count).Select(_ => new List<int>()).ToArray();
            _believes = agents.Select(_ => new bool[count]).ToArray();
            _token = agents.Select(_ => new int[count]).ToArray();
            _copy = agents.Select(_ => new int[count]).ToArray();
        }

        public int LostUpdates { get; private set; }

        private void Show(int agent, int file, int time, string text, string state)
        {
            _timeline.SetText(_rows[agent][file], time, text);
            if (state != "")
            {
                _timeline.Mark(_rows[agent][file], time, state);
            }
        }

        private void Grant(int agent, int file, int now)
        {
            _owner[file] = agent;
            _expires[file] = now + _ttl;
            _grants[file]++;
            _files.SetText(file, Owner, _agents[agent]);
            _files.Set(file, Expires, _expires[file]);
            _files.Set(file, Fencing, _grants[file]);
            _believes[agent][file] = true;
            _token[agent][file] = _grants[file];
            _copy[agent][file] = _content[file]; // the new owner reads the file
            Show(agent, file, now, "get", "done");
        }

        /// <summary>The file is free: the first agent waiting for it, if any, gets the lease.</summary>
        private void PassOn(int file, int now)
        {
            _owner[file] = -1;
            if (_waiting[file].Count > 0)
            {
                int next = _waiting[file][0];
                _waiting[file].RemoveAt(0);
                Grant(next, file, now);
            }
            else
            {
                _files.SetText(file, Owner, "-");
                _files.Clear(file, Expires);
            }
        }

        /// <summary>Take back every lease whose time ran out at or before `now`, and pass each on at that
        /// time.</summary>
        public void Expire(int now)
        {
            for (int file = 0; file < _names.Count; file++)
            {
                while (_owner[file] >= 0 && _expires[file] <= now)
                {
                    int at = _expires[file];
                    int late = _owner[file];
                    _t.Set("time", at);
                    Show(late, file, at, "exp", "visited");
                    PassOn(file, at);
                    string heir = _owner[file] >= 0
                        ? $"it passes to {_agents[_owner[file]]}, who was waiting"
                        : "the file is free";
                    _t.Note($"No heartbeat from {_agents[late]}: its lease on {_names[file]} runs out at time "
                        + $"{at} and {heir}");
                }
            }
        }

        public void Claim(int agent, int file, int now)
        {
            if (_owner[file] < 0)
            {
                Grant(agent, file, now);
            }
            else if (_owner[file] == agent)
            {
                Renew(agent, file, now);
            }
            else
            {
                _believes[agent][file] = false; // it can see that someone else holds the lease
                if (!_waiting[file].Contains(agent))
                {
                    _waiting[file].Add(agent);
                }
                Show(agent, file, now, "wait", "frontier");
            }
        }

        /// <summary>A heartbeat: the owner says it is still alive, and the expiry moves back.</summary>
        public void Renew(int agent, int file, int now)
        {
            if (_owner[file] != agent)
            {
                _believes[agent][file] = false;
                Show(agent, file, now, "hb", "rejected");
                return;
            }
            _expires[file] = now + _ttl;
            _files.Set(file, Expires, _expires[file]);
            Show(agent, file, now, "hb", "");
        }

        /// <summary>The agent adds `add` to its copy of the file and writes the result. Return whether
        /// the store took the write.</summary>
        public bool Write(int agent, int file, int now, int add)
        {
            if (!_believes[agent][file]) // an agent that knows it has no lease does not write
            {
                Show(agent, file, now, "skip", "");
                return false;
            }
            if (_fencing && _token[agent][file] < _grants[file])
            {
                _believes[agent][file] = false;
                Show(agent, file, now, "wr", "rejected");
                _t.Note($"{_agents[agent]} writes under grant {_token[agent][file]}, but {_names[file]} "
                    + $"is at grant {_grants[file]}: the store rejects the stale write");
                return false;
            }
            int value = _copy[agent][file] + add;
            bool overwritten = _content[file] != _copy[agent][file]; // someone wrote since this agent read
            _content[file] = value;
            _copy[agent][file] = value;
            _files.Set(file, Content, value);
            Show(agent, file, now, "wr", "done");
            if (overwritten)
            {
                LostUpdates++;
                _files.Mark(file, Content, "target");
                _t.Note($"{_agents[agent]} still believes it holds the lease and writes over a newer version "
                    + $"of {_names[file]}: the other agent's update is lost");
            }
            return true;
        }

        public void Release(int agent, int file, int now)
        {
            _believes[agent][file] = false;
            Show(agent, file, now, "rel", "");
            if (_owner[file] == agent)
            {
                PassOn(file, now);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Granted or accepted");
        t.Legend("frontier", "Waiting");
        t.Legend("visited", "Lease expired");
        t.Legend("rejected", "Rejected");
        t.Legend("target", "Lost update");
        List<string> agents = input.GetProperty("agents").EnumerateArray().Select(a => a.GetString()!).ToList();
        List<string> names = input.GetProperty("files").EnumerateArray().Select(f => f.GetString()!).ToList();
        int[] content = input.GetProperty("content").EnumerateArray().Select(c => c.GetInt32()).ToArray();
        JsonElement events = input.GetProperty("events");
        int until = input.GetProperty("until").GetInt32();
        // One row of the timeline for every agent and file that meet in the script, in order of appearance.
        int[][] rows = agents.Select(_ => Enumerable.Repeat(-1, names.Count).ToArray()).ToArray();
        var labels = new List<string>();
        foreach (JsonElement e in events.EnumerateArray())
        {
            int agent = e.GetProperty("agent").GetInt32();
            int file = e.GetProperty("file").GetInt32();
            if (rows[agent][file] < 0)
            {
                rows[agent][file] = labels.Count;
                labels.Add($"{agents[agent]}: {names[file]}");
            }
        }
        TracedGrid files = t.Table("files", names, ["owner", "expires", "fencing", "content"]);
        TracedGrid timeline =
            t.Table("timeline", labels, Enumerable.Range(0, until + 1).Select(time => time.ToString()).ToList());
        for (int file = 0; file < names.Count; file++)
        {
            files.SetText(file, Owner, "-");
            files.Set(file, Fencing, 0);
            files.Set(file, Content, content[file]);
        }
        var leases = new Leases(files, timeline, t, agents, names, content, rows, input.GetProperty("ttl").GetInt32(),
            input.GetProperty("fencing").GetBoolean());
        foreach (JsonElement e in events.EnumerateArray())
        {
            int now = e.GetProperty("time").GetInt32();
            leases.Expire(now);
            t.Set("time", now);
            int agent = e.GetProperty("agent").GetInt32();
            int file = e.GetProperty("file").GetInt32();
            switch (e.GetProperty("action").GetString())
            {
                case "claim":
                    leases.Claim(agent, file, now);
                    break;
                case "renew":
                    leases.Renew(agent, file, now);
                    break;
                case "write":
                    leases.Write(agent, file, now, e.GetProperty("add").GetInt32());
                    break;
                default:
                    leases.Release(agent, file, now);
                    break;
            }
        }
        leases.Expire(until);
        t.Set("time", until);
        if (leases.LostUpdates > 0)
        {
            t.Note($"Without a fencing check {leases.LostUpdates} "
                + $"{(leases.LostUpdates == 1 ? "update was" : "updates were")} lost: an expired lease stopped nobody "
                + "from writing");
        }
        else
        {
            t.Note("No update was lost: every write that was taken built on the newest version of its file");
        }
    }
}
