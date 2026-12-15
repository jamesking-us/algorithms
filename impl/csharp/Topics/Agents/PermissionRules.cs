// Permission rules: before an agent's tool call runs, a list of allow, ask and deny rules decides
// what happens to it. A rule names a tool and a pattern for the call's argument. Deny rules are tried
// first, then ask rules, then allow rules, so a deny always wins; a call that no rule matches gets
// the permission mode's default.
//
// No language model runs here: the tool calls are scripted, where a real agent's model would choose them.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class PermissionRules
{
    public sealed record Rule(string Effect, string Tool, string Pattern);

    /// <summary>A tool call the agent wants to make. Note is a scripted remark, or null.</summary>
    public sealed record Call(string Tool, string Arg, string? Note);

    private static readonly string[] Precedence = ["deny", "ask", "allow"]; // the strictest effect is tried first

    /// <summary>The mark that shows an effect.</summary>
    private static string MarkOf(string effect) => effect switch
    {
        "deny" => "rejected",
        "ask" => "frontier",
        _ => "done",
    };

    /// <summary>A pattern ending in * matches any argument that starts with the rest of it; any other
    /// pattern must equal the argument.</summary>
    public static bool PatternMatches(string pattern, string argument)
    {
        if (pattern.EndsWith('*'))
        {
            return argument.StartsWith(pattern[..^1], StringComparison.Ordinal);
        }
        return argument == pattern;
    }

    /// <summary>Does the rule speak about this call? A rule for tool * is about every tool.</summary>
    public static bool RuleMatches(Rule rule, Call call) =>
        (rule.Tool == "*" || rule.Tool == call.Tool) && PatternMatches(rule.Pattern, call.Arg);

    /// <summary>Return what happens to the call and the index of the rule that decided, or -1 if the mode did.</summary>
    private static (string Effect, int Rule) Decide(List<Rule> rules, string mode, Call call, int c, TracedGrid checks)
    {
        foreach (string effect in Precedence)
        {
            for (int r = 0; r < rules.Count; r++)
            {
                if (rules[r].Effect != effect)
                {
                    continue;
                }
                if (RuleMatches(rules[r], call))
                {
                    checks.SetText(r, c, effect);
                    checks.Mark(r, c, MarkOf(effect));
                    return (effect, r);
                }
                checks.SetText(r, c, "no");
            }
        }
        checks.SetText(rules.Count, c, mode); // no rule matched: the mode's default
        checks.Mark(rules.Count, c, MarkOf(mode));
        return (mode, -1);
    }

    /// <summary>Decide every call in turn. Return each decision with the rule that made it.</summary>
    public static List<(string Effect, int Rule)> Evaluate(List<Rule> rules, string mode, List<Call> calls, Tracer t)
    {
        List<string> rowLabels = rules.Select(rule => $"{rule.Effect} {rule.Tool}({rule.Pattern})").ToList();
        rowLabels.Add($"no rule: {mode}");
        List<string> colLabels = calls.Select(call => $"{call.Tool}({call.Arg})").ToList();
        TracedGrid checks = t.Table("rules", rowLabels, colLabels);
        t.Set("mode default", mode);
        int allowed = 0;
        int asked = 0;
        int denied = 0;
        var decisions = new List<(string Effect, int Rule)>();
        for (int c = 0; c < calls.Count; c++)
        {
            t.Set("call", colLabels[c]);
            if (calls[c].Note != null)
            {
                t.Note(calls[c].Note!);
            }
            var decision = Decide(rules, mode, calls[c], c, checks);
            if (decision.Effect == "allow")
            {
                allowed++;
                t.Set("allowed", allowed);
            }
            else if (decision.Effect == "ask")
            {
                asked++;
                t.Set("approvals asked", asked);
            }
            else
            {
                denied++;
                t.Set("denied", denied);
            }
            decisions.Add(decision);
        }
        return decisions;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Allowed");
        t.Legend("frontier", "Ask the user");
        t.Legend("rejected", "Denied");
        List<Rule> rules = input.GetProperty("rules").EnumerateArray()
            .Select(item => new Rule(item.GetProperty("effect").GetString()!, item.GetProperty("tool").GetString()!,
                item.GetProperty("pattern").GetString()!))
            .ToList();
        List<Call> calls = input.GetProperty("calls").EnumerateArray()
            .Select(item => new Call(item.GetProperty("tool").GetString()!, item.GetProperty("arg").GetString()!,
                item.TryGetProperty("note", out JsonElement note) ? note.GetString() : null))
            .ToList();
        Evaluate(rules, input.GetProperty("mode").GetString()!, calls, t);
    }
}
