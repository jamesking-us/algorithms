// Rendezvous hashing (highest random weight): a key scores every server with a hash of the pair
// and belongs to the server with the highest score. When a server leaves, only its own keys move,
// each to its runner-up; when one joins, it takes only the keys on which it now scores highest.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class Rendezvous
{
    private readonly Tracer _t;
    private readonly IReadOnlyList<string> _servers; // every server that may ever be up: its number is its place here
    private readonly IReadOnlyList<string> _keys;
    private readonly TracedGrid _scores;
    private readonly TracedBuckets _holders;
    private readonly bool[] _up;
    private readonly bool[] _left; // has left at some time, so its column is struck out
    private readonly int[] _owner;

    public Rendezvous(Tracer t, IReadOnlyList<string> servers, IReadOnlyList<string> keys)
    {
        _t = t;
        _servers = servers;
        _keys = keys;
        _scores = t.Table("scores", keys, servers);
        _holders = t.Buckets("servers", servers.Count, servers);
        _up = new bool[servers.Count];
        _left = new bool[servers.Count];
        _owner = Enumerable.Repeat(-1, keys.Count).ToArray();
    }

    /// <summary>
    /// A 32-bit number computed from every letter of the text, then scrambled so that texts
    /// differing in one letter get unrelated numbers.
    /// </summary>
    public static uint HashOf(string text)
    {
        uint h = 0;
        foreach (char letter in text)
        {
            h = h * 37 + letter; // unsigned arithmetic keeps 32 bits
        }
        h ^= h >> 16;
        h *= 0x85EBCA6B;
        h ^= h >> 13;
        h *= 0xC2B2AE35;
        h ^= h >> 16;
        return h;
    }

    /// <summary>The weight of a key on a server: a hash of the two names together, from 0 to 999.</summary>
    public static int Score(string key, string server) => (int)(HashOf($"{key}@{server}") % 1000);

    /// <summary>Score key k on every server that is up and give it to the highest. Ties go to the earlier server.</summary>
    public int Place(int k)
    {
        int best = -1;
        int bestScore = -1;
        for (int s = 0; s < _servers.Count; s++)
        {
            if (_up[s])
            {
                int value = Score(_keys[k], _servers[s]);
                _scores.Set(k, s, value);
                if (value > bestScore)
                {
                    (best, bestScore) = (s, value);
                }
            }
        }
        Assign(k, best);
        return best;
    }

    /// <summary>Move key k to server s: out of its old server's list, into the new one's.</summary>
    private void Assign(int k, int s)
    {
        int old = _owner[k];
        if (old >= 0)
        {
            if (_up[old])
            {
                _scores.Mark(k, old, "idle"); // a server that has gone keeps its column struck out
            }
            for (int i = 0; i < _holders.Size(old); i++)
            {
                if (_holders.PeekKey(old, i) == k)
                {
                    _holders.Remove(old, i);
                    break;
                }
            }
        }
        _owner[k] = s;
        _scores.Mark(k, s, "done");
        _holders.Put(s, k, label: _keys[k]);
    }

    /// <summary>Take a server away. Each of its keys goes to the best of the servers still up, read from
    /// the scores already known; no other key moves. Return how many keys moved.</summary>
    public int Leave(int s)
    {
        _up[s] = false;
        _left[s] = true;
        for (int k = 0; k < _keys.Count; k++)
        {
            _scores.Mark(k, s, "rejected");
        }
        int moved = 0;
        for (int k = 0; k < _keys.Count; k++)
        {
            if (_owner[k] != s)
            {
                continue;
            }
            int best = -1;
            int bestScore = -1;
            for (int other = 0; other < _servers.Count; other++)
            {
                if (_up[other])
                {
                    int value = _scores.Get(k, other);
                    if (value > bestScore)
                    {
                        (best, bestScore) = (other, value);
                    }
                }
            }
            Assign(k, best);
            moved++;
        }
        return moved;
    }

    /// <summary>Bring a server up. It scores every key, and takes a key only where it beats the key's
    /// present owner. Return how many keys moved.</summary>
    public int Join(int s)
    {
        _up[s] = true;
        int moved = 0;
        for (int k = 0; k < _keys.Count; k++)
        {
            if (_left[s])
            {
                _scores.Mark(k, s, "idle");
            }
            int value = Score(_keys[k], _servers[s]);
            _scores.Set(k, s, value);
            int current = _scores.Get(k, _owner[k]);
            if (value > current || (value == current && s < _owner[k]))
            {
                Assign(k, s);
                moved++;
            }
        }
        _left[s] = false;
        return moved;
    }

    /// <summary>Find a key's server as a client would: the highest score among the servers that are up.</summary>
    public int Lookup(int k)
    {
        int best = -1;
        int bestScore = -1;
        for (int s = 0; s < _servers.Count; s++)
        {
            if (_up[s])
            {
                int value = _scores.Get(k, s);
                if (value > bestScore)
                {
                    (best, bestScore) = (s, value);
                }
            }
        }
        _t.Note($"{_keys[k]} scores {bestScore} on {_servers[best]}, higher than on any other server that is up");
        return best;
    }

    public int CountUp() => _up.Count(up => up);

    public bool IsUp(int s) => _up[s];

    public void BringUp(int s) => _up[s] = true;

    /// <summary>How many keys would change server under <c>hash mod servers</c> when the number of servers changes.</summary>
    public int MovedByModulo(int before, int after) =>
        _keys.Count(key => HashOf(key) % (uint)before != HashOf(key) % (uint)after);
}

public static class RendezvousHashing
{
    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Highest score: owner");
        t.Legend("rejected", "Server gone");
        List<string> servers = input.GetProperty("servers").EnumerateArray().Select(s => s.GetString()!).ToList();
        List<string> keys = input.GetProperty("keys").EnumerateArray().Select(k => k.GetString()!).ToList();
        var hrw = new Rendezvous(t, servers, keys);
        foreach (JsonElement name in input.GetProperty("up").EnumerateArray())
        {
            hrw.BringUp(servers.IndexOf(name.GetString()!));
        }
        for (int k = 0; k < keys.Count; k++)
        {
            hrw.Place(k);
        }
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string op = operation[0].GetString()!;
            string what = operation[1].GetString()!;
            int before = hrw.CountUp();
            if (op == "leave" && hrw.IsUp(servers.IndexOf(what)) && before > 1)
            {
                int moved = hrw.Leave(servers.IndexOf(what));
                int modulo = hrw.MovedByModulo(before, before - 1);
                t.Note($"{moved} of {keys.Count} keys moved off {what}. Under hash mod servers, going from {before} to {before - 1} would move {modulo}");
            }
            else if (op == "join" && !hrw.IsUp(servers.IndexOf(what)))
            {
                int moved = hrw.Join(servers.IndexOf(what));
                int modulo = hrw.MovedByModulo(before, before + 1);
                t.Note($"{moved} of {keys.Count} keys moved to {what}. Under hash mod servers, going from {before} to {before + 1} would move {modulo}");
            }
            else if (op == "lookup")
            {
                hrw.Lookup(keys.IndexOf(what));
            }
        }
    }
}
