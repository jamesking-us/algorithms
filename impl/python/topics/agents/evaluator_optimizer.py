"""Evaluator-optimizer loop: a generator proposes a draft, an evaluator checks it against a list of
concrete rules and reports the first failures, the generator repairs what the report names, and the
two go round until nothing fails or the round limit is reached. The evaluator here is real code; the
generator is a stand-in for a model, with one fixed repair for each kind of rule."""

from algoviz import TracedGrid, TracedText, Tracer


def rule_name(rule: dict) -> str:
    """A rule in words, as a column heading."""
    kind = rule["kind"]
    if kind == "min":
        return f"length >= {rule['n']}"
    if kind == "max":
        return f"length <= {rule['n']}"
    if kind == "digit":
        return "has a digit"
    if kind == "upper":
        return "starts with a capital"
    if kind == "nospace":
        return "no spaces"
    if kind == "ends":
        return f"ends with {rule['ch']}"
    return f"no {rule['ch']}"  # "without"


def passes(rule: dict, text: str) -> bool:
    """Does the text satisfy one rule? This is the grader: ordinary code with a yes or no answer."""
    kind = rule["kind"]
    if kind == "min":
        return len(text) >= rule["n"]
    if kind == "max":
        return len(text) <= rule["n"]
    if kind == "digit":
        for ch in text:
            if "0" <= ch <= "9":
                return True
        return False
    if kind == "upper":
        return len(text) > 0 and "A" <= text[0] <= "Z"
    if kind == "nospace":
        return " " not in text
    if kind == "ends":
        return len(text) > 0 and text[len(text) - 1] == rule["ch"]
    return rule["ch"] not in text  # "without"


def scripted_repair(draft: TracedText, rule: dict) -> None:
    """The stand-in for the generator: change the draft so that it satisfies the one rule named, with
    no regard for any other rule."""
    kind = rule["kind"]
    if kind == "min":
        if draft.size() < rule["n"]:
            draft.append("x" * (rule["n"] - draft.size()))
    elif kind == "max":
        if draft.size() > rule["n"]:
            draft.remove(rule["n"], draft.size() - rule["n"])
    elif kind == "digit":
        draft.append("7")
    elif kind == "upper":
        if draft.size() > 0 and "a" <= draft.peek(0) <= "z":
            draft.set(0, chr(ord(draft.peek(0)) - 32))
        else:
            draft.insert(0, "A")
    elif kind == "nospace":
        for i in range(draft.size()):
            if draft.peek(i) == " ":
                draft.set(i, "-")
    elif kind == "ends":
        draft.append(rule["ch"])
    else:  # "without"
        for i in range(draft.size() - 1, -1, -1):
            if draft.peek(i) == rule["ch"]:
                draft.remove(i)


def evaluate(checks: TracedGrid, row: int, text: str, rules: list[dict], checked: int, limit: int) -> list[int]:
    """Check the text against the first `checked` rules, in order, stopping at the `limit`-th failure.
    Return the numbers of the rules that failed: the feedback."""
    failures: list[int] = []
    for k in range(checked):
        if passes(rules[k], text):
            checks.set_text(row, k, "ok")
            checks.mark(row, k, "done")
        else:
            checks.set_text(row, k, "no")
            checks.mark(row, k, "rejected")
            failures.append(k)
            if len(failures) == limit:
                break
    return failures


def refine(draft: TracedText, checks: TracedGrid, t: Tracer, rules: list[dict], checked: int, feedback_limit: int,
           max_rounds: int) -> tuple[bool, int]:
    """Run the loop on the draft. The evaluator looks at the first `checked` rules only and reports at
    most `feedback_limit` failures a round. Return whether the evaluator accepted, and the rounds used."""
    rounds = 0
    while True:
        rounds += 1
        t.set("round", rounds)
        row = checks.add_row(f"round {rounds}: {draft.to_string()}")
        failures = evaluate(checks, row, draft.to_string(), rules, checked, feedback_limit)
        if not failures:
            return True, rounds
        if rounds == max_rounds:
            return False, rounds
        for k in failures:
            scripted_repair(draft, rules[k])


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Passes")
    t.legend("rejected", "Fails")
    rules = input["rules"]
    draft = t.text("draft", input["draft"])
    checks = t.table("checks", [], [rule_name(rule) for rule in rules])
    accepted, rounds = refine(draft, checks, t, rules, input["checked"], input["feedback_limit"], input["max_rounds"])
    if accepted:
        t.note(f"Round {rounds}: the evaluator finds nothing wrong, and the loop ends with the draft accepted")
    else:
        t.note(f"Round {rounds} is the last one allowed: the loop stops with the draft still failing")
    # An audit against every acceptance criterion, whatever the evaluator looked at.
    row = checks.add_row(f"audit: {draft.to_string()}")
    missed = evaluate(checks, row, draft.to_string(), rules, len(rules), len(rules))
    if accepted and missed:
        t.note(f"The evaluator looked at only {input['checked']} of the {len(rules)} acceptance criteria: "
               f"the draft it accepted fails {len(missed)} of the others")
