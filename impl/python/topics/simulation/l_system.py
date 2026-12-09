"""L-systems: rewrite every symbol of a word by its rule, generation after generation, then draw the word with a turtle.

The rules are applied to all symbols at once; a symbol with no rule is copied. The turtle reads
the final word: F and G draw a step forward, + and - turn left and right by a fixed angle,
[ saves the turtle's position and heading on a stack and ] returns to the saved state, which
is how a word draws branches. Other symbols only steer the rewriting.
"""

import math

from algoviz import TracedPlane, TracedStack, TracedText, Tracer, fmath

LONGEST_SHOWN = 20  # longer words are rewritten without being shown


def snap(v: float) -> float:
    """Round to nine decimals, so that 16.000000000000004 is 16 and the dust of cos(90°) does not pile up."""
    return math.floor(v * 1e9 + 0.5) / 1e9


def rewrite(word: str, rules: dict[str, str]) -> str:
    """One generation: every symbol replaced by its rule, all at once."""
    return "".join(rules.get(symbol, symbol) for symbol in word)


def rewrite_shown(before: TracedText, after: TracedText, rules: dict[str, str]) -> None:
    """The same, symbol by symbol, on texts that are shown."""
    for i in range(before.size()):
        symbol = before.get(i)
        after.append(rules.get(symbol, symbol))


def grow(t: Tracer, axiom: str, rules: dict[str, str], generations: int) -> tuple[str, TracedText | None]:
    """Rewrite the axiom `generations` times. Returns the word and, if it is short enough to be shown, its text."""
    first = t.text("generation 0", axiom)
    shown: TracedText | None = first
    word = axiom
    for generation in range(1, generations + 1):
        after = rewrite(word, rules)
        if shown is not None and len(after) <= LONGEST_SHOWN:
            text = t.text(f"generation {generation}", "")
            text.align(first, 0)
            rewrite_shown(shown, text, rules)
            shown = text
        elif shown is not None:
            t.note(f"Generation {generation} has {len(after)} symbols: too long to show, so it is rewritten off screen.")
            shown = None
        word = after
        t.set("generation", generation)
        t.set("symbols", len(word))
    return word, shown


def draw(plane: TracedPlane, saved: TracedStack, word: str, text: TracedText | None, angle: float,
         heading: float) -> int:
    """Walk the turtle along the word, one unit per step. Returns the number of steps drawn."""
    turn = angle * fmath.PI / 180.0
    direction = heading * fmath.PI / 180.0
    x = y = 0.0  # the turtle is at the end of the line being drawn
    stroke = 0
    plane.extend("stroke 0", x, y)
    states: list[tuple[float, float, float]] = []  # what each point on the saved stack stands for
    steps = 0
    for i, symbol in enumerate(word):
        if text is not None:
            text.pointer("turtle", i)
        if symbol in "FG":
            x = snap(x + fmath.cos(direction))
            y = snap(y + fmath.sin(direction))
            plane.extend(f"stroke {stroke}", x, y)
            steps += 1
        elif symbol == "+":
            direction += turn  # turn left
        elif symbol == "-":
            direction -= turn  # turn right
        elif symbol == "[":
            states.append((x, y, direction))
            saved.push(plane.add(x, y))  # a dot marks the saved position
        elif symbol == "]":
            x, y, direction = states.pop()
            plane.remove(saved.pop())
            stroke += 1  # the turtle jumped back: the next steps start a new line
            plane.extend(f"stroke {stroke}", x, y)
    if text is not None:
        text.pointer("turtle", -1)
    return steps


def run(input: dict, t: Tracer) -> None:
    rules = {symbol: replacement for symbol, replacement in input["rules"]}
    word, text = grow(t, input["axiom"], rules, input["generations"])
    plane = t.plane("drawing", input["plane"])
    saved = t.stack("saved")
    steps = draw(plane, saved, word, text, input["angle"], input["heading"])
    t.set("steps drawn", steps)
