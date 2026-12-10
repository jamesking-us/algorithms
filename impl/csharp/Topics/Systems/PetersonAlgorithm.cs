// Peterson's algorithm: mutual exclusion for two threads from plain reads and writes. A thread
// raises its flag to say it wants to enter, then gives the turn to the other thread, and waits
// while the other's flag is up and the turn is still the other's. Whoever wrote `turn` last waits.
// The threads are interleaved one shared-memory step at a time by a schedule: a scripted prefix,
// then a seeded random choice.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class PetersonAlgorithm
{
    private const int Turn = 2; // rows 0 and 1 of the shared table are the flags

    /// <summary>The steps of each thread's loop.</summary>
    private enum Step { Raise, GiveTurn, CheckFlag, CheckTurn, Critical, Lower }

    private static readonly string[] Lines =
        ["flag[me] = 1", "turn = other", "while flag[other]", "and turn == other", "critical section", "flag[me] = 0"];

    private const int MaxSteps = 200; // the scheduler stops here even if a thread has not finished

    /// <summary>Peterson's order, and two broken variants: the turn given before the flag is raised,
    /// and no turn at all.</summary>
    private static Step[] ProgramOf(string variant) => variant switch
    {
        "turn-first" => [Step.GiveTurn, Step.Raise, Step.CheckFlag, Step.CheckTurn, Step.Critical, Step.Lower],
        "flags-only" => [Step.Raise, Step.CheckFlag, Step.Critical, Step.Lower],
        _ => [Step.Raise, Step.GiveTurn, Step.CheckFlag, Step.CheckTurn, Step.Critical, Step.Lower],
    };

    private readonly Step[] _program;
    private readonly int _rounds;
    private readonly Tracer _t;
    private readonly TracedGrid _shared;
    private readonly TracedGrid _code;
    private readonly TracedPlot _chart;
    private readonly int[] _pc = new int[2]; // the position in the program of each thread's next step
    private readonly int[] _done = new int[2]; // rounds finished
    private int _inside;
    private int _most;

    public PetersonAlgorithm(string variant, int rounds, Tracer t)
    {
        _program = ProgramOf(variant);
        _rounds = rounds;
        _t = t;
        _shared = t.Table("shared", ["flag[0]", "flag[1]", "turn"], ["value"]);
        _code = t.Table("program", ["T0", "T1"], _program.Select(step => Lines[(int)step]).ToList());
        _chart = t.Plot("critical section", ["threads inside"], "step", "threads");
        for (int row = 0; row < 3; row++)
        {
            _shared.Set(row, 0, 0);
        }
        for (int i = 0; i < 2; i++)
        {
            _code.Mark(i, 0, "active");
        }
        _chart.Add("threads inside", 0, 0);
    }

    private Step At(int i) => _program[_pc[i]];

    private Step Next(int i) => _program[_pc[i] + 1];

    /// <summary>Move thread i's program counter to <paramref name="step"/>, and show where it is.</summary>
    private void Go(int i, Step step)
    {
        _code.Mark(i, _pc[i], "idle");
        _pc[i] = Array.IndexOf(_program, step);
        _code.Mark(i, _pc[i], step == Step.Critical ? "path" : "active");
    }

    /// <summary>Is every unfinished thread spinning on a flag that can no longer change?</summary>
    private bool Stuck()
    {
        for (int i = 0; i < 2; i++)
        {
            if (_done[i] < _rounds &&
                (At(i) != Step.CheckFlag || _program.Contains(Step.CheckTurn) || _shared.Value(1 - i, 0) == 0))
            {
                return false;
            }
        }
        return true;
    }

    /// <summary>Thread i carries out its next step, which reads or writes one shared variable.</summary>
    private void TakeStep(int i, int now)
    {
        int other = 1 - i;
        switch (At(i))
        {
            case Step.Raise:
                _shared.Set(i, 0, 1);
                Go(i, Next(i));
                break;
            case Step.GiveTurn:
                _shared.Set(Turn, 0, other);
                Go(i, Next(i));
                break;
            case Step.CheckFlag:
                if (_shared.Get(other, 0) == 0)
                {
                    Enter(i, now); // the other thread does not want in
                }
                else if (_program.Contains(Step.CheckTurn))
                {
                    Go(i, Step.CheckTurn);
                }
                // otherwise spin on the flag
                break;
            case Step.CheckTurn:
                if (_shared.Get(Turn, 0) == other)
                {
                    Go(i, Step.CheckFlag); // the other thread has the turn: keep waiting
                }
                else
                {
                    Enter(i, now);
                }
                break;
            case Step.Critical: // leave the critical section
                _chart.Add("threads inside", now, _inside);
                _inside--;
                _chart.Add("threads inside", now, _inside);
                Go(i, Step.Lower);
                break;
            case Step.Lower:
                _shared.Set(i, 0, 0);
                _done[i]++;
                if (_done[i] == _rounds)
                {
                    _code.Mark(i, _pc[i], "done");
                }
                else
                {
                    Go(i, _program[0]);
                }
                break;
        }
    }

    private void Enter(int i, int now)
    {
        Go(i, Step.Critical);
        _chart.Add("threads inside", now, _inside);
        _inside++;
        _chart.Add("threads inside", now, _inside);
        _most = Math.Max(_most, _inside);
        if (_inside > 1)
        {
            _t.Note("Both threads are in the critical section: mutual exclusion is broken");
        }
    }

    /// <summary>Run the threads until both have finished their rounds. Return the most that were
    /// ever inside the critical section at once.</summary>
    public int Simulate(string schedule, ulong seed)
    {
        var prng = new Prng(seed);
        int running = -1;
        for (int now = 1; now <= MaxSteps; now++)
        {
            if (_done[0] == _rounds && _done[1] == _rounds)
            {
                break;
            }
            if (Stuck())
            {
                _t.Note("Both flags are up and each thread waits for the other's to fall: they wait for ever");
                break;
            }
            int i = now <= schedule.Length ? schedule[now - 1] - '0' : prng.NextInt(2);
            if (_done[i] == _rounds)
            {
                i = 1 - i; // a finished thread has nothing left to run
            }
            if (i != running)
            {
                running = i;
                _t.Set("running", $"T{i}");
            }
            TakeStep(i, now);
        }
        _t.Set("most inside at once", _most);
        return _most;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Next step");
        t.Legend("path", "In critical section");
        t.Legend("done", "Finished");
        var peterson = new PetersonAlgorithm(input.GetProperty("variant").GetString()!, input.GetProperty("rounds").GetInt32(), t);
        peterson.Simulate(input.GetProperty("schedule").GetString()!, input.GetProperty("seed").GetUInt64());
    }
}
