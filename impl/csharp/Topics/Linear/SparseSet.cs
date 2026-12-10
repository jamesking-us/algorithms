// A sparse set: a set of small integers kept in two arrays that need no initialising, with
// constant-time insert, remove, membership test and clear.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// A set of integers from 0 to universe - 1.
/// dense[0..n-1] lists the members in no particular order, and sparse[x] says where x is in
/// dense. Neither array is ever cleared: x is a member exactly when the two agree,
/// sparse[x] &lt; n and dense[sparse[x]] == x, whatever else the arrays hold.
/// </summary>
public sealed class SparseSet
{
    private readonly Tracer _t;
    private readonly TracedArray _dense;
    private readonly TracedArray _sparse;

    /// <summary>The number of members.</summary>
    public int N { get; private set; }

    public SparseSet(Tracer t, int universe, Prng prng)
    {
        _t = t;
        // Fresh memory holds whatever was there before: stand-in garbage from the generator.
        int[] dense = Garbage(prng, universe);
        int[] sparse = Garbage(prng, universe);
        _dense = t.Array("dense", dense);
        _sparse = t.Array("sparse", sparse);
        _dense.Extent(N, universe);
        t.Set("n", N);
    }

    private static int[] Garbage(Prng prng, int universe)
    {
        var values = new int[universe];
        for (int k = 0; k < universe; k++)
        {
            values[k] = prng.NextInt(universe);
        }
        return values;
    }

    /// <summary>Where x is in dense, or -1. The cross-check that makes garbage harmless.</summary>
    private int Find(int x)
    {
        _sparse.Pointer("x", x);
        int i = _sparse.Get(x);
        if (i >= N)
        {
            _t.Set("check", $"sparse[{x}] = {i}, not below n = {N}: not a member");
            return -1;
        }
        _dense.Pointer("i", i);
        int member = _dense.Get(i);
        if (member != x)
        {
            _t.Set("check", $"sparse[{x}] = {i} < {N}, but dense[{i}] = {member}, not {x}: not a member");
            return -1;
        }
        _t.Set("check", $"sparse[{x}] = {i} < {N} and dense[{i}] = {x}: a member");
        return i;
    }

    private void Done()
    {
        _sparse.Pointer("x", -1);
        _dense.Pointer("i", -1);
    }

    public bool Contains(int x)
    {
        int found = Find(x);
        Done();
        return found != -1;
    }

    /// <summary>Add x at the end of dense. Returns false if it was already a member.</summary>
    public bool Insert(int x)
    {
        if (Find(x) != -1)
        {
            Done();
            return false;
        }
        _dense.Set(N, x);
        _sparse.Set(x, N);
        N++;
        _dense.Extent(N, _dense.Length);
        _t.Set("n", N);
        Done();
        return true;
    }

    /// <summary>Move the last member into x's place in dense. Returns false if x was not a member.</summary>
    public bool Remove(int x)
    {
        int i = Find(x);
        if (i == -1)
        {
            Done();
            return false;
        }
        int last = _dense.Get(N - 1);
        _dense.Set(i, last);
        _sparse.Set(last, i);
        N--;
        _dense.Extent(N, _dense.Length);
        _t.Set("n", N);
        Done();
        return true;
    }

    /// <summary>Empty the set in one step: nothing is erased, n just goes back to 0.</summary>
    public void Clear()
    {
        N = 0;
        _dense.Extent(N, _dense.Length);
        _t.Set("n", N);
        _t.Set("check", null);
    }

    /// <summary>The members in the order dense holds them: a walk over n entries, not the universe.</summary>
    public List<int> Members()
    {
        var found = new List<int>();
        for (int i = 0; i < N; i++)
        {
            found.Add(_dense.Get(i));
            _t.Set("members", string.Join(" ", found));
        }
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var items = new SparseSet(t, input.GetProperty("universe").GetInt32(), new Prng(input.GetProperty("seed").GetUInt64()));
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            switch (operation[0].GetString())
            {
                case "insert":
                    items.Insert(operation[1].GetInt32());
                    break;
                case "remove":
                    items.Remove(operation[1].GetInt32());
                    break;
                case "contains":
                    items.Contains(operation[1].GetInt32());
                    break;
                case "clear":
                    items.Clear();
                    break;
                case "members":
                    items.Members();
                    break;
            }
        }
    }
}
