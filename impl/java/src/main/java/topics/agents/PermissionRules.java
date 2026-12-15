// Permission rules: before an agent's tool call runs, a list of allow, ask and deny rules decides
// what happens to it. A rule names a tool and a pattern for the call's argument. Deny rules are tried
// first, then ask rules, then allow rules, so a deny always wins; a call that no rule matches gets
// the permission mode's default.
//
// No language model runs here: the tool calls are scripted, where a real agent's model would choose them.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PermissionRules {
    private PermissionRules() {}

    private static final List<String> PRECEDENCE = List.of("deny", "ask", "allow"); // the strictest effect is tried first

    public record Rule(String effect, String tool, String pattern) {}

    /** A scripted tool call. note is a remark to show when the call arrives, or null. */
    public record Call(String tool, String arg, String note) {}

    /** What happens to a call, and the index of the rule that decided, or -1 if the mode did. */
    public record Decision(String effect, int rule) {}

    private static String markFor(String effect) {
        return switch (effect) {
            case "deny" -> "rejected";
            case "ask" -> "frontier";
            default -> "done";
        };
    }

    /**
     * A pattern ending in * matches any argument that starts with the rest of it; any other pattern
     * must equal the argument.
     */
    public static boolean patternMatches(String pattern, String argument) {
        if (pattern.endsWith("*")) {
            return argument.startsWith(pattern.substring(0, pattern.length() - 1));
        }
        return argument.equals(pattern);
    }

    /** Does the rule speak about this call? A rule for tool * is about every tool. */
    public static boolean ruleMatches(Rule rule, Call call) {
        return (rule.tool().equals("*") || rule.tool().equals(call.tool())) && patternMatches(rule.pattern(), call.arg());
    }

    /** Return what happens to the call and the rule that decided. */
    private static Decision decide(List<Rule> rules, String mode, Call call, int c, TracedGrid checks) {
        for (String effect : PRECEDENCE) {
            for (int r = 0; r < rules.size(); r++) {
                Rule rule = rules.get(r);
                if (!rule.effect().equals(effect)) {
                    continue;
                }
                if (ruleMatches(rule, call)) {
                    checks.setText(r, c, effect);
                    checks.mark(r, c, markFor(effect));
                    return new Decision(effect, r);
                }
                checks.setText(r, c, "no");
            }
        }
        checks.setText(rules.size(), c, mode); // no rule matched: the mode's default
        checks.mark(rules.size(), c, markFor(mode));
        return new Decision(mode, -1);
    }

    /** Decide every call in turn. Return each decision with the rule that made it. */
    public static List<Decision> evaluate(List<Rule> rules, String mode, List<Call> calls, Tracer t) {
        List<String> rowLabels = new ArrayList<>();
        for (Rule rule : rules) {
            rowLabels.add(rule.effect() + " " + rule.tool() + "(" + rule.pattern() + ")");
        }
        rowLabels.add("no rule: " + mode);
        List<String> colLabels = new ArrayList<>();
        for (Call call : calls) {
            colLabels.add(call.tool() + "(" + call.arg() + ")");
        }
        TracedGrid checks = t.table("rules", rowLabels, colLabels);
        t.set("mode default", mode);
        int allowed = 0;
        int asked = 0;
        int denied = 0;
        List<Decision> decisions = new ArrayList<>();
        for (int c = 0; c < calls.size(); c++) {
            Call call = calls.get(c);
            t.set("call", colLabels.get(c));
            if (call.note() != null) {
                t.note(call.note());
            }
            Decision decision = decide(rules, mode, call, c, checks);
            if (decision.effect().equals("allow")) {
                allowed++;
                t.set("allowed", allowed);
            } else if (decision.effect().equals("ask")) {
                asked++;
                t.set("approvals asked", asked);
            } else {
                denied++;
                t.set("denied", denied);
            }
            decisions.add(decision);
        }
        return decisions;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Allowed");
        t.legend("frontier", "Ask the user");
        t.legend("rejected", "Denied");
        List<Rule> rules = new ArrayList<>();
        for (Json item : input.get("rules").asList()) {
            rules.add(new Rule(item.get("effect").asString(), item.get("tool").asString(), item.get("pattern").asString()));
        }
        List<Call> calls = new ArrayList<>();
        for (Json item : input.get("calls").asList()) {
            String note = item.has("note") ? item.get("note").asString() : null;
            calls.add(new Call(item.get("tool").asString(), item.get("arg").asString(), note));
        }
        evaluate(rules, input.get("mode").asString(), calls, t);
    }
}
