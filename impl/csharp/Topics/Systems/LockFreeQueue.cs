// Lock-free queue (Michael and Scott): a linked list with a dummy node at the front, changed only
// by compare-and-swap. A thread reads the shared pointers into locals, decides what the next state
// should be, and installs it with one compare-and-swap that succeeds only if the pointer still has
// the value the thread read; otherwise it reads again. An enqueue takes two steps (link the node,
// then move the tail), so any thread that finds the tail lagging moves it forward itself.
//
// The same file runs a lock-free stack with a free list, to show the ABA problem: a compare-and-swap
// cannot tell "unchanged" from "changed and changed back", unless a version counter is compared too.
//
// The threads are interleaved one shared-memory step at a time by a scripted schedule.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class LockFreeQueue
{
    private const int Op = 0; // the first column of the threads table: what the thread is doing
    private const int Head = 1, Tail = 2, Next = 3, CasNext = 4, CasTail = 5, CasHead = 6; // the queue's steps and columns
    private static readonly string[] QueueColumns = ["op", "head", "tail", "next", "CAS next", "CAS tail", "CAS head"];
    private const int Top = 1, After = 2, CasTop = 3, Version = 4; // the stack's steps, and their columns
    private static readonly string[] StackColumns = ["op", "top", "next", "CAS top", "version"];
    private const int MaxSteps = 400; // the scheduler stops here whatever happens

    /// <summary>One thread: its list of operations, where it is in the current one, and its local variables.</summary>
    private sealed class Thread(List<(string Kind, int Value)> ops)
    {
        public List<(string Kind, int Value)> Ops { get; } = ops;
        public int At { get; set; } // the operation it is on
        public int Pc { get; set; } = -1; // the column of its next step; -1 between operations
        public TracedNode? Node { get; set; } // the node it is adding
        public TracedNode? First { get; set; } // its snapshot of head (queue) or top (stack)
        public TracedNode? Tail { get; set; }
        public TracedNode? Next { get; set; }
        public int Version { get; set; }
        public bool Linked { get; set; } // an enqueue has linked its node and only has the tail left to move
        public bool Stale { get; set; } // a compare-and-swap failed: the snapshot is to be thrown away and read again
        public int FailedAt { get; set; } = -1; // the column of that compare-and-swap
        public List<int> Shown { get; set; } = []; // the columns of its row that hold a snapshot or a result
        public bool Finished => At == Ops.Count;
    }

    /// <summary>What the queue and the stack share: the threads, their table, and the scheduler.</summary>
    private abstract class Machine
    {
        protected readonly Tracer T;
        protected readonly List<Thread> Threads;
        protected readonly TracedGrid Table;
        protected readonly List<string> Label = []; // by node number
        private int _failed; // compare-and-swaps that failed
        private int _running = -1;

        /// <summary>The values taken out, in the order they were taken.</summary>
        public List<int> Results { get; } = [];

        protected Machine(IReadOnlyList<string> columns, JsonElement threads, Tracer t)
        {
            T = t;
            Threads = threads.EnumerateArray().Select(ops => new Thread(ops.EnumerateArray()
                .Select(op => (op[0].GetString()!, op.GetArrayLength() > 1 ? op[1].GetInt32() : 0)).ToList())).ToList();
            Table = t.Table("threads", Enumerable.Range(0, Threads.Count).Select(i => $"T{i}").ToList(), columns);
        }

        protected string Name(TracedNode? node) => node is null ? "nil" : Label[node.Id];

        /// <summary>Write a snapshot or a result into thread i's row.</summary>
        protected void Show(int i, int column, string text)
        {
            Table.SetText(i, column, text);
            Threads[i].Shown.Add(column);
        }

        /// <summary>Move thread i to its next step. A failed compare-and-swap stays marked until the row is wiped.</summary>
        protected void Goto(int i, int column)
        {
            Thread thread = Threads[i];
            if (thread.Pc >= 0)
            {
                Table.Mark(i, thread.Pc, thread.Pc == thread.FailedAt ? "target" : "idle");
            }
            thread.Pc = column;
            if (column >= 0)
            {
                Table.Mark(i, column, "active");
            }
        }

        /// <summary>Forget thread i's snapshot: it is about to read everything again.</summary>
        private void Wipe(int i)
        {
            Thread thread = Threads[i];
            foreach (int column in thread.Shown)
            {
                Table.Clear(i, column);
            }
            if (thread.FailedAt >= 0)
            {
                Table.Mark(i, thread.FailedAt, thread.FailedAt == thread.Pc ? "active" : "idle");
            }
            thread.Shown = [];
            thread.FailedAt = -1;
            thread.Stale = false;
        }

        protected void Fail(int i, int column, string why)
        {
            Show(i, column, "fail");
            Threads[i].FailedAt = column;
            _failed++;
            T.Set("failed compare-and-swaps", _failed);
            T.Note($"T{i}: {why}");
        }

        /// <summary>Send thread i back to its first step. Its row keeps the failed attempt until it runs again.</summary>
        protected void Retry(int i, int column)
        {
            Threads[i].Stale = true;
            Goto(i, column);
        }

        protected void Finish(int i)
        {
            Thread thread = Threads[i];
            thread.At++;
            Goto(i, -1);
            if (thread.Finished)
            {
                Table.Mark(i, Op, "done");
            }
        }

        protected abstract void Begin(int i);

        protected abstract void Step(int i);

        /// <summary>Run the scripted steps, then let the threads take turns until every operation is done.</summary>
        public void Simulate(string schedule)
        {
            int steps = 0;
            int turn = 0;
            while (steps < MaxSteps && !Threads.All(thread => thread.Finished))
            {
                int i;
                if (steps < schedule.Length)
                {
                    i = schedule[steps] - '0';
                }
                else
                {
                    i = turn % Threads.Count;
                    turn++;
                }
                steps++;
                if (i >= Threads.Count || Threads[i].Finished)
                {
                    continue;
                }
                if (i != _running)
                {
                    _running = i;
                    T.Set("running", $"T{i}");
                }
                if (Threads[i].Pc < 0)
                {
                    Wipe(i);
                    Begin(i);
                }
                else if (Threads[i].Stale)
                {
                    Wipe(i);
                }
                Step(i);
            }
        }
    }

    private sealed class MichaelScottQueue : Machine
    {
        private readonly TracedNodes _nodes;
        private readonly TracedList _taken;
        private TracedNode _head;
        private TracedNode _tail;

        public MichaelScottQueue(IEnumerable<int> initial, JsonElement threads, Tracer t) : base(QueueColumns, threads, t)
        {
            _nodes = t.Nodes("queue", "list");
            _taken = t.List("dequeued");
            _head = Create(0, "D"); // the dummy node: the first value is in the node after head
            _head.Mark("visited");
            _tail = _head;
            foreach (int value in initial)
            {
                TracedNode node = Create(value, $"{value}");
                _tail.SetNext(node);
                _tail = node;
            }
            _nodes.Pointer("head", _head);
            _nodes.Pointer("tail", _tail);
        }

        private TracedNode Create(int value, string label)
        {
            TracedNode node = _nodes.Create(value, label);
            Label.Add(label);
            return node;
        }

        protected override void Begin(int i)
        {
            Thread thread = Threads[i];
            (string kind, int value) = thread.Ops[thread.At];
            Table.SetText(i, Op, kind);
            thread.Linked = false;
            if (kind == "enq")
            {
                thread.Node = Create(value, $"{value}"); // private until it is linked
                Goto(i, Tail);
            }
            else
            {
                Goto(i, Head);
            }
        }

        /// <summary>Thread i takes its next step: one read or one compare-and-swap of shared memory.</summary>
        protected override void Step(int i)
        {
            Thread thread = Threads[i];
            bool enqueue = thread.Ops[thread.At].Kind == "enq";
            if (thread.Pc == Head)
            {
                thread.First = _head;
                Show(i, Head, Name(thread.First));
                Goto(i, Tail);
            }
            else if (thread.Pc == Tail)
            {
                thread.Tail = _tail;
                Show(i, Tail, Name(thread.Tail));
                Goto(i, Next);
            }
            else if (thread.Pc == Next)
            {
                thread.Next = enqueue ? thread.Tail!.Next : thread.First!.Next;
                Show(i, Next, Name(thread.Next));
                if (enqueue)
                {
                    if (thread.Next is null)
                    {
                        Goto(i, CasNext);
                    }
                    else
                    {
                        T.Note($"T{i}: a node already follows the tail it read, so the tail is lagging. Help it forward first");
                        Goto(i, CasTail);
                    }
                }
                else if (thread.First != thread.Tail)
                {
                    Goto(i, CasHead);
                }
                else if (thread.Next is null)
                {
                    T.Note($"T{i}: head and tail are the same node and nothing follows it: the queue is empty");
                    Finish(i);
                }
                else
                {
                    T.Note($"T{i}: head and tail are the same node, yet a node follows it: the tail is lagging. "
                        + "Help it forward first");
                    Goto(i, CasTail);
                }
            }
            else if (thread.Pc == CasNext)
            {
                // Link the new node after the tail this thread read, if nothing follows it yet.
                if (thread.Tail!.Next is null)
                {
                    thread.Tail.SetNext(thread.Node);
                    Show(i, CasNext, "ok");
                    thread.Linked = true;
                    Goto(i, CasTail);
                }
                else
                {
                    Fail(i, CasNext,
                        $"{Name(thread.Tail)}.next is no longer nil: another thread linked its node first. Read again");
                    Retry(i, Tail);
                }
            }
            else if (thread.Pc == CasTail)
            {
                // Move the shared tail on, if it is still the node this thread read.
                TracedNode target = (thread.Linked ? thread.Node : thread.Next)!;
                if (_tail == thread.Tail)
                {
                    _tail = target;
                    _nodes.Pointer("tail", target);
                    Show(i, CasTail, "ok");
                }
                else if (thread.Linked)
                {
                    Fail(i, CasTail, "the tail has moved already: another thread helped. Nothing is left to do");
                }
                else
                {
                    Fail(i, CasTail, "the tail has moved already. Read again");
                }
                if (thread.Linked)
                {
                    Finish(i);
                }
                else
                {
                    Retry(i, enqueue ? Tail : Head);
                }
            }
            else
            {
                // CasHead: move the shared head on, if it is still the node this thread read.
                if (_head == thread.First)
                {
                    TracedNode old = _head;
                    _head = thread.Next!;
                    _nodes.Pointer("head", _head);
                    int value = _head.Value();
                    _head.Mark("visited"); // the node whose value was taken is the new dummy
                    _nodes.Free(old);
                    _taken.Append(value);
                    Results.Add(value);
                    Show(i, CasHead, "ok");
                    Finish(i);
                }
                else
                {
                    Fail(i, CasHead, "the head has moved: another thread took that value. Read again");
                    Retry(i, Head);
                }
            }
        }

        /// <summary>The values in the queue, front first, untraced.</summary>
        public List<int> Contents()
        {
            List<int> values = [];
            for (TracedNode? node = _head.Next; node is not null; node = node.Next)
            {
                values.Add(node.Peek());
            }
            return values;
        }
    }

    /// <summary>A lock-free stack whose popped nodes go to a free list and are handed out again, oldest first.</summary>
    private sealed class TreiberStack : Machine
    {
        private readonly bool _versioned;
        private readonly TracedNodes _nodes;
        private readonly TracedList _taken;
        private readonly List<int> _value = []; // by node number
        private readonly List<TracedNode> _free = [];
        private TracedNode? _top;
        private int _changes; // successful compare-and-swaps of top: the version counter, when one is used

        public TreiberStack(IEnumerable<int> initial, JsonElement threads, bool versioned, Tracer t)
            : base(versioned ? StackColumns : StackColumns[..4], threads, t)
        {
            _versioned = versioned;
            _nodes = t.Nodes("stack", "list");
            _taken = t.List("popped");
            TracedNode? below = null;
            foreach (int value in initial)
            {
                // The top of the stack comes first.
                TracedNode node = Allocate(value);
                if (below is null)
                {
                    _top = node;
                }
                else
                {
                    below.SetNext(node);
                }
                below = node;
            }
            _nodes.Pointer("top", _top);
            if (versioned)
            {
                t.Set("version", 0);
            }
        }

        /// <summary>A node for the value: the one freed longest ago, or a new one if none is free.</summary>
        private TracedNode Allocate(int value)
        {
            TracedNode node;
            if (_free.Count > 0)
            {
                node = _free[0];
                _free.RemoveAt(0);
                node.Mark("idle");
                _value[node.Id] = value;
            }
            else
            {
                string label = ((char)('A' + Label.Count)).ToString();
                node = _nodes.Create(value, label);
                Label.Add(label);
                _value.Add(value);
            }
            node.Note($"{value}");
            return node;
        }

        protected override void Begin(int i)
        {
            Thread thread = Threads[i];
            Table.SetText(i, Op, thread.Ops[thread.At].Kind);
            thread.Node = null;
            Goto(i, Top);
        }

        /// <summary>Thread i takes its next step: one read or one compare-and-swap of shared memory.</summary>
        protected override void Step(int i)
        {
            Thread thread = Threads[i];
            (string kind, int pushed) = thread.Ops[thread.At];
            if (thread.Pc == Top)
            {
                if (kind == "push" && thread.Node is null)
                {
                    thread.Node = Allocate(pushed);
                }
                thread.First = _top;
                thread.Version = _changes;
                Show(i, Top, Name(thread.First));
                if (_versioned)
                {
                    Show(i, Version, $"{thread.Version}");
                }
                if (kind == "push")
                {
                    thread.Node!.SetNext(thread.First); // its own node, not yet shared
                    Goto(i, CasTop);
                }
                else if (thread.First is null)
                {
                    T.Note($"T{i}: top is nil: the stack is empty");
                    Finish(i);
                }
                else
                {
                    Goto(i, After);
                }
            }
            else if (thread.Pc == After)
            {
                thread.Next = thread.First!.Next;
                Show(i, After, Name(thread.Next));
                Goto(i, CasTop);
            }
            else
            {
                // CasTop: change the shared top, if it is still the node (and the version) this thread read.
                bool sameNode = _top == thread.First;
                if (sameNode && (thread.Version == _changes || !_versioned))
                {
                    if (thread.Version != _changes)
                    {
                        T.Note($"T{i}: top is {Name(_top)}, as it was when T{i} read it, so the compare-and-swap "
                            + $"succeeds. But top changed {_changes - thread.Version} times in between: "
                            + $"this is not the {Name(_top)} that T{i} saw");
                    }
                    if (kind == "push")
                    {
                        _top = thread.Node;
                    }
                    else
                    {
                        _top = thread.Next;
                        _taken.Append(_value[thread.First!.Id]);
                        Results.Add(_value[thread.First.Id]);
                        _free.Add(thread.First);
                        thread.First.Mark("frontier");
                    }
                    _changes++;
                    _nodes.Pointer("top", _top);
                    if (_versioned)
                    {
                        T.Set("version", _changes);
                    }
                    Show(i, CasTop, "ok");
                    Finish(i);
                }
                else
                {
                    if (sameNode)
                    {
                        Fail(i, CasTop, $"top is {Name(_top)} again, but the version is {_changes}, "
                            + $"not {thread.Version}: the stack changed in between. Read again");
                    }
                    else
                    {
                        Fail(i, CasTop, "top has changed. Read again");
                    }
                    Retry(i, Top);
                }
            }
        }

        /// <summary>The values on the stack, top first, untraced. Follows at most as many links as there are nodes.</summary>
        public List<int> Contents()
        {
            List<int> values = [];
            TracedNode? node = _top;
            while (node is not null && values.Count < Label.Count)
            {
                values.Add(_value[node.Id]);
                node = node.Next;
            }
            return values;
        }

        /// <summary>Is free memory linked into the stack?</summary>
        public bool Corrupt()
        {
            TracedNode? node = _top;
            for (int k = 0; k < Label.Count + 1; k++)
            {
                if (node is null)
                {
                    return false;
                }
                if (_free.Contains(node))
                {
                    return true;
                }
                node = node.Next;
            }
            return true; // more links than nodes: the stack goes round in a circle
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Next step");
        t.Legend("target", "Failed compare-and-swap");
        t.Legend("done", "Thread finished");
        List<int> initial = input.GetProperty("initial").EnumerateArray().Select(v => v.GetInt32()).ToList();
        if (input.GetProperty("structure").GetString() == "queue")
        {
            t.Legend("visited", "Dummy node");
            var queue = new MichaelScottQueue(initial, input.GetProperty("threads"), t);
            queue.Simulate(input.GetProperty("schedule").GetString()!);
            t.Set("left in the queue", string.Join(" ", queue.Contents()));
        }
        else
        {
            t.Legend("frontier", "Free memory");
            var stack = new TreiberStack(initial, input.GetProperty("threads"), input.GetProperty("versioned").GetBoolean(), t);
            stack.Simulate(input.GetProperty("schedule").GetString()!);
            t.Set("left on the stack", string.Join(" ", stack.Contents()));
            if (stack.Corrupt())
            {
                t.Note("The stack is corrupt: top leads to free memory, which the allocator may hand out again at any time");
            }
        }
    }
}
