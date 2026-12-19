// Spinlocks and read-copy-update, with threads interleaved one shared-memory step at a time by a
// scripted schedule.
//
// - Test-and-set: a thread atomically sets a flag and looks at the old value; 0 means it got the lock.
//   Whoever happens to try first after a release wins, so a thread can starve.
// - Ticket lock: a thread takes the next number and waits until "now serving" reaches it: first come,
//   first served.
// - MCS lock: a thread appends its own node to a queue with one atomic swap of the tail and spins on a
//   flag in its own node; the holder hands the lock on by clearing its successor's flag.
// - Read-copy-update: readers take no lock at all. A writer copies the data, changes the copy, publishes
//   it with one pointer store, and frees the old version only after every reader that might still be
//   using it has finished (the grace period).
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class SpinlocksAndRcu
{
    private const int Doing = 0, Acquired = 1, Spins = 2, Extra = 3; // columns of the threads table
    private const int MaxSteps = 600; // the scheduler stops here whatever happens

    private sealed class Thread
    {
        public string Phase { get; set; } = "start";
        public int Done { get; set; } // acquisitions (or reads, or updates) finished
        public int Spins { get; set; }
        public int Left { get; set; } // steps left in the critical section, or in the read
        public int Ticket { get; set; }
        public TracedNode? Node { get; set; } // its MCS queue node, or the version a reader holds
        public TracedNode? Predecessor { get; set; }
        public string Shown { get; set; } = "";
    }

    /// <summary>What every mechanism shares: the threads, their table, and the scheduler.</summary>
    private abstract class Machine
    {
        protected readonly Tracer T;
        protected readonly int Rounds;
        protected readonly int Critical;
        protected readonly List<string> Names;
        protected readonly List<Thread> Threads;
        protected readonly TracedGrid Table;
        protected TracedPlot? Chart;
        protected int Now; // steps taken

        protected Machine(JsonElement input, List<string> names, IReadOnlyList<string> columns, Tracer t)
        {
            T = t;
            Rounds = input.GetProperty("rounds").GetInt32();
            Critical = input.GetProperty("critical").GetInt32();
            Names = names;
            Threads = names.Select(_ => new Thread()).ToList();
            Table = t.Table("threads", names, columns);
            for (int i = 0; i < names.Count; i++)
            {
                Table.Set(i, Acquired, 0);
                Table.Set(i, Spins, 0);
            }
        }

        /// <summary>Say what thread i is doing, if that has changed.</summary>
        protected void Show(int i, string text, string state)
        {
            Thread thread = Threads[i];
            if (thread.Shown != text)
            {
                thread.Shown = text;
                Table.SetText(i, Doing, text);
                Table.Mark(i, Doing, state);
            }
        }

        protected void Spin(int i)
        {
            Thread thread = Threads[i];
            thread.Spins++;
            Table.Set(i, Spins, thread.Spins);
        }

        /// <summary>Thread i is in its critical section.</summary>
        protected void Enter(int i)
        {
            Thread thread = Threads[i];
            thread.Phase = "critical";
            thread.Left = Critical;
            Show(i, "holding", "path");
        }

        protected void FinishRound(int i)
        {
            Thread thread = Threads[i];
            thread.Done++;
            Table.Set(i, Acquired, thread.Done);
            Chart?.Add(Names[i], Now, thread.Done);
            if (thread.Done == Rounds)
            {
                thread.Phase = "finished";
                Show(i, "done", "done");
            }
            else
            {
                thread.Phase = "start";
                Show(i, "outside", "idle");
            }
        }

        private bool Finished() => Threads.All(thread => thread.Phase == "finished");

        protected abstract void Step(int i);

        /// <summary>Run the scripted steps, then let the threads take turns until all are finished.</summary>
        public void Simulate(string schedule)
        {
            int turn = 0;
            while (Now < MaxSteps && !Finished())
            {
                int i;
                if (Now < schedule.Length)
                {
                    i = schedule[Now] - '0';
                }
                else
                {
                    i = turn % Threads.Count;
                    turn++;
                }
                Now++;
                if (i < Threads.Count && Threads[i].Phase != "finished")
                {
                    Step(i);
                }
            }
        }

        /// <summary>The last point of each thread's line in the chart, and the closing note.</summary>
        public void Conclude()
        {
            for (int i = 0; i < Names.Count; i++)
            {
                Chart?.Add(Names[i], Now, Threads[i].Done);
            }
            string spins = string.Join(", ", Enumerable.Range(0, Threads.Count).Select(i => $"{Names[i]} {Threads[i].Spins}"));
            T.Note($"Finished after {Now} steps. Steps spent spinning: {spins}");
        }
    }

    /// <summary>A spinlock of one of three kinds, each thread taking it `rounds` times.</summary>
    private sealed class Lock : Machine
    {
        private readonly string _kind;
        private readonly TracedNodes? _queue;
        private int _flag; // test-and-set: 1 while the lock is held
        private int _nextTicket;
        private int _serving;
        private TracedNode? _tail; // MCS: the last node in the queue

        public Lock(JsonElement input, Tracer t)
            : base(input, Enumerable.Range(0, input.GetProperty("threads").GetInt32()).Select(i => $"T{i}").ToList(),
                input.GetProperty("mechanism").GetString() == "ticket" ? ["doing", "acquired", "spins", "ticket"] : ["doing", "acquired", "spins"], t)
        {
            _kind = input.GetProperty("mechanism").GetString()!;
            Chart = t.Plot("times acquired", Names, "step", "acquisitions", steps: Names);
            foreach (string name in Names)
            {
                Chart.Add(name, 0, 0);
            }
            if (_kind == "tas")
            {
                t.Set("lock", 0);
            }
            else if (_kind == "ticket")
            {
                t.Set("next ticket", 0);
                t.Set("now serving", 0);
            }
            else
            {
                _queue = t.Nodes("queue", "list");
            }
        }

        protected override void Step(int i)
        {
            Thread thread = Threads[i];
            if (thread.Phase == "critical")
            {
                thread.Left--;
                if (thread.Left == 0)
                {
                    thread.Phase = "release";
                }
            }
            else if (thread.Phase == "release" || thread.Phase == "handing over")
            {
                Release(i);
            }
            else if (_kind == "tas")
            {
                TestAndSet(i);
            }
            else if (_kind == "ticket")
            {
                TakeTicket(i);
            }
            else
            {
                Mcs(i);
            }
        }

        /// <summary>One atomic test-and-set: write 1 into the flag and look at what was there.</summary>
        private void TestAndSet(int i)
        {
            int old = _flag;
            _flag = 1;
            if (old == 0)
            {
                T.Set("lock", 1);
                Enter(i);
            }
            else
            {
                Spin(i);
                Show(i, "waiting", "frontier");
            }
        }

        private void TakeTicket(int i)
        {
            Thread thread = Threads[i];
            if (thread.Phase == "start") // one atomic fetch-and-add
            {
                thread.Ticket = _nextTicket;
                _nextTicket++;
                T.Set("next ticket", _nextTicket);
                Table.Set(i, Extra, thread.Ticket);
                thread.Phase = "waiting";
                Show(i, "waiting", "frontier");
            }
            else if (_serving == thread.Ticket)
            {
                Enter(i);
            }
            else
            {
                Spin(i);
            }
        }

        private void Mcs(int i)
        {
            Thread thread = Threads[i];
            if (thread.Phase == "start") // one atomic swap: the tail becomes this thread's node
            {
                thread.Node = _queue!.Create(1, Names[i]);
                thread.Predecessor = _tail;
                _tail = thread.Node;
                _queue.Pointer("tail", _tail);
                if (thread.Predecessor is null)
                {
                    thread.Node.SetValue(0);
                    thread.Node.Mark("path");
                    Enter(i);
                }
                else
                {
                    thread.Phase = "linking";
                    Show(i, "linking", "frontier");
                }
            }
            else if (thread.Phase == "linking")
            {
                thread.Predecessor!.SetNext(thread.Node);
                thread.Phase = "waiting";
                Show(i, "waiting", "frontier");
            }
            else if (thread.Node!.Value() == 0) // a read of its own node only
            {
                thread.Node.Mark("path");
                Enter(i);
            }
            else
            {
                Spin(i);
            }
        }

        private void Release(int i)
        {
            Thread thread = Threads[i];
            if (_kind == "tas")
            {
                _flag = 0;
                T.Set("lock", 0);
            }
            else if (_kind == "ticket")
            {
                _serving++;
                T.Set("now serving", _serving);
            }
            else
            {
                TracedNode node = thread.Node!;
                if (node.Next is null)
                {
                    if (_tail == node) // compare-and-swap the tail from this node to nil: nobody is waiting
                    {
                        _tail = null;
                        _queue!.Drop("tail");
                        _queue.Free(node);
                    }
                    else if (thread.Phase == "release") // someone has swapped the tail but not linked yet
                    {
                        thread.Phase = "handing over";
                        Show(i, "handoff", "frontier");
                        T.Note($"{Names[i]} finds no successor linked, but the tail is no longer its node: a thread is " +
                               $"between its swap and its link. {Names[i]} must wait for it");
                        return;
                    }
                    else
                    {
                        Spin(i);
                        return;
                    }
                }
                else
                {
                    node.Next.SetValue(0); // hand the lock straight to the next thread in the queue
                    _queue!.Free(node);
                }
                thread.Node = null;
            }
            FinishRound(i);
        }
    }

    /// <summary>One writer (thread 0) and some readers sharing a pointer to the current version of the data.</summary>
    private sealed class Rcu : Machine
    {
        private readonly bool _grace;
        private readonly TracedNodes _versions;
        private int _made = 1;
        private TracedNode _current;
        private TracedNode? _old;
        private TracedNode? _copy;
        private readonly List<int> _freed = []; // the versions freed, by node number
        private List<int> _waitingFor = []; // readers that may still hold the old version
        private readonly bool[] _reading;
        private bool _explained; // the grace period has been explained once

        public Rcu(JsonElement input, Tracer t)
            : base(input, new[] { "writer" }.Concat(Enumerable.Range(1, input.GetProperty("threads").GetInt32() - 1)
                .Select(k => $"reader {k}")).ToList(), ["doing", "finished", "spins", "sees"], t)
        {
            _grace = input.GetProperty("grace").GetBoolean();
            _versions = t.Nodes("versions", "list");
            _current = _versions.Create(1, "v1");
            _versions.Pointer("current", _current);
            _reading = new bool[Names.Count];
        }

        private static string Label(TracedNode node) => $"v{node.Id + 1}";

        protected override void Step(int i)
        {
            if (i == 0)
            {
                Write(i);
            }
            else
            {
                Read(i);
            }
        }

        private void Read(int i)
        {
            Thread thread = Threads[i];
            if (thread.Phase == "start") // enter a read-side section and load the pointer: no lock, no write
            {
                _reading[i] = true;
                thread.Node = _current;
                _versions.Pointer(Names[i], thread.Node);
                Table.SetText(i, Extra, Label(thread.Node));
                thread.Phase = "reading";
                thread.Left = Critical;
                Show(i, "reading", "path");
            }
            else if (thread.Phase == "reading")
            {
                if (_freed.Contains(thread.Node!.Id))
                {
                    if (thread.Shown != "unsafe")
                    {
                        T.Note($"The writer has freed {Label(thread.Node)}, which {Names[i]} still holds: it reads memory " +
                               "that may already hold something else");
                    }
                    Show(i, "unsafe", "rejected");
                }
                else
                {
                    thread.Node.Value(); // a read of the version it holds
                }
                thread.Left--;
                if (thread.Left == 0)
                {
                    thread.Phase = "leaving";
                }
            }
            else // leave the read-side section
            {
                _reading[i] = false;
                if (_waitingFor.Remove(i))
                {
                    T.Set("grace period", Waited());
                }
                _versions.Drop(Names[i]);
                Table.Clear(i, Extra);
                FinishRound(i);
            }
        }

        private string Waited() =>
            _waitingFor.Count == 0 ? "over" : "waiting for " + string.Join(", ", _waitingFor.Select(k => Names[k]));

        private void Write(int i)
        {
            Thread thread = Threads[i];
            if (thread.Phase == "start") // copy the current version into new memory
            {
                _made++;
                int value = _current.Value();
                _copy = _versions.Create(value, $"v{_made}");
                Show(i, "copying", "frontier");
                thread.Phase = "update";
            }
            else if (thread.Phase == "update") // change the private copy: no reader can see it yet
            {
                _copy!.SetValue(_copy.Peek() + 1);
                Show(i, "editing", "frontier");
                thread.Phase = "publish";
            }
            else if (thread.Phase == "publish") // one pointer store makes the copy current
            {
                _old = _current;
                _current = _copy!;
                _versions.Pointer("current", _current);
                _waitingFor = Enumerable.Range(1, Threads.Count - 1).Where(k => _reading[k]).ToList();
                if (_grace)
                {
                    if (_waitingFor.Count > 0 && !_explained)
                    {
                        T.Note($"{Label(_current)} is published: readers from now on see it. Readers already inside may " +
                               $"hold {Label(_old)}, so it must stay until each of them has left");
                    }
                    T.Set("grace period", Waited());
                    thread.Phase = "waiting";
                    Show(i, "waiting", "frontier");
                }
                else
                {
                    thread.Phase = "free";
                    Show(i, "freeing", "rejected");
                }
            }
            else if (thread.Phase == "waiting")
            {
                if (_waitingFor.Count > 0)
                {
                    Spin(i);
                }
                else
                {
                    if (!_explained)
                    {
                        _explained = true;
                        T.Note($"Every reader that could have seen {Label(_old!)} has left: the grace period is over and " +
                               $"nobody can reach {Label(_old!)} any more");
                    }
                    thread.Phase = "free";
                    Show(i, "freeing", "frontier");
                }
            }
            else // free the old version
            {
                if (_waitingFor.Count > 0)
                {
                    T.Note($"The writer frees {Label(_old!)} while {string.Join(", ", _waitingFor.Select(k => Names[k]))} " +
                           "may still be reading it");
                }
                _freed.Add(_old!.Id);
                _versions.Free(_old);
                _old = null;
                T.Set("grace period", null);
                FinishRound(i);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        Machine machine;
        if (input.GetProperty("mechanism").GetString() == "rcu")
        {
            t.Legend("path", "Reading");
            t.Legend("frontier", "Writing");
            t.Legend("rejected", "Unsafe");
            t.Legend("done", "Finished");
            machine = new Rcu(input, t);
        }
        else
        {
            t.Legend("path", "Holds the lock");
            t.Legend("frontier", "Waiting");
            t.Legend("done", "Finished");
            machine = new Lock(input, t);
        }
        machine.Simulate(input.GetProperty("schedule").GetString()!);
        machine.Conclude();
    }
}
