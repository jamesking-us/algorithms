// Text CRDT (a replicated growable array): several replicas of one text are edited at the same time,
// with no lock and no server deciding the order. Every character has an identity that never changes, made
// of a counter and the replica that typed it. An insertion names the character it goes after, and a
// deletion names the character it removes, which stays in the list as a tombstone so that later operations
// can still refer to it. Replicas apply each other's operations in whatever order they arrive and end with
// the same text.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class TextCrdt
{
    public const int Sites = 4; // an identity is counter * Sites + site, so identities compare by counter, then by site
    public const string SiteNames = "sAB"; // site 0 wrote the starting text, sites 1 and 2 are the replicas A and B
    public const int Start = 0; // the identity of the marker before the first character

    /// <summary>An identity as it is shown: the site and the counter, such as A5.</summary>
    public static string IdName(int identity) => SiteNames[identity % Sites] + (identity / Sites).ToString();

    public sealed class Operation
    {
        public bool Insert { get; } // an insertion or a deletion
        public int Identity { get; } // of the new character (0 for a deletion)
        public int Reference { get; } // the character to insert after, or the character to delete
        public char Char { get; }
        public int Number { get; set; } = -1; // its row in the table of operations, once it has one

        public Operation(bool insert, int identity, int reference, char ch)
        {
            Insert = insert;
            Identity = identity;
            Reference = reference;
            Char = ch;
        }

        public string Describe() =>
            Insert ? $"{IdName(Identity)}: put {Char} after {IdName(Reference)}" : $"delete {IdName(Reference)}";
    }

    public sealed class Replica
    {
        public int Site { get; }
        private int clock; // the largest counter this replica has seen
        private readonly List<int> ids = [Start]; // the identity of every element, in text order; element 0 is the start marker
        private readonly List<char> chars = ['^'];
        private readonly List<bool> deleted = [false];
        private readonly List<Operation> waiting = []; // operations that arrived before the character they refer to
        private readonly TracedNodes nodes;
        private readonly List<TracedNode> picture = [];

        public Replica(int site, string start, Tracer t)
        {
            Site = site;
            clock = start.Length;
            nodes = t.Nodes("replica " + SiteNames[site], "list");
            picture.Add(nodes.Create(0, "^"));
            for (int k = 0; k < start.Length; k++)
            {
                Place(k + 1, (k + 1) * Sites, start[k]);
            }
        }

        /// <summary>What a reader of this replica sees: the characters that are not deleted.</summary>
        public string Text()
        {
            var sb = new StringBuilder();
            for (int k = 1; k < ids.Count; k++)
            {
                if (!deleted[k])
                {
                    sb.Append(chars[k]);
                }
            }
            return sb.ToString();
        }

        /// <summary>Where the element with this identity is, or -1 if it has not arrived here.</summary>
        private int Find(int identity)
        {
            for (int k = 0; k < ids.Count; k++)
            {
                if (ids[k] == identity)
                {
                    return k;
                }
            }
            return -1;
        }

        /// <summary>The element that is visible character number `position`, counting from 1; 0 is the
        /// start marker.</summary>
        private int Visible(int position)
        {
            int k = 0;
            int seen = 0;
            while (seen < position)
            {
                k++;
                if (!deleted[k])
                {
                    seen++;
                }
            }
            return k;
        }

        /// <summary>Put a new element at index `at` of the list.</summary>
        private void Place(int at, int identity, char ch)
        {
            TracedNode node = nodes.Create(identity / Sites, ch.ToString());
            node.Note(IdName(identity));
            if (at < picture.Count)
            {
                node.SetNext(picture[at]);
            }
            picture[at - 1].SetNext(node);
            ids.Insert(at, identity);
            chars.Insert(at, ch);
            deleted.Insert(at, false);
            picture.Insert(at, node);
        }

        /// <summary>The user of this replica types a character after visible character `position`
        /// (0: at the start).</summary>
        public Operation Type(int position, char ch)
        {
            clock++;
            var operation = new Operation(true, clock * Sites + Site, ids[Visible(position)], ch);
            Apply(operation);
            return operation;
        }

        /// <summary>The user of this replica deletes visible character number `position`, counting
        /// from 1.</summary>
        public Operation Erase(int position)
        {
            var operation = new Operation(false, 0, ids[Visible(position)], ' ');
            Apply(operation);
            return operation;
        }

        /// <summary>Apply an operation, local or from another replica. Return false, changing nothing,
        /// if the character it refers to has not arrived here yet.</summary>
        private bool Apply(Operation operation)
        {
            int at = Find(operation.Reference);
            if (at < 0)
            {
                return false;
            }
            if (!operation.Insert)
            {
                deleted[at] = true;
                picture[at].Mark("rejected"); // a tombstone: hidden from readers, kept as an anchor
                return true;
            }
            clock = Math.Max(clock, operation.Identity / Sites);
            at++;
            // Others may have inserted after the same character. The larger identity goes first, on every
            // replica, so skip the elements here that outrank the new one.
            while (at < ids.Count && ids[at] > operation.Identity)
            {
                at++;
            }
            Place(at, operation.Identity, operation.Char);
            picture[at].Mark("done");
            return true;
        }

        /// <summary>Take an operation from the network. Return the operations that could now be
        /// applied: this one and any that were waiting for it, or none if it has to wait itself.</summary>
        public List<Operation> Receive(Operation operation)
        {
            if (!Apply(operation))
            {
                waiting.Add(operation);
                return [];
            }
            List<Operation> applied = [operation];
            bool progress = true;
            while (progress)
            {
                progress = false;
                for (int k = 0; k < waiting.Count; k++)
                {
                    if (Apply(waiting[k]))
                    {
                        applied.Add(waiting[k]);
                        waiting.RemoveAt(k);
                        progress = true;
                        break;
                    }
                }
            }
            return applied;
        }
    }

    /// <summary>Two replicas, the operations they have made, and a table of where each operation has got
    /// to.</summary>
    public sealed class Session
    {
        private readonly Tracer t;
        public Replica[] Replicas { get; }
        public List<Operation> Operations { get; } = [];
        private readonly List<bool[]> delivered = []; // for each operation, whether each replica has been sent it
        private readonly TracedGrid table;

        public Session(string start, Tracer t)
        {
            this.t = t;
            var a = new Replica(1, start, t);
            var b = new Replica(2, start, t);
            Replicas = [a, b];
            table = t.Table("operations", [], ["at A", "at B"]);
            ShowText();
        }

        private void ShowText()
        {
            foreach (Replica replica in Replicas)
            {
                t.Set(SiteNames[replica.Site] + " reads", replica.Text());
            }
        }

        /// <summary>Record an operation that replica `by` has just made and applied to itself.</summary>
        public void Made(Operation operation, int by)
        {
            int row = table.AddRow(operation.Describe());
            operation.Number = row;
            Operations.Add(operation);
            delivered.Add([by == 0, by == 1]);
            table.SetText(row, by, "made");
            table.Mark(row, by, "done");
            table.SetText(row, 1 - by, "...");
            table.Mark(row, 1 - by, "frontier");
            ShowText();
        }

        /// <summary>The network hands operation `number` to replica `to`.</summary>
        public void Deliver(int number, int to)
        {
            if (delivered[number][to])
            {
                return;
            }
            delivered[number][to] = true;
            List<Operation> applied = Replicas[to].Receive(Operations[number]);
            if (applied.Count == 0)
            {
                table.SetText(number, to, "wait");
                table.Mark(number, to, "visited");
                t.Note($"Replica {SiteNames[to + 1]} has not yet seen {IdName(Operations[number].Reference)}, " +
                       "which this operation refers to: it is set aside until that character arrives");
            }
            foreach (Operation operation in applied)
            {
                table.SetText(operation.Number, to, "ok");
                table.Mark(operation.Number, to, "done");
            }
            ShowText();
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Deleted: a tombstone");
        t.Legend("done", "Applied");
        t.Legend("frontier", "On its way");
        t.Legend("visited", "Waiting for its anchor");
        var session = new Session(input.GetProperty("start").GetString()!, t);
        foreach (JsonElement step in input.GetProperty("steps").EnumerateArray())
        {
            string action = step.GetProperty("do").GetString()!;
            if (action == "deliver")
            {
                session.Deliver(step.GetProperty("operation").GetInt32() - 1,
                                step.GetProperty("to").GetString() == "A" ? 0 : 1);
                continue;
            }
            int by = step.GetProperty("at").GetString() == "A" ? 0 : 1;
            int position = step.GetProperty("position").GetInt32();
            if (action == "insert")
            {
                char ch = step.GetProperty("char").GetString()![0];
                Operation typed = session.Replicas[by].Type(position, ch);
                session.Made(typed, by);
            }
            else
            {
                Operation erased = session.Replicas[by].Erase(position);
                session.Made(erased, by);
            }
        }
        for (int number = 0; number < session.Operations.Count; number++) // whatever is still on its way arrives in the end
        {
            for (int to = 0; to < 2; to++)
            {
                session.Deliver(number, to);
            }
        }
        string a = session.Replicas[0].Text();
        string b = session.Replicas[1].Text();
        if (a != b)
        {
            t.Note($"The replicas disagree: A reads {a} and B reads {b}");
        }
        else if (input.TryGetProperty("meant", out JsonElement meant) && a != meant.GetString())
        {
            t.Note($"Both replicas read {a}. They agree, but each author meant {meant.GetString()}: the same text " +
                   "everywhere is all that is promised, not the text anyone wanted");
        }
        else
        {
            t.Note($"Both replicas read {a}: the same operations, applied in different orders, gave the same text");
        }
    }
}
