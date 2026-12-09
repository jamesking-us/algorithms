"""Regular expressions by backtracking: try one way to match, and when it fails, go back and try the next."""

from algoviz import TracedText, Tracer


class Matcher:
    """Matches a whole text against an expression of characters, `.` and the repetitions `*`, `+` and `?`.

    A repetition applies to the single character or `.` before it. Repetitions are greedy:
    they try to take as many characters as they can, and give them back one at a time.
    """

    def __init__(self, regex: TracedText, text: TracedText, t: Tracer) -> None:
        self.regex = regex
        self.text = text
        self.t = t
        self.calls = 0

    def one(self, r: int, i: int) -> bool:
        """Does the character or `.` at regex[r] match text[i]?"""
        if i >= self.text.size():
            return False
        if self.regex.peek(r) == ".":
            return True
        return self.regex.equal(r, self.text, i)

    def match_here(self, r: int, i: int) -> bool:
        """Does regex[r:] match all of text[i:]? Tries each choice in turn, most greedy first."""
        self.calls += 1
        self.t.enter("match", r=r, i=i)
        self.t.set("calls", self.calls)
        self.regex.pointer("r", r)
        self.text.pointer("i", i)
        found = self.attempt(r, i)
        self.t.exit()
        return found

    def attempt(self, r: int, i: int) -> bool:
        if r == self.regex.size():
            return i == self.text.size()  # the expression is used up: the text must be too
        op = self.regex.peek(r + 1) if r + 1 < self.regex.size() else ""
        if op not in ("?", "*", "+"):  # a single character or `.`
            return self.one(r, i) and self.match_here(r + 1, i + 1)
        # A repetition: the range named after it shows the characters it has taken.
        piece = f"{self.regex.peek(r)}{op} at {r}"
        if op == "?":  # take one, or else take none
            if self.one(r, i):
                self.text.range(piece, i, i)
                if self.match_here(r + 2, i + 1):
                    return True
                self.text.range(piece, i, i - 1)
            return self.match_here(r + 2, i)
        # * and +: take as many as possible, then give them back one at a time.
        fewest = 1 if op == "+" else 0
        most = 0
        while self.one(r, i + most):
            most += 1
        for taken in range(most, fewest - 1, -1):
            self.text.range(piece, i, i + taken - 1)  # empty, and so not shown, when nothing is taken
            if self.match_here(r + 2, i + taken):
                return True
        if fewest > 0:
            self.text.range(piece, i, i - 1)  # + never tries taking none, so its range is still showing
        return False

    def matches(self) -> bool:
        found = self.match_here(0, 0)
        self.regex.pointer("r", -1)
        self.text.pointer("i", -1)
        if found:
            self.text.range("match", 0, self.text.size() - 1)
            self.t.note(f"It matches, after {self.calls} calls")
        else:
            self.t.note(f"Every choice has been tried, in {self.calls} calls: no match")
        return found


def run(input: dict, t: Tracer) -> None:
    regex = t.text("regex", input["regex"])
    text = t.text("text", input["text"])
    Matcher(regex, text, t).matches()
