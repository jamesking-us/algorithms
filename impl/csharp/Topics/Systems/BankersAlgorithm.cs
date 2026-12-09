// Banker's algorithm: grant a request for resources only if the state afterwards is safe, that
// is, if there is still an order in which every process can be given the rest of its maximum claim,
// finish, and hand back everything it holds. The safety check searches for that order.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class BankersAlgorithm
{
    private const int Available = 0, Work = 1; // rows of the "available" table

    private readonly Tracer _t;
    private readonly TracedGrid _allocation;
    private readonly IReadOnlyList<string> _processes;
    private readonly int _n;
    private readonly int _m;
    private readonly TracedGrid _need;
    private readonly TracedGrid _available;
    private readonly TracedQueue _sequence;
    private readonly bool[,] _marked; // need cells that carry a mark

    public BankersAlgorithm(Tracer t, TracedGrid allocation, TracedGrid maximum, IReadOnlyList<int> available,
        IReadOnlyList<string> processes, IReadOnlyList<string> resources)
    {
        _t = t;
        _allocation = allocation;
        _processes = processes;
        _n = allocation.Rows;
        _m = allocation.Cols;
        _need = t.Table("need", processes, resources);
        _available = t.Table("available", ["available", "work"], resources);
        _sequence = t.Queue("safe sequence");
        _marked = new bool[_n, _m];
        for (int i = 0; i < _n; i++)
        {
            for (int r = 0; r < _m; r++)
            {
                int most = maximum.Get(i, r);
                int held = allocation.Get(i, r);
                _need.Set(i, r, most - held); // what process i may still ask for
            }
        }
        for (int r = 0; r < _m; r++)
        {
            _available.Set(Available, r, available[r]);
        }
    }

    public int Resources => _m;

    /// <summary>Look for an order in which every process can finish. Work starts as what is
    /// available; a process whose need fits in it can finish, and then its allocation joins the work.</summary>
    public bool IsSafe()
    {
        ClearMarks();
        while (!_sequence.IsEmpty)
        {
            _sequence.Pop();
        }
        for (int r = 0; r < _m; r++)
        {
            _available.Set(Work, r, _available.Value(Available, r));
        }
        bool[] finished = new bool[_n];
        int count = 0;
        bool progress = true;
        while (progress)
        {
            progress = false;
            for (int i = 0; i < _n; i++)
            {
                if (finished[i] || !Fits(i))
                {
                    continue;
                }
                for (int r = 0; r < _m; r++)
                {
                    int work = _available.Value(Work, r);
                    int held = _allocation.Get(i, r);
                    _available.Set(Work, r, work + held); // P_i finishes and releases everything
                    Mark(i, r, "done");
                }
                finished[i] = true;
                _sequence.Push(i);
                count++;
                progress = true;
            }
        }
        return count == _n;
    }

    /// <summary>Does process i's remaining need fit in the work vector?</summary>
    private bool Fits(int i)
    {
        for (int r = 0; r < _m; r++)
        {
            int need = _need.Get(i, r);
            int work = _available.Value(Work, r);
            if (need > work)
            {
                Mark(i, r, "frontier"); // short of this resource, for now
                return false;
            }
        }
        return true;
    }

    /// <summary>Process i asks for <paramref name="amounts"/>. Grant it only if it stays within i's
    /// claim, is available now, and leaves the system in a safe state.</summary>
    public bool Request(int i, IReadOnlyList<int> amounts)
    {
        string name = _processes[i];
        for (int r = 0; r < _m; r++)
        {
            if (amounts[r] > _need.Value(i, r))
            {
                _t.Note($"{name} asks for more than its maximum claim: an error, refused");
                return false;
            }
        }
        for (int r = 0; r < _m; r++)
        {
            if (amounts[r] > _available.Value(Available, r))
            {
                _t.Note($"Not enough is available now: {name} must wait");
                return false;
            }
        }
        Move(i, amounts, 1); // pretend to grant it
        if (IsSafe())
        {
            _t.Note($"Still safe: {name}'s request is granted");
            return true;
        }
        _t.Note($"No safe order would remain: {name} must wait, and the request is rolled back");
        Move(i, amounts, -1);
        return false;
    }

    /// <summary>Hand <paramref name="amounts"/> to process i (sign 1) or take them back (sign -1).</summary>
    private void Move(int i, IReadOnlyList<int> amounts, int sign)
    {
        for (int r = 0; r < _m; r++)
        {
            int delta = sign * amounts[r];
            if (delta == 0)
            {
                continue;
            }
            _available.Set(Available, r, _available.Value(Available, r) - delta);
            _allocation.Set(i, r, _allocation.Value(i, r) + delta);
            _need.Set(i, r, _need.Value(i, r) - delta);
        }
    }

    private void Mark(int i, int r, string state)
    {
        _need.Mark(i, r, state);
        _marked[i, r] = true;
    }

    private void ClearMarks()
    {
        for (int i = 0; i < _n; i++)
        {
            for (int r = 0; r < _m; r++)
            {
                if (_marked[i, r])
                {
                    _need.Mark(i, r, "idle");
                    _marked[i, r] = false;
                }
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Can finish");
        t.Legend("frontier", "Short");
        t.Legend("target", "Granted");
        t.Legend("rejected", "Refused");
        TracedGrid allocation = t.Grid("allocation", input.GetProperty("allocation"));
        TracedGrid maximum = t.Grid("max", input.GetProperty("max"));
        var processes = input.GetProperty("allocation").GetProperty("row_labels").EnumerateArray().Select(p => p.GetString()!).ToList();
        var resources = input.GetProperty("allocation").GetProperty("col_labels").EnumerateArray().Select(r => r.GetString()!).ToList();
        var available = input.GetProperty("available").EnumerateArray().Select(a => a.GetInt32()).ToList();
        var banker = new BankersAlgorithm(t, allocation, maximum, available, processes, resources);
        var requests = input.GetProperty("requests").EnumerateArray()
            .Select(request => (Process: request[0].GetInt32(), Amounts: request[1].EnumerateArray().Select(a => a.GetInt32()).ToList()))
            .ToList();
        TracedGrid table = t.Table("requests", requests.Select(request => processes[request.Process]).ToList(), resources);
        for (int k = 0; k < requests.Count; k++)
        {
            for (int r = 0; r < banker.Resources; r++)
            {
                table.Set(k, r, requests[k].Amounts[r]);
            }
        }

        if (banker.IsSafe())
        {
            t.Note("The starting state is safe");
        }
        else
        {
            t.Note("The starting state is not safe: no order lets every process finish");
        }
        for (int k = 0; k < requests.Count; k++)
        {
            for (int r = 0; r < banker.Resources; r++)
            {
                table.Mark(k, r, "active");
            }
            bool granted = banker.Request(requests[k].Process, requests[k].Amounts);
            for (int r = 0; r < banker.Resources; r++)
            {
                table.Mark(k, r, granted ? "target" : "rejected");
            }
        }
    }
}
