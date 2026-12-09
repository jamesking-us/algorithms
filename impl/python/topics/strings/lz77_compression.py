"""LZ77 compression: replace a stretch of text that occurred a little earlier with a reference back to it."""

from algoviz import TracedText, Tracer

WINDOW = 8  # how far back a match may start; real compressors look back tens of thousands of characters

# A token says: copy `length` characters starting `offset` back from the end of what has
# been written so far, then write the character `literal`.
Token = tuple[int, int, str]


def written(token: Token) -> str:
    """A token as it is shown in the output."""
    offset, length, literal = token
    return f"({offset},{length},{literal})"


def compress(source: TracedText, output: TracedText) -> list[Token]:
    """Turn the text into tokens, each a copy of something in the window followed by one new character."""
    n = source.size()
    tokens: list[Token] = []
    position = 0  # everything before this is encoded
    while position < n:
        if position > 0:
            source.range("window", max(0, position - WINDOW), position - 1)
        # Find the longest stretch starting in the window that repeats what starts at position.
        # It may run on past position, into the very text it is being compared with.
        limit = n - 1 - position  # the last character is kept back to end the token
        best_offset = 0
        best_length = 0
        for offset in range(1, min(WINDOW, position) + 1):  # nearest first, so that it wins a tie
            length = 0
            while length < limit and source.equal(position - offset + length, source, position + length):
                length += 1
            if length > best_length:
                best_offset = offset
                best_length = length
        if best_length > 0:
            source.range("match", position - best_offset, position - best_offset + best_length - 1)
        literal = source.get(position + best_length)
        token = (best_offset, best_length, literal)
        tokens.append(token)
        output.append(written(token))
        for i in range(position, position + best_length + 1):
            source.mark(i, "done")
        if best_length > 0:
            source.range("match", 0, -1)
        position += best_length + 1
    if n > 1:
        source.range("window", 0, -1)
    return tokens


def decompress(tokens: list[Token], output: TracedText, decoded: TracedText) -> str:
    """Rebuild the text from the tokens."""
    at = 0  # where the current token starts in the output
    for token in tokens:
        offset, length, literal = token
        output.range("token", at, at + len(written(token)) - 1)
        at += len(written(token))
        for _ in range(length):
            # One character at a time: when length > offset this reads characters written a moment ago.
            ch = decoded.get(decoded.size() - offset)
            decoded.append(ch)
        decoded.append(literal)
    return decoded.to_string()


def run(input: dict, t: Tracer) -> None:
    source = t.text("input", input["text"])
    output = t.text("output", "")
    tokens = compress(source, output)
    decoded = t.text("decoded", "")
    decompress(tokens, output, decoded)
