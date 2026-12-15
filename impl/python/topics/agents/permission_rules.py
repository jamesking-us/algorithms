"""Permission rules: before an agent's tool call runs, a list of allow, ask and deny rules decides
what happens to it. A rule names a tool and a pattern for the call's argument. Deny rules are tried
first, then ask rules, then allow rules, so a deny always wins; a call that no rule matches gets
the permission mode's default.

No language model runs here: the tool calls are scripted, where a real agent's model would choose them."""

from algoviz import TracedGrid, Tracer

PRECEDENCE = ["deny", "ask", "allow"]  # the strictest effect is tried first
MARK = {"deny": "rejected", "ask": "frontier", "allow": "done"}


def pattern_matches(pattern: str, argument: str) -> bool:
    """A pattern ending in * matches any argument that starts with the rest of it; any other pattern
    must equal the argument."""
    if pattern.endswith("*"):
        return argument.startswith(pattern[:-1])
    return argument == pattern


def rule_matches(rule: dict, call: dict) -> bool:
    """Does the rule speak about this call? A rule for tool * is about every tool."""
    return (rule["tool"] == "*" or rule["tool"] == call["tool"]) and pattern_matches(rule["pattern"], call["arg"])


def decide(rules: list[dict], mode: str, call: dict, c: int, checks: TracedGrid) -> tuple[str, int]:
    """Return what happens to the call and the index of the rule that decided, or -1 if the mode did."""
    for effect in PRECEDENCE:
        for r, rule in enumerate(rules):
            if rule["effect"] != effect:
                continue
            if rule_matches(rule, call):
                checks.set_text(r, c, effect)
                checks.mark(r, c, MARK[effect])
                return effect, r
            checks.set_text(r, c, "no")
    checks.set_text(len(rules), c, mode)  # no rule matched: the mode's default
    checks.mark(len(rules), c, MARK[mode])
    return mode, -1


def evaluate(rules: list[dict], mode: str, calls: list[dict], t: Tracer) -> list[tuple[str, int]]:
    """Decide every call in turn. Return each decision with the rule that made it."""
    row_labels = [f'{rule["effect"]} {rule["tool"]}({rule["pattern"]})' for rule in rules]
    row_labels.append(f"no rule: {mode}")
    col_labels = [f'{call["tool"]}({call["arg"]})' for call in calls]
    checks = t.table("rules", row_labels, col_labels)
    t.set("mode default", mode)
    counts = {"allow": 0, "ask": 0, "deny": 0}
    decisions = []
    for c, call in enumerate(calls):
        t.set("call", col_labels[c])
        if "note" in call:
            t.note(call["note"])
        effect, rule = decide(rules, mode, call, c, checks)
        counts[effect] += 1
        if effect == "allow":
            t.set("allowed", counts["allow"])
        elif effect == "ask":
            t.set("approvals asked", counts["ask"])
        else:
            t.set("denied", counts["deny"])
        decisions.append((effect, rule))
    return decisions


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Allowed")
    t.legend("frontier", "Ask the user")
    t.legend("rejected", "Denied")
    evaluate(input["rules"], input["mode"], input["calls"], t)
