// Evaluator-optimizer loop: a generator proposes a draft, an evaluator checks it against a list of
// concrete rules and reports the first failures, the generator repairs what the report names, and the
// two go round until nothing fails or the round limit is reached. The evaluator here is real code; the
// generator is a stand-in for a model, with one fixed repair for each kind of rule.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class EvaluatorOptimizer
{
    /// <summary>One acceptance criterion. Kind is "min", "max", "digit", "upper", "nospace", "ends" or
    /// "without"; N is the length for "min" and "max", Ch the character for "ends" and "without".</summary>
    public sealed record Rule(string Kind, int N, string Ch);

    /// <summary>A rule in words, as a column heading.</summary>
    public static string RuleName(Rule rule) => rule.Kind switch
    {
        "min" => $"length >= {rule.N}",
        "max" => $"length <= {rule.N}",
        "digit" => "has a digit",
        "upper" => "starts with a capital",
        "nospace" => "no spaces",
        "ends" => $"ends with {rule.Ch}",
        _ => $"no {rule.Ch}", // "without"
    };

    /// <summary>Does the text satisfy one rule? This is the grader: ordinary code with a yes or no answer.</summary>
    public static bool Passes(Rule rule, string text) => rule.Kind switch
    {
        "min" => text.Length >= rule.N,
        "max" => text.Length <= rule.N,
        "digit" => text.Any(ch => ch >= '0' && ch <= '9'),
        "upper" => text.Length > 0 && text[0] >= 'A' && text[0] <= 'Z',
        "nospace" => !text.Contains(' '),
        "ends" => text.Length > 0 && text[^1..] == rule.Ch,
        _ => !text.Contains(rule.Ch, StringComparison.Ordinal), // "without"
    };

    /// <summary>The stand-in for the generator: change the draft so that it satisfies the one rule named,
    /// with no regard for any other rule.</summary>
    public static void ScriptedRepair(TracedText draft, Rule rule)
    {
        switch (rule.Kind)
        {
            case "min":
                if (draft.Length < rule.N)
                {
                    draft.Append(new string('x', rule.N - draft.Length));
                }
                break;
            case "max":
                if (draft.Length > rule.N)
                {
                    draft.Remove(rule.N, draft.Length - rule.N);
                }
                break;
            case "digit":
                draft.Append("7");
                break;
            case "upper":
                if (draft.Length > 0 && draft.Peek(0) >= 'a' && draft.Peek(0) <= 'z')
                {
                    draft.Set(0, (char)(draft.Peek(0) - 32));
                }
                else
                {
                    draft.Insert(0, "A");
                }
                break;
            case "nospace":
                for (int i = 0; i < draft.Length; i++)
                {
                    if (draft.Peek(i) == ' ')
                    {
                        draft.Set(i, '-');
                    }
                }
                break;
            case "ends":
                draft.Append(rule.Ch);
                break;
            default: // "without"
                for (int i = draft.Length - 1; i >= 0; i--)
                {
                    if (draft.Peek(i).ToString() == rule.Ch)
                    {
                        draft.Remove(i);
                    }
                }
                break;
        }
    }

    /// <summary>Check the text against the first checked rules, in order, stopping at the limit-th failure.
    /// Return the numbers of the rules that failed: the feedback.</summary>
    public static List<int> Evaluate(TracedGrid checks, int row, string text, IReadOnlyList<Rule> rules, int checkedRules, int limit)
    {
        var failures = new List<int>();
        for (int k = 0; k < checkedRules; k++)
        {
            if (Passes(rules[k], text))
            {
                checks.SetText(row, k, "ok");
                checks.Mark(row, k, "done");
            }
            else
            {
                checks.SetText(row, k, "no");
                checks.Mark(row, k, "rejected");
                failures.Add(k);
                if (failures.Count == limit)
                {
                    break;
                }
            }
        }
        return failures;
    }

    /// <summary>Run the loop on the draft. The evaluator looks at the first checked rules only and reports at
    /// most feedbackLimit failures a round. Return whether the evaluator accepted, and the rounds used.</summary>
    public static (bool Accepted, int Rounds) Refine(TracedText draft, TracedGrid checks, Tracer t, IReadOnlyList<Rule> rules,
        int checkedRules, int feedbackLimit, int maxRounds)
    {
        int rounds = 0;
        while (true)
        {
            rounds++;
            t.Set("round", rounds);
            int row = checks.AddRow($"round {rounds}: {draft}");
            List<int> failures = Evaluate(checks, row, draft.ToString(), rules, checkedRules, feedbackLimit);
            if (failures.Count == 0)
            {
                return (true, rounds);
            }
            if (rounds == maxRounds)
            {
                return (false, rounds);
            }
            foreach (int k in failures)
            {
                ScriptedRepair(draft, rules[k]);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Passes");
        t.Legend("rejected", "Fails");
        var rules = input.GetProperty("rules").EnumerateArray().Select(rule => new Rule(
            rule.GetProperty("kind").GetString()!, rule.GetProperty("n").GetInt32(), rule.GetProperty("ch").GetString()!)).ToList();
        int checkedRules = input.GetProperty("checked").GetInt32();
        TracedText draft = t.Text("draft", input.GetProperty("draft").GetString()!);
        TracedGrid checks = t.Table("checks", [], rules.Select(RuleName).ToList());
        (bool accepted, int rounds) = Refine(draft, checks, t, rules, checkedRules,
            input.GetProperty("feedback_limit").GetInt32(), input.GetProperty("max_rounds").GetInt32());
        if (accepted)
        {
            t.Note($"Round {rounds}: the evaluator finds nothing wrong, and the loop ends with the draft accepted");
        }
        else
        {
            t.Note($"Round {rounds} is the last one allowed: the loop stops with the draft still failing");
        }
        // An audit against every acceptance criterion, whatever the evaluator looked at.
        int row = checks.AddRow($"audit: {draft}");
        List<int> missed = Evaluate(checks, row, draft.ToString(), rules, rules.Count, rules.Count);
        if (accepted && missed.Count > 0)
        {
            t.Note($"The evaluator looked at only {checkedRules} of the {rules.Count} acceptance criteria: the draft it accepted fails {missed.Count} of the others");
        }
    }
}
