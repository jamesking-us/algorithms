"""Parsing streamed tool arguments: the JSON object of a tool call arrives in fragments that cut it
anywhere, even inside a string escape or a number. An incremental parser reads one character at a time,
keeping a state and a stack of the containers still open, so that after every fragment it can say which
top-level fields are complete and usable, which is still arriving, and, if the stream stops or breaks,
exactly where."""

from algoviz import TracedGrid, Tracer
from algoviz.tracer import TracedSymbolStack

STATUS, CHARS = 0, 1  # the columns of the fields table
SPACE = " \t\n\r"
DIGITS = "0123456789"
HEX = "0123456789abcdefABCDEF"
ENDED_NUMBER = ("zero", "integer", "fraction", "exponent digits")  # states in which a number may stop


class StreamParser:
    """A JSON parser that can be fed one character at a time. Its whole memory is `state`, the stack of
    open containers and a few counters, so it can stop after any character and go on with the next."""

    def __init__(self, stack: TracedSymbolStack, fields: TracedGrid, names: list[str]) -> None:
        self.stack = stack  # "{" or "[" for every container still open, innermost on top
        self.fields = fields
        self.names = list(names)  # the top-level fields: the rows of the table
        self.values = [""] * len(names)  # the text of each complete value, "" until then
        self.state = "start"
        self.text = ""  # everything received so far
        self.error = ""  # what was expected where the input went wrong
        self.is_key = False  # the string being read is a key, not a value
        self.key_start = 0
        self.literal = ""  # the rest of true, false or null still to come
        self.hex_left = 0  # hexadecimal digits of a unicode escape still to come
        self.key_row = -1  # the row of the top-level key read last
        self.field = -1  # the row of the top-level field whose value is arriving, -1 between values
        self.value_start = 0
        self.number_start = 0

    def feed(self, ch: str) -> bool:
        """Consume one character. False if no JSON object can continue this way."""
        pos = len(self.text)
        self.text += ch
        if self.state in ("minus", "zero", "integer", "point", "fraction", "exponent", "exponent sign",
                          "exponent digits"):
            if self.number(ch):
                return True
            if self.state not in ENDED_NUMBER:
                return self.fail("a digit")
            self.end_value(pos)  # the number ended before this character, which is still to be dealt with
        state = self.state
        if state == "string":
            if ch == "\"":
                if self.is_key:
                    self.end_key(pos)
                else:
                    self.end_value(pos + 1)
            elif ch == "\\":
                self.state = "escape"
            elif ch < " ":
                return self.fail("no control character inside a string")
            return True
        if state == "escape":
            if ch == "u":
                self.state = "unicode"
                self.hex_left = 4
            elif ch in "\"\\/bfnrt":
                self.state = "string"
            else:
                return self.fail("one of \" \\ / b f n r t u after a backslash")
            return True
        if state == "unicode":
            if ch not in HEX:
                return self.fail("a hexadecimal digit")
            self.hex_left -= 1
            if self.hex_left == 0:
                self.state = "string"
            return True
        if state == "literal":
            if ch != self.literal[0]:
                return self.fail(f"\"{self.literal[0]}\"")
            self.literal = self.literal[1:]
            if self.literal == "":
                self.end_value(pos + 1)
            return True
        if ch in SPACE:  # between tokens, white space means nothing
            return True
        if state == "start":
            if ch != "{":
                return self.fail("{ to open the arguments")
            self.stack.push("{")
            self.state = "first key"
        elif state == "first key" or state == "key":
            if ch == "\"":
                self.is_key = True
                self.key_start = pos + 1
                self.state = "string"
            elif ch == "}" and state == "first key":
                self.close(pos)
            else:
                return self.fail("a key in double quotes" + (" or }" if state == "first key" else ""))
        elif state == "colon":
            if ch != ":":
                return self.fail(":")
            self.state = "value"
        elif state == "value" or state == "first item":
            if ch == "]" and state == "first item":
                self.close(pos)
            else:
                return self.begin_value(ch, pos)
        elif state == "after value":
            inside = self.stack.top()
            if ch == ",":
                self.state = "key" if inside == "{" else "value"
            elif ch == "}" and inside == "{" or ch == "]" and inside == "[":
                self.close(pos)
            else:
                return self.fail(", or }" if inside == "{" else ", or ]")
        else:  # state == "end"
            return self.fail("nothing after the closing }")
        return True

    def begin_value(self, ch: str, pos: int) -> bool:
        if self.stack.size() == 1:  # directly inside the arguments object: a field's value starts here
            self.field = self.key_row
            self.value_start = pos
            self.values[self.field] = ""
            self.fields.set_text(self.field, STATUS, "part")
            self.fields.mark(self.field, STATUS, "active")
        if ch == "\"":
            self.is_key = False
            self.state = "string"
        elif ch == "{":
            self.stack.push("{")
            self.state = "first key"
        elif ch == "[":
            self.stack.push("[")
            self.state = "first item"
        elif ch == "-" or ch in DIGITS:
            self.number_start = pos
            self.state = "minus" if ch == "-" else "zero" if ch == "0" else "integer"
        elif ch == "t":
            self.state = "literal"
            self.literal = "rue"
        elif ch == "f":
            self.state = "literal"
            self.literal = "alse"
        elif ch == "n":
            self.state = "literal"
            self.literal = "ull"
        else:
            return self.fail("a value")
        return True

    def number(self, ch: str) -> bool:
        """Take the next character of a number if it can be one. A number is an optional minus, then 0 or
        digits that do not start with 0, then optionally a point and digits, then optionally an exponent."""
        state = self.state
        digit = ch in DIGITS
        if state == "minus":
            if not digit:
                return False
            self.state = "zero" if ch == "0" else "integer"
        elif state == "zero" or state == "integer" or state == "fraction":
            if digit and state != "zero":
                return True
            if ch == "." and state != "fraction":
                self.state = "point"
            elif ch == "e" or ch == "E":
                self.state = "exponent"
            else:
                return False
        elif state == "point":
            if not digit:
                return False
            self.state = "fraction"
        elif state == "exponent" and (ch == "+" or ch == "-"):
            self.state = "exponent sign"
        else:  # after the e, after its sign, or among the exponent's digits
            if not digit:
                return False
            self.state = "exponent digits"
        return True

    def end_key(self, pos: int) -> None:
        self.state = "colon"
        if self.stack.size() != 1:
            return
        name = self.text[self.key_start:pos]
        self.key_row = -1
        for row in range(len(self.names)):
            if self.names[row] == name:
                self.key_row = row
        if self.key_row < 0:  # a field nobody announced
            self.key_row = self.fields.add_row(name)
            self.names.append(name)
            self.values.append("")

    def end_value(self, end: int) -> None:
        """A value is complete; `end` is the position just after its last character."""
        self.state = "after value"
        if self.stack.size() == 1:
            self.values[self.field] = self.text[self.value_start:end]
            self.fields.set_text(self.field, STATUS, "done")
            self.fields.mark(self.field, STATUS, "done")
            self.fields.set(self.field, CHARS, end - self.value_start)
            self.field = -1

    def close(self, pos: int) -> None:
        self.stack.pop()
        if self.stack.empty():
            self.state = "end"
        else:
            self.end_value(pos + 1)

    def fail(self, expected: str) -> bool:
        self.error = expected
        return False


def parse_stream(fragments: list[str], names: list[str], t: Tracer) -> tuple[str, list[str], list[str], int]:
    """Feed the fragments to a parser. Return how it ended ("complete", "cut off" or "malformed"), the
    names of the fields, their values ("" for a field that is not complete), and the position of the
    character that was rejected (-1 if none was)."""
    width = 1
    for fragment in fragments:
        width = max(width, len(fragment))
    stream = t.table("stream", [], [str(c + 1) for c in range(width)])
    stack = t.symbol_stack("open containers")
    fields = t.table("fields", names, ["status", "chars"])
    for row in range(len(names)):
        fields.set_text(row, STATUS, "-")
    parser = StreamParser(stack, fields, names)
    warned = False
    for k, fragment in enumerate(fragments):
        row = stream.add_row(f"fragment {k + 1}")
        for c, ch in enumerate(fragment):
            stream.set_text(row, c, ch)
        for c, ch in enumerate(fragment):
            if not parser.feed(ch):
                stream.mark(row, c, "rejected")
                bad = len(parser.text) - 1
                if parser.field >= 0:
                    fields.set_text(parser.field, STATUS, "bad")
                    fields.mark(parser.field, STATUS, "rejected")
                t.note(f"Malformed at character {bad + 1}: \"{ch}\" where the parser expected {parser.error}. "
                       "The call is rejected")
                return "malformed", parser.names, parser.values, bad
            stream.mark(row, c, "visited")
        t.set("complete fields", sum(1 for value in parser.values if value != ""))
        if parser.field >= 0:
            fields.set(parser.field, CHARS, len(parser.text) - parser.value_start)
        if parser.state in ENDED_NUMBER and k + 1 < len(fragments) and not warned:
            warned = True
            t.note(f"The fragment ends with the number {parser.text[parser.number_start:]}, but more digits may "
                   "follow: a number is complete only when the character after it arrives")
    if parser.state == "end":
        t.note("The closing } arrived: every field is complete and the call can run")
        return "complete", parser.names, parser.values, -1
    if parser.field >= 0:
        fields.set_text(parser.field, STATUS, "cut")
        fields.mark(parser.field, STATUS, "rejected")
    usable = [parser.names[row] for row in range(len(parser.names)) if parser.values[row] != ""]
    cut = f"\"{parser.names[parser.field]}\" was cut short and must be discarded" if parser.field >= 0 else "it ends between fields"
    t.note(f"The stream stopped with {stack.size()} {'container' if stack.size() == 1 else 'containers'} open: {cut}. "
           f"Complete: {', '.join(usable) if usable else 'nothing'}")
    return "cut off", parser.names, parser.values, -1


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Read")
    t.legend("active", "Arriving")
    t.legend("done", "Complete")
    t.legend("rejected", "Rejected")
    parse_stream(input["fragments"], input["fields"], t)
