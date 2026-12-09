// L-systems: rewrite every symbol of a word by its rule, generation after generation, then draw the word with a turtle.
//
// The rules are applied to all symbols at once; a symbol with no rule is copied. The turtle reads
// the final word: F and G draw a step forward, + and - turn left and right by a fixed angle,
// [ saves the turtle's position and heading on a stack and ] returns to the saved state, which
// is how a word draws branches. Other symbols only steer the rewriting.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class LSystem
{
    private const int LongestShown = 20; // longer words are rewritten without being shown

    /// <summary>Round to nine decimals, so that 16.000000000000004 is 16 and the dust of cos(90°) does not pile up.</summary>
    private static double Snap(double v) => Math.Floor(v * 1e9 + 0.5) / 1e9;

    private static string Replacement(IReadOnlyDictionary<char, string> rules, char symbol) =>
        rules.TryGetValue(symbol, out string? to) ? to : symbol.ToString();

    /// <summary>One generation: every symbol replaced by its rule, all at once.</summary>
    public static string Rewrite(string word, IReadOnlyDictionary<char, string> rules)
    {
        var after = new StringBuilder();
        foreach (char symbol in word)
        {
            after.Append(Replacement(rules, symbol));
        }
        return after.ToString();
    }

    /// <summary>The same, symbol by symbol, on texts that are shown.</summary>
    private static void RewriteShown(TracedText before, TracedText after, IReadOnlyDictionary<char, string> rules)
    {
        for (int i = 0; i < before.Length; i++)
        {
            char symbol = before.Get(i);
            after.Append(Replacement(rules, symbol));
        }
    }

    /// <summary>Rewrite the axiom <paramref name="generations"/> times. Returns the word and, if it is short enough to be shown, its text.</summary>
    public static (string Word, TracedText? Shown) Grow(Tracer t, string axiom, IReadOnlyDictionary<char, string> rules, int generations)
    {
        TracedText first = t.Text("generation 0", axiom);
        TracedText? shown = first;
        string word = axiom;
        for (int generation = 1; generation <= generations; generation++)
        {
            string after = Rewrite(word, rules);
            if (shown is not null && after.Length <= LongestShown)
            {
                TracedText text = t.Text($"generation {generation}", "");
                text.Align(first, 0);
                RewriteShown(shown, text, rules);
                shown = text;
            }
            else if (shown is not null)
            {
                t.Note($"Generation {generation} has {after.Length} symbols: too long to show, so it is rewritten off screen.");
                shown = null;
            }
            word = after;
            t.Set("generation", generation);
            t.Set("symbols", word.Length);
        }
        return (word, shown);
    }

    /// <summary>Walk the turtle along the word, one unit per step. Returns the number of steps drawn.</summary>
    public static int Draw(TracedPlane plane, TracedStack saved, string word, TracedText? text, double angle, double heading)
    {
        double turn = angle * Fmath.Pi / 180.0;
        double direction = heading * Fmath.Pi / 180.0;
        double x = 0.0, y = 0.0; // the turtle is at the end of the line being drawn
        int stroke = 0;
        plane.Extend("stroke 0", x, y);
        var states = new Stack<(double X, double Y, double Direction)>(); // what each point on the saved stack stands for
        int steps = 0;
        for (int i = 0; i < word.Length; i++)
        {
            char symbol = word[i];
            text?.Pointer("turtle", i);
            if (symbol == 'F' || symbol == 'G')
            {
                x = Snap(x + Fmath.Cos(direction));
                y = Snap(y + Fmath.Sin(direction));
                plane.Extend($"stroke {stroke}", x, y);
                steps++;
            }
            else if (symbol == '+')
            {
                direction += turn; // turn left
            }
            else if (symbol == '-')
            {
                direction -= turn; // turn right
            }
            else if (symbol == '[')
            {
                states.Push((x, y, direction));
                saved.Push(plane.Add(x, y)); // a dot marks the saved position
            }
            else if (symbol == ']')
            {
                (x, y, direction) = states.Pop();
                plane.Remove(saved.Pop());
                stroke++; // the turtle jumped back: the next steps start a new line
                plane.Extend($"stroke {stroke}", x, y);
            }
        }
        text?.Pointer("turtle", -1);
        return steps;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var rules = new Dictionary<char, string>();
        foreach (JsonElement rule in input.GetProperty("rules").EnumerateArray())
        {
            rules[rule[0].GetString()![0]] = rule[1].GetString()!;
        }
        var (word, shown) = Grow(t, input.GetProperty("axiom").GetString()!, rules, input.GetProperty("generations").GetInt32());
        TracedPlane plane = t.Plane("drawing", input.GetProperty("plane"));
        TracedStack saved = t.Stack("saved");
        int steps = Draw(plane, saved, word, shown, input.GetProperty("angle").GetDouble(), input.GetProperty("heading").GetDouble());
        t.Set("steps drawn", steps);
    }
}
