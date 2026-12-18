"""Speculative decoding: a small draft model guesses the next k tokens, the large target model checks
all of them in one pass and keeps the longest run it agrees with, then adds one token of its own.
The text is exactly what the target would have written alone, in fewer target passes when the
draft guesses well.

Both models are scripted stand-ins: each is a table from the last few tokens to the next one."""

from algoviz import TracedGrid, TracedPlot, Tracer

END = "<end>"
TARGET_ORDER = 4  # the target looks at up to this many tokens back
DRAFT_ORDER = 1  # the draft only at the last one


def scripted_model(table: dict[str, str], order: int, context: list[str]) -> str:
    """The next token after `context`: the entry for its longest listed ending, at most `order` tokens long."""
    for length in range(min(order, len(context)), 0, -1):
        key = " ".join(context[len(context) - length:])
        if key in table:
            return table[key]
    return END


def plain_decoding(target: dict[str, str], prompt: list[str], limit: int) -> list[str]:
    """What the target writes by itself: one pass per token."""
    text = list(prompt)
    while len(text) - len(prompt) < limit:
        token = scripted_model(target, TARGET_ORDER, text)
        if token == END:
            break
        text.append(token)
    return text[len(prompt):]


def speculative_decoding(
    target: dict[str, str], draft: dict[str, str], prompt: list[str], k: int, limit: int, costs: dict,
    rounds: TracedGrid, output: TracedGrid, chart: TracedPlot, t: Tracer,
) -> tuple[list[str], int, int]:
    """Write up to `limit` tokens after the prompt. Returns the tokens, the target passes and the draft passes."""
    text = list(prompt)
    written = 0
    target_passes = 0
    draft_passes = 0
    wasted = 0
    finished = False
    while written < limit and not finished:
        # The draft model writes k tokens, one cheap pass each.
        guesses: list[str] = []
        row = rounds.add_row(f"draft {target_passes + 1}")
        while len(guesses) < k:
            guess = scripted_model(draft, DRAFT_ORDER, text + guesses)
            draft_passes += 1
            if guess == END:
                break  # the draft has nothing to propose; whether the text ends here is for the target to say
            guesses.append(guess)
            rounds.set_text(row, len(guesses) - 1, guess)
        t.set("draft passes", draft_passes)

        # One target pass gives the target's own choice after the text and after each guess.
        choices = [scripted_model(target, TARGET_ORDER, text + guesses[:i]) for i in range(len(guesses) + 1)]
        target_passes += 1
        t.set("target passes", target_passes)
        check = rounds.add_row(f"target {target_passes}")
        accepted = 0
        while accepted < len(guesses) and guesses[accepted] == choices[accepted]:
            rounds.set_text(check, accepted, choices[accepted])
            rounds.mark(row, accepted, "done")
            accepted += 1
        for i in range(accepted, len(guesses)):
            rounds.mark(row, i, "rejected")
        wasted += len(guesses) - accepted
        rounds.set_text(check, accepted, choices[accepted])
        rounds.mark(check, accepted, "target")

        # Keep the agreed guesses, then the target's own token: a correction, or one more token for free.
        for i in range(accepted + 1):
            token = guesses[i] if i < accepted else choices[accepted]
            if token == END or written == limit:
                finished = True
                break
            text.append(token)
            output.set_text(0, written, token)
            output.mark(0, written, "done" if i < accepted else "target")
            written += 1
        t.set("tokens written", written)
        t.set("guesses thrown away", wasted)
        chart.add("plain decoding", written, written)
        chart.add("speculative", written, target_passes)
    t.set("cost", target_passes * costs["target"] + draft_passes * costs["draft"])
    return text[len(prompt):], target_passes, draft_passes


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Guess the target agrees with")
    t.legend("rejected", "Guess thrown away")
    t.legend("target", "The target's own token")
    prompt = input["prompt"].split()
    k = input["k"]
    limit = input["max_tokens"]
    costs = input["costs"]
    rounds = t.table("rounds", [], [str(i + 1) for i in range(k + 1)])
    output = t.table("output", ["token"], [str(i + 1) for i in range(limit)])
    chart = t.plot("target passes", ["plain decoding", "speculative"], "tokens written", "target passes")
    t.set("k", k)
    text, target_passes, draft_passes = speculative_decoding(
        input["target"], input["draft"], prompt, k, limit, costs, rounds, output, chart, t)
    plain = plain_decoding(input["target"], prompt, limit)
    # Plain decoding also needs the pass that says "stop here" when the text ends before the limit.
    plain_passes = len(plain) + (1 if len(plain) < limit else 0)
    t.set("cost of plain decoding", plain_passes * costs["target"])
    same = "The same text as" if text == plain else "A different text from"
    t.note(f"{same} plain decoding. Target passes: {target_passes} instead of {plain_passes}. Draft passes: {draft_passes}")
