"""Word break: can a string be split into dictionary words? Decide it for every prefix, shortest first."""

from algoviz import Tracer


def word_break(s: str, words: list[str], t: Tracer) -> list[str] | None:
    """Return dictionary words that, written one after another, spell s, or None if no words do."""
    n = len(s)
    text = t.text("text", s)
    # Row 0, column e: 1 if the first e characters split into words. Row k + 1: what words[k] says there.
    dp = t.table("dp", ["split"] + words, [""] + list(s))
    dp.set(0, 0, 1)  # the empty prefix needs no words

    for end in range(1, n + 1):
        splits = 0
        for k, word in enumerate(words):
            begin = end - len(word)
            if begin < 0:
                continue  # the word is longer than the prefix
            text.range("word", begin, end - 1)
            if s[begin:end] == word:
                before = dp.get(0, begin)  # can the text before this word be split?
                dp.set(k + 1, end, before)
                if before == 1:
                    splits = 1
        dp.set(0, end, splits)
    text.range("word", 1, 0)

    if dp.value(0, n) == 0:
        t.note("No split into dictionary words covers the whole text")
        return None

    # Walk back from the end: a 1 in a word's row says that word can end the split there.
    sentence = []
    end = n
    dp.mark(0, end, "path")
    while end > 0:
        k = 0
        while dp.value(k + 1, end) != 1:
            k += 1
        dp.mark(k + 1, end, "path")
        begin = end - len(words[k])
        text.range("word", begin, end - 1)
        sentence.append(words[k])
        end = begin
        dp.mark(0, end, "path")
    text.range("word", 1, 0)
    sentence.reverse()
    t.set("words", " ".join(sentence))
    return sentence


def run(input: dict, t: Tracer) -> None:
    word_break(input["text"], input["words"], t)
