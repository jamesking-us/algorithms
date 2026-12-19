// MESI cache coherence: several cores each keep copies of memory lines in a private cache, and every
// copy is in one of four states. Modified: the only copy, changed, memory is stale. Exclusive: the only
// copy, unchanged. Shared: one of several unchanged copies. Invalid: unusable. A core that misses, or
// wants to write a line it does not own, puts a message on the shared bus; every other cache watches the
// bus (snoops) and gives up or downgrades its copy, writing a modified line back to memory first. So at
// any moment a line has either one writer or any number of readers.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class MesiCoherence
{
    private const int Read = 0, ReadExclusive = 1, Invalidate = 2, WriteBack = 3; // bus messages, as counted
    private static readonly string[] Messages = ["read", "read-excl", "invalidate", "write-back"];

    private static string MarkOf(char state) => state switch
    {
        'M' => "path",
        'E' => "done",
        'S' => "tree",
        _ => "rejected",
    };

    private static string LineName(int line) => ((char)('A' + line)).ToString();

    private static string WordsOf(int[] data) => string.Join(",", data);

    /// <summary>One line of a core's cache: which memory line it holds, in what state, and the words.</summary>
    private sealed class Line(int words)
    {
        public int Number { get; set; } = -1; // the memory line held, -1 if none
        public char State { get; set; } = 'I';
        public int[] Data { get; set; } = new int[words];
    }

    /// <summary>The memory, the cores' caches and the bus that joins them.</summary>
    private sealed class Bus
    {
        private readonly Tracer _t;
        private readonly int _slots;
        private readonly int[][] _memory;
        private readonly Line[][] _caches;
        private readonly TracedGrid _table;
        private readonly TracedGrid _messages;
        private readonly HashSet<string> _explained = [];

        public int[] Count { get; } = [0, 0, 0, 0];

        public Bus(int cores, int slots, int lines, int words, Tracer t)
        {
            _t = t;
            _slots = slots;
            _memory = Enumerable.Range(0, lines).Select(_ => new int[words]).ToArray();
            _caches = Enumerable.Range(0, cores).Select(_ => Enumerable.Range(0, slots).Select(_ => new Line(words)).ToArray()).ToArray();
            _table = t.Table("caches", Enumerable.Range(0, cores).Select(c => $"core {c}").Append("memory").ToList(),
                Enumerable.Range(0, lines).Select(LineName).ToList());
            _messages = t.Table("bus messages", Messages, ["sent"]);
            for (int message = 0; message < Messages.Length; message++)
            {
                _messages.Set(message, 0, 0);
            }
            for (int line = 0; line < lines; line++)
            {
                ShowMemory(line);
            }
        }

        private Line Slot(int core, int line) => _caches[core][line % _slots];

        /// <summary>A note the first time each situation arises.</summary>
        private void Explain(string key, string text)
        {
            if (_explained.Add(key))
            {
                _t.Note(text);
            }
        }

        private void Send(int message)
        {
            Count[message]++;
            _messages.Set(message, 0, Count[message]);
        }

        private void ShowMemory(int line) => _table.SetText(_caches.Length, line, WordsOf(_memory[line]));

        /// <summary>Draw a core's copy of a line: its state, and its words if they can be used.</summary>
        private void Show(int core, Line entry)
        {
            string text = entry.State == 'I' ? "I" : $"{entry.State} {WordsOf(entry.Data)}";
            _table.SetText(core, entry.Number, text);
            _table.Mark(core, entry.Number, MarkOf(entry.State));
        }

        private void SetState(int core, Line entry, char state)
        {
            entry.State = state;
            Show(core, entry);
        }

        /// <summary>A modified copy goes back to memory, which is up to date again.</summary>
        private void WriteBackLine(Line entry)
        {
            Send(WriteBack);
            _memory[entry.Number] = (int[])entry.Data.Clone();
            ShowMemory(entry.Number);
        }

        /// <summary>The slot of a core's cache where a line goes, emptied if it holds another line.</summary>
        private Line MakeRoom(int core, int line)
        {
            Line entry = Slot(core, line);
            if (entry.Number != line && entry.Number >= 0)
            {
                string name = LineName(entry.Number);
                if (entry.State == 'M')
                {
                    Explain("evict", $"Core {core} needs the slot that holds line {name}, which it has modified: " +
                                     $"it writes {name} back to memory before dropping it");
                    WriteBackLine(entry);
                }
                _table.Clear(core, entry.Number);
                _table.Mark(core, entry.Number, "idle");
                entry.Number = -1;
                entry.State = 'I';
            }
            return entry;
        }

        /// <summary>Every other cache sees the message about a line: a modified copy is written back; for a read
        /// the copies become shared, for a read-exclusive or an invalidate they become invalid. Returns whether
        /// any other cache held a copy.</summary>
        private bool Snoop(int core, int line, bool exclusive)
        {
            string name = LineName(line);
            bool shared = false;
            for (int other = 0; other < _caches.Length; other++)
            {
                Line entry = Slot(other, line);
                if (other == core || entry.Number != line || entry.State == 'I')
                {
                    continue;
                }
                shared = true;
                if (entry.State == 'M')
                {
                    Explain("flush", $"Core {other} holds {name} modified, so memory is stale: it writes the line back " +
                                     $"as it answers core {core}");
                    WriteBackLine(entry);
                }
                if (exclusive)
                {
                    SetState(other, entry, 'I');
                }
                else if (entry.State != 'S')
                {
                    SetState(other, entry, 'S');
                }
            }
            return shared;
        }

        public void ReadWord(int core, int address, int words)
        {
            int line = address / words;
            string name = LineName(line);
            Line entry = Slot(core, line);
            if (entry.Number == line && entry.State != 'I')
            {
                _t.Set("bus", $"nothing: core {core} has {name} ({entry.State})");
                return;
            }
            entry = MakeRoom(core, line);
            _t.Set("bus", $"core {core}: read {name}");
            Send(Read);
            bool shared = Snoop(core, line, false);
            entry.Number = line;
            entry.Data = (int[])_memory[line].Clone();
            SetState(core, entry, shared ? 'S' : 'E');
            if (!shared)
            {
                Explain("exclusive", $"No other cache has {name}: core {core} gets it Exclusive, and may later write " +
                                     "it without asking anyone");
            }
            else
            {
                Explain("shared", $"Another cache has {name} too: both copies are Shared, and either core must ask " +
                                  "before writing");
            }
        }

        public void WriteWord(int core, int address, int words, int value)
        {
            int line = address / words;
            int word = address % words;
            string name = LineName(line);
            Line entry = Slot(core, line);
            if (entry.Number == line && (entry.State == 'M' || entry.State == 'E'))
            {
                if (entry.State == 'E')
                {
                    Explain("silent", $"Core {core} holds {name} Exclusive: it writes without a bus message, and the " +
                                      "line becomes Modified");
                }
                _t.Set("bus", $"nothing: core {core} owns {name}");
            }
            else if (entry.Number == line && entry.State == 'S')
            {
                _t.Set("bus", $"core {core}: invalidate {name}");
                Send(Invalidate);
                Snoop(core, line, true);
                Explain("invalidate", $"Core {core} has {name} Shared: before writing it tells the other caches to " +
                                      "drop their copies");
            }
            else
            {
                entry = MakeRoom(core, line);
                _t.Set("bus", $"core {core}: read-exclusive {name}");
                Send(ReadExclusive);
                Snoop(core, line, true);
                entry.Number = line;
                entry.Data = (int[])_memory[line].Clone();
                Explain("rfo", $"Core {core} does not have {name}: it reads it for ownership, which invalidates every " +
                               "other copy in the same message");
            }
            entry.Data[word] = value;
            SetState(core, entry, 'M');
        }
    }

    /// <summary>An operation as it is shown in the program queue, such as "c1 write A0=5".</summary>
    private static string Describe(JsonElement op, int words)
    {
        int address = op[2].GetInt32();
        string where = LineName(address / words) + (address % words);
        if (op[1].GetString() == "read")
        {
            return $"c{op[0].GetInt32()} read {where}";
        }
        return $"c{op[0].GetInt32()} write {where}={op[3].GetInt32()}";
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Modified");
        t.Legend("done", "Exclusive");
        t.Legend("tree", "Shared");
        t.Legend("rejected", "Invalid");
        int words = input.GetProperty("words").GetInt32();
        var bus = new Bus(input.GetProperty("cores").GetInt32(), input.GetProperty("slots").GetInt32(),
            input.GetProperty("lines").GetInt32(), words, t);
        TracedSymbolQueue program = t.SymbolQueue("program");
        List<JsonElement> ops = input.GetProperty("ops").EnumerateArray().ToList();
        foreach (JsonElement op in ops)
        {
            program.Push(Describe(op, words));
        }
        foreach (JsonElement op in ops)
        {
            program.Pop();
            if (op[1].GetString() == "read")
            {
                bus.ReadWord(op[0].GetInt32(), op[2].GetInt32(), words);
            }
            else
            {
                bus.WriteWord(op[0].GetInt32(), op[2].GetInt32(), words, op[3].GetInt32());
            }
        }
        t.Set("bus", null);
        t.Note($"Bus messages: {bus.Count.Sum()} for {ops.Count} operations, {bus.Count[WriteBack]} of them write-backs to memory");
    }
}
