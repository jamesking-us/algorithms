// A readers-writers lock: any number of readers may hold it together, but a writer holds it
// alone. With reader preference a reader is let in whenever no writer is writing, so a stream of
// overlapping readers can keep a writer out for ever. With writer preference no new reader is let in
// while a writer is waiting, so a stream of writers can starve the readers instead. The threads
// follow a script: each arrives at a given tick and holds the lock for a given number of ticks.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class ReadersWriters
{
    private const int Reading = 0, Writing = 1, ReadersWaiting = 2, WritersWaiting = 3; // rows of the lock table

    private enum State { Arriving, Waiting, Holding, Finished }

    private readonly string _policy;
    private readonly List<string> _names = [];
    private readonly List<bool> _writes = [];
    private readonly List<int> _arrive = [];
    private readonly List<int> _hold = [];
    private readonly Tracer _t;
    private readonly TracedGrid _lock;
    private readonly TracedGrid _timeline;
    private readonly int _ticks;
    private readonly State[] _state;
    private readonly int[] _until; // the tick at which a holder lets go
    private readonly Queue<int> _readers = new(); // waiting readers, first come first
    private readonly Queue<int> _writers = new(); // waiting writers, first come first
    private readonly int[] _counts = new int[4]; // what the lock table shows

    public ReadersWriters(string policy, JsonElement threads, int ticks, Tracer t)
    {
        _policy = policy;
        foreach (JsonElement thread in threads.EnumerateArray())
        {
            _names.Add(thread[0].GetString()!);
            _writes.Add(thread[1].GetString() == "write");
            _arrive.Add(thread[2].GetInt32());
            _hold.Add(thread[3].GetInt32());
        }
        _t = t;
        _lock = t.Table("lock", ["reading", "writing", "readers waiting", "writers waiting"], ["count"]);
        _timeline = t.Table("timeline", _names, Enumerable.Range(0, ticks).Select(tick => tick.ToString()).ToList());
        _ticks = ticks;
        _state = new State[_names.Count];
        _until = new int[_names.Count];
        for (int row = 0; row < 4; row++)
        {
            _lock.Set(row, 0, 0);
        }
    }

    /// <summary>Show a new value in the lock table if it changed.</summary>
    private void Count(int row, int value)
    {
        if (_counts[row] != value)
        {
            _counts[row] = value;
            _lock.Set(row, 0, value);
        }
    }

    private void Grant(int i, int now)
    {
        _state[i] = State.Holding;
        _until[i] = now + _hold[i];
        if (_writes[i])
        {
            Count(Writing, 1);
        }
        else
        {
            Count(Reading, _counts[Reading] + 1);
        }
    }

    /// <summary>Let in whoever the policy allows.</summary>
    private void Admit(int now)
    {
        if (_policy == "writers" && _writers.Count > 0)
        {
            // A waiting writer goes next, and no new reader may pass it.
            if (_lock.Get(Writing, 0) == 0 && _lock.Get(Reading, 0) == 0)
            {
                Grant(_writers.Dequeue(), now);
            }
            return;
        }
        if (_readers.Count > 0 && _lock.Get(Writing, 0) == 0)
        {
            while (_readers.Count > 0) // readers share: all of them go in together
            {
                Grant(_readers.Dequeue(), now);
            }
        }
        if (_writers.Count > 0 && _lock.Get(Writing, 0) == 0 && _lock.Get(Reading, 0) == 0)
        {
            Grant(_writers.Dequeue(), now);
        }
    }

    /// <summary>Run the script. Return, for each thread, the tick it got the lock, or -1 if it never did.</summary>
    public int[] Simulate()
    {
        int n = _names.Count;
        int[] got = Enumerable.Repeat(-1, n).ToArray();
        for (int now = 0; now < _ticks; now++)
        {
            if (_state.All(state => state == State.Finished))
            {
                break;
            }
            _t.Set("tick", now);
            for (int i = 0; i < n; i++) // holders whose time is up let go
            {
                if (_state[i] == State.Holding && _until[i] == now)
                {
                    _state[i] = State.Finished;
                    if (_writes[i])
                    {
                        Count(Writing, 0);
                    }
                    else
                    {
                        Count(Reading, _counts[Reading] - 1);
                    }
                }
            }
            for (int i = 0; i < n; i++) // new arrivals queue up
            {
                if (_state[i] == State.Arriving && _arrive[i] == now)
                {
                    _state[i] = State.Waiting;
                    (_writes[i] ? _writers : _readers).Enqueue(i);
                }
            }
            Count(ReadersWaiting, _readers.Count);
            Count(WritersWaiting, _writers.Count);
            Admit(now);
            Count(ReadersWaiting, _readers.Count);
            Count(WritersWaiting, _writers.Count);
            for (int i = 0; i < n; i++) // this tick's column of the timeline
            {
                if (_state[i] == State.Holding)
                {
                    if (got[i] < 0)
                    {
                        got[i] = now;
                    }
                    _timeline.Mark(i, now, _writes[i] ? "target" : "done");
                }
                else if (_state[i] == State.Waiting)
                {
                    _timeline.Mark(i, now, "frontier");
                }
            }
        }
        for (int i = 0; i < n; i++)
        {
            if (got[i] < 0 && _state[i] == State.Waiting)
            {
                _t.Note($"{_names[i]} has waited since tick {_arrive[i]} and never got the lock: it is starved");
            }
        }
        return got;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Reading");
        t.Legend("target", "Writing");
        t.Legend("frontier", "Waiting");
        new ReadersWriters(input.GetProperty("policy").GetString()!, input.GetProperty("threads"),
            input.GetProperty("ticks").GetInt32(), t).Simulate();
    }
}
