"""Byte-pair encoding: build a vocabulary by merging the most frequent pair of neighbouring symbols, over and over, then split new text with the same merges."""

from algoviz import TracedGrid, TracedList, Tracer

LEFT, RIGHT, COUNT = 0, 1, 2  # the rows of the pair table: one column for each pair
TOKEN, FROM_LEFT, FROM_RIGHT = 0, 1, 2  # the rows of the vocabulary: one column for each token id
UNKNOWN = -1  # the id of a symbol the vocabulary does not have


class Sheet:
    """A table of short texts that rewrites only the cells whose content changes."""

    def __init__(self, table: TracedGrid) -> None:
        self.table = table
        self.shown = [[""] * table.cols() for _ in range(table.rows())]

    def write(self, r: int, c: int, text: str) -> None:
        if self.shown[r][c] == text:
            return
        self.shown[r][c] = text
        if text == "":
            self.table.clear(r, c)
        else:
            self.table.set_text(r, c, text)

    def write_row(self, r: int, symbols: list[str]) -> None:
        """Show `symbols` from the left of row `r` and empty the cells after them."""
        for c in range(self.table.cols()):
            self.write(r, c, symbols[c] if c < len(symbols) else "")


def split_words(text: str) -> list[str]:
    """The words of a text: the stretches between spaces."""
    return [word for word in text.split(" ") if word != ""]


def count_pairs(words: list[list[str]], counts: list[int]) -> tuple[list[tuple[str, str]], list[int]]:
    """Every pair of neighbouring symbols and how often it occurs in the corpus, in the order the pairs are first met.

    A word that occurs `counts[w]` times adds that much for each place the pair occurs in it.
    """
    pairs: list[tuple[str, str]] = []
    totals: list[int] = []
    for w in range(len(words)):
        symbols = words[w]
        for i in range(len(symbols) - 1):
            pair = (symbols[i], symbols[i + 1])
            if pair not in pairs:
                pairs.append(pair)
                totals.append(0)
            totals[pairs.index(pair)] += counts[w]
    return pairs, totals


def merge(symbols: list[str], left: str, right: str) -> list[str]:
    """Replace each `left` followed by `right` with the one symbol `left + right`, scanning from the left."""
    merged = []
    i = 0
    while i < len(symbols):
        if i + 1 < len(symbols) and symbols[i] == left and symbols[i + 1] == right:
            merged.append(left + right)
            i += 2
        else:
            merged.append(symbols[i])
            i += 1
    return merged


def train(
    words: list[list[str]], counts: list[int], limit: int, tokens: list[str],
    word_sheet: Sheet, pair_sheet: Sheet, vocabulary: TracedGrid, t: Tracer,
) -> list[tuple[str, str]]:
    """Merge the most frequent pair, at most `limit` times. Returns the merges in the order they were made.

    `words` holds each distinct word as its list of symbols and is rewritten in place; every merge
    adds its new symbol to `tokens`, so a token's id is its place in that list.
    """
    merges: list[tuple[str, str]] = []
    while len(merges) < limit:
        pairs, totals = count_pairs(words, counts)
        for k in range(pair_sheet.table.cols()):
            pair_sheet.write(LEFT, k, pairs[k][0] if k < len(pairs) else "")
            pair_sheet.write(RIGHT, k, pairs[k][1] if k < len(pairs) else "")
            pair_sheet.write(COUNT, k, str(totals[k]) if k < len(pairs) else "")
        if len(pairs) == 0:
            t.note("Every word is one token: there is no pair left to merge")
            break
        best = 0  # the most frequent pair; of several equally frequent, the one met first
        for k in range(1, len(pairs)):
            if totals[k] > totals[best]:
                best = k
        left, right = pairs[best]
        pair_sheet.table.mark(COUNT, best, "pivot")
        merges.append((left, right))
        t.set("merges", len(merges))
        token = len(tokens)
        tokens.append(left + right)
        vocabulary.set_text(TOKEN, token, left + right)
        vocabulary.set_text(FROM_LEFT, token, left)
        vocabulary.set_text(FROM_RIGHT, token, right)
        for w in range(len(words)):
            words[w] = merge(words[w], left, right)
            word_sheet.write_row(w, words[w])
        pair_sheet.table.mark(COUNT, best, "idle")
    return merges


def encode(
    text: list[str], merges: list[tuple[str, str]], tokens: list[str], base: int,
    sheet: Sheet, vocabulary: TracedGrid, ids: TracedList, t: Tracer,
) -> list[int]:
    """Split each word into characters, then apply the merges in the order they were learned. Returns the token ids.

    `base` is the number of single characters in the vocabulary, so merge m made token `base + m`.
    """
    words = [list(word) for word in text]
    for w in range(len(words)):
        sheet.write_row(w, words[w])
    for m in range(len(merges)):
        left, right = merges[m]
        vocabulary.mark(TOKEN, base + m, "active")
        used = False
        for w in range(len(words)):
            merged = merge(words[w], left, right)
            if len(merged) < len(words[w]):
                used = True
                words[w] = merged
                sheet.write_row(w, merged)
        vocabulary.mark(TOKEN, base + m, "visited" if used else "idle")
    encoded: list[int] = []
    for w in range(len(words)):
        for c in range(len(words[w])):
            token = tokens.index(words[w][c]) if words[w][c] in tokens else UNKNOWN
            if token == UNKNOWN:
                sheet.table.mark(w, c, "rejected")  # a character the training text never had
            ids.append(token)
            encoded.append(token)
        t.note(f"{text[w]} = {' + '.join(words[w])}")
    return encoded


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Most frequent pair")
    t.legend("active", "Merge being applied")
    t.legend("visited", "Merge used")
    t.legend("rejected", "Not in the vocabulary")
    # The corpus as its distinct words, each with the number of times it occurs.
    distinct: list[str] = []
    counts: list[int] = []
    for word in split_words(input["corpus"]):
        if word not in distinct:
            distinct.append(word)
            counts.append(0)
        counts[distinct.index(word)] += 1
    words = [list(word) for word in distinct]
    limit = input["merges"]

    # The vocabulary starts as the single characters, in the order they first appear.
    tokens: list[str] = []
    for symbols in words:
        for ch in symbols:
            if ch not in tokens:
                tokens.append(ch)
    base = len(tokens)

    longest = max(len(word) for word in distinct)
    places = 0  # the number of neighbouring pairs in the corpus: no round can have more different pairs
    for word in distinct:
        places += len(word) - 1
    word_table = t.table("words", [f"{distinct[w]} x{counts[w]}" for w in range(len(distinct))],
                         [str(c + 1) for c in range(longest)])
    pair_table = t.table("pair counts", ["left", "right", "count"], [str(k + 1) for k in range(max(1, places))])
    vocabulary = t.table("vocabulary", ["token", "left", "right"], [str(k) for k in range(base + limit)])
    word_sheet = Sheet(word_table)
    for w in range(len(words)):
        word_sheet.write_row(w, words[w])
    for k in range(base):
        vocabulary.set_text(TOKEN, k, tokens[k])
    merges = train(words, counts, limit, tokens, word_sheet, Sheet(pair_table), vocabulary, t)
    t.note(f"Training is over: {base} characters and {len(merges)} merges make {len(tokens)} tokens")

    text = split_words(input["encode"])
    if len(text) == 0:
        return
    encoding = t.table("encoding", text, [str(c + 1) for c in range(max(len(word) for word in text))])
    ids = t.list("token ids")
    encode(text, merges, tokens, base, Sheet(encoding), vocabulary, ids, t)
