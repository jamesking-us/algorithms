"""A state-space layer: a fixed-size state updated once per token by a linear recurrence, h = a*h + b*u, where
a says how much of the old state is kept and b how much of the token's input u is written. With a and b fixed,
every channel forgets at its own steady rate whatever arrives. In the selective version a and b are computed
from the token itself through gates, so a marked token can be written and then kept, and another token can wipe
the state. The task is scripted: remember the value of the token marked with a star and give it at the "?".
Causal attention over the same tokens is run for comparison: it finds the value too, but it keeps every token
and reads all of them for every new one, while the state's work per token never grows.

The channels, gate weights and attention scores are set by hand in the input: the recurrence and the gates
are the real mechanism, at toy size."""

from algoviz import TracedArray, TracedGrid, TracedPlot, Tracer, fmath

KEEP, WRITE, STATE = 0, 1, 2  # the columns of the state table


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = int(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


class Token:
    """A token: a digit, a starred digit to remember ("*7"), a wipe ("x") or the question ("?")."""

    def __init__(self, text: str) -> None:
        self.text = text
        self.star = text.startswith("*")
        self.wipe = text == "x"
        self.query = text == "?"
        self.value = int(text[1:]) if self.star else (0 if self.wipe or self.query else int(text))


def gate(weights: list[float], token: Token) -> float:
    """A gate between 0 and 1: the sigmoid of a bias plus a weight for each feature the token has."""
    total = weights[0]
    if token.star:
        total += weights[1]
    if token.wipe:
        total += weights[2]
    return fmath.sigmoid(total)


def recall_target(tokens: list[Token]) -> int:
    """What the question asks for: the value of the last starred token, or 0 if a wipe came after it."""
    target = 0
    for token in tokens:
        if token.star:
            target = token.value
        if token.wipe:
            target = 0
    return target


def attend(tokens: list[Token], upto: int, star_score: float) -> float:
    """Causal attention from position `upto` over every position up to it: the score of a starred token is
    `star_score`, of any other 0; the answer is the softmax-weighted sum of the values."""
    top = 0.0
    for i in range(upto + 1):
        if tokens[i].star:
            top = star_score
    total = 0.0
    mixed = 0.0
    for i in range(upto + 1):
        weight = fmath.exp((star_score if tokens[i].star else 0.0) - top)
        total += weight
        mixed += weight * tokens[i].value
    return mixed / total


class StateSpace:
    """Fixed channels, each h = a*h + b*u with constant a and b, and optionally one selective channel whose
    a and b are gates computed from each token. The input u of every channel is the value of a starred token
    and 0 for any other: the projection that a real layer would learn, set by hand here."""

    def __init__(self, t: Tracer, decays: list[float], selective: bool, keep: list[float], write: list[float]) -> None:
        self.t = t
        self.decays = decays
        self.selective = selective
        self.keep = keep
        self.write = write
        self.names = [f"a={decimal(a)}" for a in decays]
        if selective:
            self.names.append("selective")
        self.table = t.table("state", self.names, ["keep a", "write b", "h"])
        self.h = [0.0] * len(self.names)
        self.keep_mark = "idle"  # the marks the selective channel's gates show
        self.write_mark = "idle"
        for c in range(len(decays)):
            self.table.set_real(c, KEEP, decays[c])
            self.table.set_real(c, WRITE, 1.0)
            self.table.set_real(c, STATE, 0.0)
        if selective:
            self.table.set_real(len(decays), STATE, 0.0)

    def step(self, token: Token) -> None:
        """Update every channel with one token."""
        u = float(token.value) if token.star else 0.0
        for c in range(len(self.decays)):
            self.h[c] = self.decays[c] * self.h[c] + u
            self.table.set_real(c, STATE, self.h[c])
        if self.selective:
            c = len(self.decays)
            a = gate(self.keep, token)
            b = gate(self.write, token)
            self.h[c] = a * self.h[c] + b * token.value
            self.table.set_real(c, KEEP, a)
            self.table.set_real(c, WRITE, b)
            self.table.set_real(c, STATE, self.h[c])
            keep_mark = "rejected" if a < 0.5 else "idle"  # a closed keep gate forgets
            write_mark = "active" if b > 0.5 else "idle"  # an open write gate stores the token
            if keep_mark != self.keep_mark:
                self.table.mark(c, KEEP, keep_mark)
                self.keep_mark = keep_mark
            if write_mark != self.write_mark:
                self.table.mark(c, WRITE, write_mark)
                self.write_mark = write_mark


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Marked to remember")
    t.legend("rejected", "Wipe / forget")
    t.legend("active", "Write")
    tokens = [Token(text) for text in input["tokens"].split()]
    n = len(tokens)
    strip: TracedArray = t.labelled_array("tokens", [token.value for token in tokens], [token.text for token in tokens])
    for i in range(n):
        if tokens[i].star:
            strip.mark(i, "target")
        if tokens[i].wipe:
            strip.mark(i, "rejected")
    model = StateSpace(t, input["decays"], input["selective"], input["keep_gate"], input["write_gate"])
    names = model.names
    memory: TracedPlot = t.plot("memory", names, "token", "state h")
    cost: TracedPlot | None = None
    if input["show_cost"]:
        cost = t.plot("work per token", ["state", "attention"], "token", "multiply-adds")
    state_work = 2 * len(names)  # each channel: one multiply for a*h, one for b*u
    for i in range(n):
        token = tokens[i]
        strip.pointer("t", i)
        if token.query:
            break
        model.step(token)
        for c in range(len(names)):
            memory.add(names[c], i + 1, model.h[c])
        if token.star or token.wipe:
            memory.reference("to recall", token.value)
        if cost is not None:
            cost.add("state", i + 1, state_work)
            cost.add("attention", i + 1, 2 * (i + 1))  # a score and a weighted value for every token so far
    end = n - 1 if tokens[n - 1].query else n
    strip.pointer("t", -1)
    expected = recall_target(tokens)
    for c in range(len(names)):
        answer = model.h[c]
        right = abs(answer - expected) < 0.5
        model.table.mark(c, STATE, "done" if right else "rejected")
        t.note(f"{names[c]} answers {decimal(answer)}: {'right' if right else 'wrong'}, the value to recall is {expected}")
    if input["attention"]:
        answer = attend(tokens, end - 1, input["star_score"])
        right = abs(answer - expected) < 0.5
        t.note(f"Attention over all {end} tokens answers {decimal(answer)}: {'right' if right else 'wrong'}. "
               f"It kept {end} keys and values; the state kept {len(names)} number(s)")
