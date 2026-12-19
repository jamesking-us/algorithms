// Tomasulo's algorithm: instructions are issued in program order into reservation stations, and each
// starts executing as soon as its operands are ready, whatever came before it. A station waiting for an
// operand records which station will produce it (a tag) instead of a register name, and the register
// status table says which station will write each register: this renaming removes the false
// write-after-read and write-after-write hazards, so only true data dependences make an instruction wait.
// Finished results are broadcast on a common data bus, one a cycle, to every station and register waiting
// for that tag.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class Tomasulo
{
    private const int Issue = 0, Execute = 1, Write = 2; // columns of the instructions table
    private const int Op = 0, Vj = 1, Vk = 2, Qj = 3, Qk = 4, Left = 5; // columns of the stations table
    private const int ValueRow = 0, Waiting = 1; // rows of the registers table
    private const int Registers = 8;

    /// <summary>Cycles of execution.</summary>
    public static int Latency(string op) => op switch
    {
        "ADD" or "SUB" => 2,
        "MUL" => 4,
        _ => 8,
    };

    public static int Compute(string op, int a, int b) => op switch
    {
        "ADD" => a + b,
        "SUB" => a - b,
        "MUL" => a * b,
        _ => b == 0 ? 0 : a / b, // this toy machine defines x / 0 as 0; division truncates toward zero
    };

    private sealed record Instruction(string Op, int Dest, int Left, int Right);

    /// <summary>A reservation station: the instruction it holds, and for each operand a value or the tag of the
    /// station that will produce it.</summary>
    private sealed class Station(string name, bool adds)
    {
        public string Name { get; } = name;
        public bool Adds { get; } = adds; // ADD and SUB go to add stations, MUL and DIV to multiply stations
        public bool Busy { get; set; }
        public int Instruction { get; set; } = -1;
        public string Op { get; set; } = "";
        public int SourceJ { get; set; } // the registers it reads, to explain renaming
        public int SourceK { get; set; }
        public int Vj { get; set; }
        public int Vk { get; set; }
        public string Qj { get; set; } = ""; // "" when the value is present
        public string Qk { get; set; } = "";
        public int ReadyAt { get; set; } // the cycle its last operand arrived; it may start the cycle after
        public int Started { get; set; } // 0 until execution starts
        public int Left { get; set; }
        public int Finished { get; set; } // the cycle execution finished, 0 until then
        public int Result { get; set; }
    }

    private readonly Tracer _t;
    private readonly List<Instruction> _program;
    private readonly TracedGrid _instructions;
    private readonly List<Station> _stations = [];
    private readonly TracedGrid _table;
    private readonly TracedGrid _registers;
    private readonly int[] _value;
    private readonly string[] _status = Enumerable.Repeat("", Registers).ToArray(); // who will write each register
    private readonly HashSet<string> _explained = [];
    private int _issued;
    private bool _broadcasting; // the common data bus variable is showing a result
    private int _written;

    private Tomasulo(List<Instruction> program, int[] values, int adders, int multipliers, Tracer t)
    {
        _t = t;
        _program = program;
        _instructions = t.Table("instructions",
            program.Select((op, i) => $"{i + 1} {op.Op} F{op.Dest},F{op.Left},F{op.Right}").ToList(), ["issue", "execute", "write"]);
        for (int k = 0; k < adders; k++)
        {
            _stations.Add(new Station($"Add{k + 1}", true));
        }
        for (int k = 0; k < multipliers; k++)
        {
            _stations.Add(new Station($"Mult{k + 1}", false));
        }
        _table = t.Table("stations", _stations.Select(s => s.Name).ToList(), ["op", "Vj", "Vk", "Qj", "Qk", "left"]);
        _registers = t.Table("registers", ["value", "waiting for"], Enumerable.Range(0, Registers).Select(r => $"F{r}").ToList());
        _value = (int[])values.Clone();
        for (int r = 0; r < Registers; r++)
        {
            _registers.Set(ValueRow, r, values[r]);
        }
    }

    private void Explain(string key, string text)
    {
        if (_explained.Add(key))
        {
            _t.Note(text);
        }
    }

    /// <summary>The oldest finished instruction broadcasts its result on the common data bus.</summary>
    private void WriteResult(int cycle)
    {
        int best = -1;
        for (int k = 0; k < _stations.Count; k++)
        {
            Station s = _stations[k];
            if (s.Busy && s.Finished > 0 && s.Finished < cycle && (best < 0 || s.Instruction < _stations[best].Instruction))
            {
                best = k;
            }
        }
        if (best < 0)
        {
            if (_broadcasting)
            {
                _broadcasting = false;
                _t.Set("common data bus", null);
            }
            return;
        }
        Station done = _stations[best];
        _instructions.Set(done.Instruction, Write, cycle);
        _instructions.Mark(done.Instruction, Write, "done");
        _broadcasting = true;
        _t.Set("common data bus", $"{done.Name} = {done.Result}");
        for (int k = 0; k < _stations.Count; k++)
        {
            Station s = _stations[k];
            if (s.Busy && s.Qj == done.Name)
            {
                s.Vj = done.Result;
                s.Qj = "";
                s.ReadyAt = cycle;
                _table.Clear(k, Qj);
                _table.Set(k, Vj, done.Result);
            }
            if (s.Busy && s.Qk == done.Name)
            {
                s.Vk = done.Result;
                s.Qk = "";
                s.ReadyAt = cycle;
                _table.Clear(k, Qk);
                _table.Set(k, Vk, done.Result);
            }
        }
        int target = _program[done.Instruction].Dest;
        if (_status[target] == done.Name)
        {
            _status[target] = "";
            _value[target] = done.Result;
            _registers.Set(ValueRow, target, done.Result);
            _registers.Clear(Waiting, target);
        }
        else
        {
            Explain("waw", $"A later instruction has taken over F{target} since {done.Name} issued, so this result goes " +
                           $"only to the stations waiting for {done.Name}, never into F{target}: the write-after-write " +
                           "hazard is gone");
        }
        for (int column = 0; column < 6; column++)
        {
            _table.Clear(best, column);
        }
        _table.Mark(best, Op, "idle");
        done.Busy = false;
        _written++;
    }

    /// <summary>Every station whose operands are all present counts down its latency.</summary>
    private void ExecuteAll(int cycle)
    {
        for (int k = 0; k < _stations.Count; k++)
        {
            Station s = _stations[k];
            if (!s.Busy || s.Finished > 0 || s.Qj != "" || s.Qk != "" || s.ReadyAt >= cycle)
            {
                continue;
            }
            if (s.Started == 0)
            {
                s.Started = cycle;
                s.Left = Latency(s.Op);
                _instructions.SetText(s.Instruction, Execute, $"{cycle}-");
                _instructions.Mark(s.Instruction, Execute, "active");
                _table.Mark(k, Op, "active");
            }
            s.Left--;
            _table.Set(k, Left, s.Left);
            if (s.Left == 0)
            {
                s.Finished = cycle;
                s.Result = Compute(s.Op, s.Vj, s.Vk);
                _instructions.SetText(s.Instruction, Execute, $"{s.Started}-{cycle}");
                _instructions.Mark(s.Instruction, Execute, "idle");
                _table.Mark(k, Op, "target");
            }
        }
    }

    /// <summary>The next instruction in program order goes to a free station of its kind, if there is one.</summary>
    private void IssueNext(int cycle)
    {
        if (_issued == _program.Count)
        {
            return;
        }
        Instruction next = _program[_issued];
        bool adds = next.Op is "ADD" or "SUB";
        int free = _stations.FindIndex(s => s.Adds == adds && !s.Busy);
        if (free < 0)
        {
            Explain("stall", $"No {(adds ? "add" : "multiply")} station is free: instruction {_issued + 1} cannot issue, " +
                             "and the ones behind it wait too, since issue is in order");
            return;
        }
        int d = next.Dest;
        foreach (Station other in _stations) // does a waiting instruction still need the old value of dest?
        {
            if (other.Busy && other.Started == 0 && (other.SourceJ == d || other.SourceK == d))
            {
                string tag = other.SourceJ == d ? other.Qj : other.Qk;
                string held = tag == "" ? $"the value of F{d}" : $"the tag {tag}";
                Explain("war", $"{other.Name} has not started and reads F{d}, which instruction {_issued + 1} is about to " +
                               $"overwrite. It already holds {held}, so the overwrite may go ahead: the write-after-read " +
                               "hazard is gone");
            }
        }
        Station s = _stations[free];
        s.Busy = true;
        s.Instruction = _issued;
        s.Op = next.Op;
        s.SourceJ = next.Left;
        s.SourceK = next.Right;
        s.Started = 0;
        s.Finished = 0;
        s.ReadyAt = cycle;
        _instructions.Set(_issued, Issue, cycle);
        _table.SetText(free, Op, $"{_issued + 1} {next.Op}");
        _table.Mark(free, Op, "frontier");
        if (_status[next.Left] != "")
        {
            s.Qj = _status[next.Left];
            _table.SetText(free, Qj, s.Qj);
        }
        else
        {
            s.Qj = "";
            s.Vj = _registers.Get(ValueRow, next.Left);
            _table.Set(free, Vj, s.Vj);
        }
        if (_status[next.Right] != "")
        {
            s.Qk = _status[next.Right];
            _table.SetText(free, Qk, s.Qk);
        }
        else
        {
            s.Qk = "";
            s.Vk = _registers.Get(ValueRow, next.Right);
            _table.Set(free, Vk, s.Vk);
        }
        _status[d] = s.Name;
        _registers.SetText(Waiting, d, s.Name);
        _issued++;
    }

    /// <summary>Cycle until every instruction has written its result. Returns the number of cycles.</summary>
    private int RunAll()
    {
        int cycle = 0;
        while (_written < _program.Count)
        {
            cycle++;
            _t.Set("cycle", cycle);
            WriteResult(cycle);
            ExecuteAll(cycle);
            IssueNext(cycle);
        }
        return cycle;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Waiting for an operand");
        t.Legend("active", "Executing");
        t.Legend("target", "Result waiting for the bus");
        t.Legend("done", "Result written");
        List<Instruction> program = input.GetProperty("program").EnumerateArray()
            .Select(op => new Instruction(op[0].GetString()!, int.Parse(op[1].GetString()![1..]),
                int.Parse(op[2].GetString()![1..]), int.Parse(op[3].GetString()![1..]))).ToList();
        int[] values = input.GetProperty("registers").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var machine = new Tomasulo(program, values, input.GetProperty("adders").GetInt32(),
            input.GetProperty("multipliers").GetInt32(), t);
        int cycles = machine.RunAll();
        int serial = program.Sum(op => Latency(op.Op) + 2);
        t.Note($"{program.Count} instructions in {cycles} cycles; one at a time, issue, execute and write would take {serial}");
    }
}
