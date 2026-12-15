"""Chunking text for retrieval: cut a document into pieces small enough to index and retrieve one at
a time, either every fixed number of tokens with an overlap, or at paragraph and sentence ends up to a
size limit. A token here is a whitespace-separated word."""

from algoviz import TracedGrid, Tracer

ENDS, FACT = 0, 1  # the two rows above the chunks


def split_words(text: str) -> list[str]:
    """The whitespace-separated words of a text."""
    found: list[str] = []
    word = ""
    for ch in text:
        if ch != " ":
            word += ch
        elif word != "":
            found.append(word)
            word = ""
    if word != "":
        found.append(word)
    return found


def fixed_chunks(table: TracedGrid, count: int, size: int, overlap: int) -> list[tuple[int, int]]:
    """Chunks of `size` tokens, each starting `size - overlap` tokens after the one before.

    A chunk is returned as its first and last token. The last chunk may be shorter.
    """
    chunks: list[tuple[int, int]] = []
    step = size - overlap
    start = 0
    while start < count:
        end = min(start + size, count) - 1
        row = table.add_row(f"fixed {len(chunks) + 1}")
        for k in range(start, end + 1):
            table.set(row, k, k - start + 1)  # the chunk takes one more token
        chunks.append((start, end))
        if end == count - 1:
            break
        start += step
    return chunks


def last_break(sentence_end: list[bool], paragraph_end: list[bool], start: int, reach: int) -> int:
    """The best token to end a chunk on, among tokens start..reach.

    That is the last one that ends a paragraph; failing that, the last one that ends a sentence;
    failing that, `reach` itself, which cuts a sentence in two.
    """
    if reach == len(sentence_end) - 1:
        return reach  # the rest of the document fits
    for k in range(reach, start - 1, -1):
        if paragraph_end[k]:
            return k
    for k in range(reach, start - 1, -1):
        if sentence_end[k]:
            return k
    return reach


def boundary_chunks(table: TracedGrid, sentence_end: list[bool], paragraph_end: list[bool], limit: int) -> list[tuple[int, int]]:
    """Chunks of at most `limit` tokens that end at a paragraph or sentence end wherever one is in reach."""
    chunks: list[tuple[int, int]] = []
    count = len(sentence_end)
    start = 0
    while start < count:
        reach = min(start + limit, count) - 1
        row = table.add_row(f"boundary {len(chunks) + 1}")
        for k in range(start, reach + 1):
            table.set(row, k, k - start + 1)  # take as many tokens as the limit allows
        end = last_break(sentence_end, paragraph_end, start, reach)
        for k in range(reach, end, -1):
            table.clear(row, k)  # then give back the tokens after the break
        chunks.append((start, end))
        start = end + 1
    return chunks


def find_phrase(words: list[str], phrase: list[str]) -> tuple[int, int]:
    """The first and last token of the first place the phrase's words occur in a row, or (-1, -1)."""
    for first in range(len(words) - len(phrase) + 1):
        matched = 0
        while matched < len(phrase) and words[first + matched] == phrase[matched]:
            matched += 1
        if matched == len(phrase) and matched > 0:
            return first, first + matched - 1
    return -1, -1


def holder(chunks: list[tuple[int, int]], first: int, last: int) -> int:
    """The first chunk that contains tokens first..last entirely, or -1 if every chunk misses some."""
    for c in range(len(chunks)):
        if chunks[c][0] <= first and last <= chunks[c][1]:
            return c
    return -1


def report(t: Tracer, table: TracedGrid, method: str, top: int, chunks: list[tuple[int, int]], fact: tuple[int, int]) -> None:
    """Say which chunks hold the fact, whole or in part. The chunks' rows start at row `top`."""
    if fact[0] < 0:
        return
    held = table.cols() - 1
    for c in range(len(chunks)):
        first, last = chunks[c]
        if first <= fact[0] and fact[1] <= last:
            table.set_text(top + c, held, "all")
            table.mark(top + c, held, "done")
        elif first <= fact[1] and fact[0] <= last:
            table.set_text(top + c, held, "part")
            table.mark(top + c, held, "rejected")
    whole = holder(chunks, fact[0], fact[1])
    if whole >= 0:
        t.note(f"The chunk {method} {whole + 1} holds the whole fact")
    else:
        t.note(f"The fact is cut: no {method} chunk holds all of it")


def run(input: dict, t: Tracer) -> None:
    words: list[str] = []
    paragraph_end: list[bool] = []
    for paragraph in input["paragraphs"]:
        for word in split_words(paragraph):
            words.append(word)
            paragraph_end.append(False)
        if words:
            paragraph_end[-1] = True
    sentence_end = [word[-1] in ".!?" for word in words]
    fact = find_phrase(words, split_words(input["fact"]))

    table = t.table("chunks", ["ends", "fact"], words + ["fact held"])
    t.legend("target", "The fact")
    t.legend("done", "Holds the whole fact")
    t.legend("rejected", "Holds part of the fact")
    t.set("tokens", len(words))
    for k in range(len(words)):
        if paragraph_end[k]:
            table.set_text(ENDS, k, "P")
        elif sentence_end[k]:
            table.set_text(ENDS, k, "S")
    if fact[0] >= 0:
        for k in range(fact[0], fact[1] + 1):
            table.mark(FACT, k, "target")

    t.set("size", input["size"])
    t.set("overlap", input["overlap"])
    chunks = fixed_chunks(table, len(words), input["size"], input["overlap"])
    report(t, table, "fixed", 2, chunks, fact)

    t.set("limit", input["limit"])
    top = table.rows()
    chunks = boundary_chunks(table, sentence_end, paragraph_end, input["limit"])
    report(t, table, "boundary", top, chunks, fact)
