// Reflexion: an agent attempts a task, an evaluator names what went wrong, a short lesson about it is
// written to a memory, and the next attempt is made with the lessons in front of it. Blind retries make
// the same attempts with no memory. The loop, the memory and its limit are the real mechanism; the agent
// is a stand-in that falls into each pitfall of the task with a given chance unless a lesson forbids it,
// and the evaluator is code that reports the first step that went wrong.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class Reflexion
{
    public const int Right = 0, Wrong = 1; // the two ways to do a step
    public const int NoLesson = -1;

    /// <summary>The lessons kept between attempts, oldest first. A lesson says which way of doing one
    /// step to avoid. A new lesson about a step replaces the old one, and when there are more than
    /// `capacity` lessons (0 for no limit) the oldest is dropped.</summary>
    public sealed class Memory(int capacity)
    {
        private readonly List<int> _steps = []; // the step each lesson is about
        private readonly List<int> _avoid = []; // the way it says to avoid
        private readonly List<int> _rows = []; // where each lesson is shown

        public int Count => _steps.Count;

        /// <summary>Which way the memory says to avoid at this step, or NoLesson.</summary>
        public int LessonFor(int step)
        {
            for (int k = 0; k < _steps.Count; k++)
            {
                if (_steps[k] == step)
                {
                    return _avoid[k];
                }
            }
            return NoLesson;
        }

        /// <summary>Add a lesson. Return the rows of the lessons that had to go to make room for it.</summary>
        public List<int> Learn(int step, int avoid, int row)
        {
            var dropped = new List<int>();
            for (int k = 0; k < _steps.Count; k++)
            {
                if (_steps[k] == step)
                {
                    dropped.Add(_rows[k]);
                    Forget(k);
                    break;
                }
            }
            _steps.Add(step);
            _avoid.Add(avoid);
            _rows.Add(row);
            if (capacity > 0 && _steps.Count > capacity)
            {
                dropped.Add(_rows[0]);
                Forget(0);
            }
            return dropped;
        }

        private void Forget(int k)
        {
            _steps.RemoveAt(k);
            _avoid.RemoveAt(k);
            _rows.RemoveAt(k);
        }
    }

    /// <summary>The stand-in for the agent: at every step it takes the wrong way with the step's chance,
    /// unless a lesson rules one of the two ways out, in which case it takes the other.</summary>
    public static int[] ScriptedAttempt(int[] pulls, Memory? memory, Prng prng)
    {
        var choices = new int[pulls.Length];
        for (int step = 0; step < pulls.Length; step++)
        {
            bool tempted = prng.NextInt(100) < pulls[step];
            int lesson = memory is null ? NoLesson : memory.LessonFor(step);
            if (lesson == Wrong)
            {
                choices[step] = Right;
            }
            else if (lesson == Right)
            {
                choices[step] = Wrong;
            }
            else
            {
                choices[step] = tempted ? Wrong : Right;
            }
        }
        return choices;
    }

    /// <summary>The evaluator: the first step done the wrong way, and the way to avoid there. With
    /// `error` percent chance it blames a step that was done right instead. Returns (-1, Right) for a
    /// pass.</summary>
    public static (int Step, int Avoid) Evaluate(int[] choices, int error, Prng prng)
    {
        int first = -1;
        for (int step = 0; step < choices.Length; step++)
        {
            if (choices[step] == Wrong)
            {
                first = step;
                break;
            }
        }
        if (first < 0)
        {
            return (-1, Right);
        }
        if (error > 0 && prng.NextInt(100) < error)
        {
            var innocent = new List<int>();
            for (int step = 0; step < choices.Length; step++)
            {
                if (choices[step] == Right)
                {
                    innocent.Add(step);
                }
            }
            if (innocent.Count > 0)
            {
                return (innocent[prng.NextInt(innocent.Count)], Right);
            }
        }
        return (first, Wrong);
    }

    /// <summary>One run of the loop, untraced. Return the attempt that passed, or 0 if none did.</summary>
    public static int Episode(int[] pulls, bool withLessons, int capacity, int error, int maxAttempts, Prng prng)
    {
        Memory? memory = withLessons ? new Memory(capacity) : null;
        for (int attempt = 1; attempt <= maxAttempts; attempt++)
        {
            int[] choices = ScriptedAttempt(pulls, memory, prng);
            var (step, avoid) = Evaluate(choices, error, prng);
            if (step < 0)
            {
                return attempt;
            }
            memory?.Learn(step, avoid, 0);
        }
        return 0;
    }

    private static string LessonText(string[] names, string[] pitfalls, int step, int avoid) =>
        avoid == Wrong ? $"{names[step]}: avoid \"{pitfalls[step]}\"" : $"{names[step]}: do it another way";

    /// <summary>The same loop as <see cref="Episode"/>, shown attempt by attempt.</summary>
    private static int ShowEpisode(string[] names, string[] pitfalls, int[] pulls, bool withLessons, int capacity,
        int error, int maxAttempts, Prng prng, Tracer t)
    {
        TracedGrid attempts = t.Table("attempts", [], names);
        TracedGrid? lessons = withLessons ? t.Table("lessons", [], ["attempt"]) : null;
        Memory? memory = withLessons ? new Memory(capacity) : null;
        for (int attempt = 1; attempt <= maxAttempts; attempt++)
        {
            t.Set("attempt", attempt);
            int[] choices = ScriptedAttempt(pulls, memory, prng);
            int row = attempts.AddRow($"attempt {attempt}");
            for (int s = 0; s < names.Length; s++)
            {
                attempts.SetText(row, s, choices[s] == Right ? "ok" : "bad");
                attempts.Mark(row, s, choices[s] == Right ? "done" : "target");
            }
            var (step, avoid) = Evaluate(choices, error, prng);
            if (step < 0)
            {
                t.Note($"Attempt {attempt} passes: every step is done the right way");
                return attempt;
            }
            attempts.Mark(row, step, "pivot");
            if (memory is null || lessons is null)
            {
                continue;
            }
            int lessonRow = lessons.AddRow(LessonText(names, pitfalls, step, avoid));
            lessons.Set(lessonRow, 0, attempt);
            if (avoid == Right)
            {
                lessons.Mark(lessonRow, 0, "path");
                t.Note($"The evaluator blames \"{names[step]}\", which was done right. The lesson it leaves will push "
                    + "the next attempts into the pitfall there");
            }
            foreach (int dropped in memory.Learn(step, avoid, lessonRow))
            {
                lessons.Mark(dropped, 0, "frontier");
            }
            t.Set("lessons in memory", memory.Count);
        }
        t.Note($"None of the {maxAttempts} attempts passes");
        return 0;
    }

    /// <summary>Run many episodes both ways, each pair from the same random draws, and chart the share
    /// solved within 1, 2, ... attempts. Return how many each way solved in the end.</summary>
    private static (int Lessons, int Blind) Compare(int[] pulls, int capacity, int error, int maxAttempts, int episodes,
        Prng prng, TracedPlot chart)
    {
        var solvedLessons = new int[maxAttempts + 1]; // solvedLessons[k]: episodes that passed on attempt k
        var solvedBlind = new int[maxAttempts + 1];
        for (int e = 0; e < episodes; e++)
        {
            int seed = prng.NextInt(1000000000);
            solvedLessons[Episode(pulls, true, capacity, error, maxAttempts, new Prng((ulong)seed))]++;
            solvedBlind[Episode(pulls, false, capacity, error, maxAttempts, new Prng((ulong)seed))]++;
        }
        int withinLessons = 0;
        int withinBlind = 0;
        for (int k = 1; k <= maxAttempts; k++)
        {
            withinLessons += solvedLessons[k];
            withinBlind += solvedBlind[k];
            chart.Add("with lessons", k, 100.0 * withinLessons / episodes);
            chart.Add("blind retries", k, 100.0 * withinBlind / episodes);
        }
        return (withinLessons, withinBlind);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Done right");
        t.Legend("target", "Pitfall");
        t.Legend("pivot", "Blamed by the evaluator");
        t.Legend("path", "Wrong lesson");
        t.Legend("frontier", "No longer in memory");
        JsonElement[] steps = input.GetProperty("steps").EnumerateArray().ToArray();
        string[] names = steps.Select(s => s.GetProperty("name").GetString()!).ToArray();
        string[] pitfalls = steps.Select(s => s.GetProperty("pitfall").GetString()!).ToArray();
        int[] pulls = steps.Select(s => s.GetProperty("pull").GetInt32()).ToArray();
        bool withLessons = input.GetProperty("mode").GetString() == "lessons";
        int capacity = input.GetProperty("capacity").GetInt32();
        int error = input.GetProperty("evaluator_error").GetInt32();
        int maxAttempts = input.GetProperty("max_attempts").GetInt32();
        int episodes = input.GetProperty("episodes").GetInt32();
        ulong seed = input.GetProperty("seed").GetUInt64();
        ShowEpisode(names, pitfalls, pulls, withLessons, capacity, error, maxAttempts, new Prng(seed), t);
        TracedPlot chart = t.Plot("solved within this many attempts", ["with lessons", "blind retries"], "attempts",
            "percent of episodes");
        var (lessons, blind) = Compare(pulls, capacity, error, maxAttempts, episodes, new Prng(seed), chart);
        t.Set("solved with lessons", $"{lessons} of {episodes}");
        t.Set("solved by blind retries", $"{blind} of {episodes}");
        t.Note($"Over {episodes} episodes of up to {maxAttempts} attempts, the loop with lessons solves {lessons} and "
            + $"blind retries solve {blind}. Each pair of episodes starts from the same random draws");
    }
}
