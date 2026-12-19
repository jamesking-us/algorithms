"""Contamination check: find benchmark items that also appear in a training corpus. Hash every run of
n consecutive words (n-gram) of the corpus into a set; score each benchmark item by the share of its
own n-grams found there; flag the items above a threshold; then compare the pass rate on flagged items
with the rate on the rest. A canary string, an unlikely marker published with the benchmark, is looked
for as well. The corpus is a handful of invented sentences, and whether an item was passed comes from a
lookup table that stands in for a model."""

from algoviz import TracedBuckets, TracedGrid, Tracer

FNV_OFFSET = 2166136261
FNV_PRIME = 16777619
NGRAMS, FOUND, SHARE, FLAGGED, PASSED = 0, 1, 2, 3, 4  # the columns of the benchmark table


def split_words(text: str) -> list[str]:
    """The words of a text, separated by spaces."""
    words: list[str] = []
    i = 0
    while i < len(text):
        if text[i] == " ":
            i += 1
            continue
        j = i
        while j < len(text) and text[j] != " ":
            j += 1
        words.append(text[i:j])
        i = j
    return words


def run_of_words(words: list[str], first: int, n: int) -> str:
    """Words first .. first + n - 1 with a space between each two: the n-gram as it is shown."""
    shown = words[first]
    for k in range(first + 1, first + n):
        shown += " " + words[k]
    return shown


def ngram_key(words: list[str], first: int, n: int) -> int:
    """The 32-bit FNV-1a hash of words first .. first + n - 1 joined by spaces, less its top bit."""
    h = FNV_OFFSET
    for k in range(first, first + n):
        if k > first:
            h = ((h ^ 32) * FNV_PRIME) & 0xFFFFFFFF  # the space between two words
        for ch in words[k]:
            h = ((h ^ ord(ch)) * FNV_PRIME) & 0xFFFFFFFF
    return h & 0x7FFFFFFF


def short(key: int) -> str:
    """The last four hexadecimal digits of a key, to show in the table."""
    return "".join("0123456789abcdef"[(key >> shift) & 15] for shift in (12, 8, 4, 0))


def position(seen: TracedBuckets, key: int) -> int:
    """Where the key is in its bucket, or -1."""
    bucket = key % seen.count()
    for i in range(seen.size(bucket)):
        if seen.peek_key(bucket, i) == key:
            return i
    return -1


def index_corpus(corpus: list[str], n: int, seen: TracedBuckets, t: Tracer) -> int:
    """Put the hash of every n-gram of every document into the set. Return how many distinct ones."""
    stored = 0
    for d in range(len(corpus)):
        t.set("reading", f"corpus document {d + 1}")
        words = split_words(corpus[d])
        for first in range(len(words) - n + 1):
            key = ngram_key(words, first, n)
            if position(seen, key) < 0:
                t.set("n-gram", run_of_words(words, first, n))
                seen.put(key % seen.count(), key, label=short(key))
                stored += 1
    return stored


def overlap(text: str, n: int, seen: TracedBuckets, t: Tracer) -> tuple[int, int]:
    """Slide a window of n words along the item and look each n-gram up. Return how many n-grams the
    item has and how many of them are in the set."""
    words = split_words(text)
    total = len(words) - n + 1
    found = 0
    for first in range(total):
        key = ngram_key(words, first, n)
        t.set("n-gram", run_of_words(words, first, n))
        seen.probe(key % seen.count())
        i = position(seen, key)
        if i >= 0:
            seen.key(key % seen.count(), i)
            found += 1
    return max(total, 0), found


def find_canary(corpus: list[str], canary: str) -> int:
    """The number of the first document that contains the canary string as a word, or 0."""
    for d in range(len(corpus)):
        for word in split_words(corpus[d]):
            if word == canary:
                return d + 1
    return 0


def check(items: list[dict], n: int, threshold: int, seen: TracedBuckets, table: TracedGrid, t: Tracer) -> list[bool]:
    """Score every item and flag those whose share of n-grams found is at least `threshold` percent."""
    flagged = []
    for i in range(len(items)):
        t.set("reading", f"benchmark item {i + 1}")
        total, found = overlap(items[i]["text"], n, seen, t)
        table.set(i, NGRAMS, total)
        table.set(i, FOUND, found)
        share = 100 * found // total if total > 0 else 0
        table.set(i, SHARE, share)
        flag = total > 0 and 100 * found >= threshold * total
        if flag:
            table.set_text(i, FLAGGED, "flag")
            table.mark(i, FLAGGED, "target")
        flagged.append(flag)
    return flagged


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Flagged: overlaps the corpus")
    t.legend("done", "Passed")
    t.legend("frontier", "The check got this item wrong")
    n = input["n"]
    threshold = input["threshold"]
    corpus = input["corpus"]
    items = input["items"]
    t.set("n", n)
    seen = t.buckets("corpus n-grams", input["buckets"])
    stored = index_corpus(corpus, n, seen, t)
    t.note(f"The corpus of {len(corpus)} documents has {stored} distinct runs of {n} words. Only their hashes are "
           f"kept: four digits of each are shown")
    table = t.table("benchmark", [f"item {i + 1}, {items[i]['origin']}" for i in range(len(items))],
                    ["n-grams", "found", "share %", "flagged", "passed"])
    flagged = check(items, n, threshold, seen, table, t)

    # The stand-in's results on the items the check flagged and on the ones it calls clean.
    flagged_count = 0
    flagged_passed = 0
    clean_passed = 0
    missed = 0
    false_flags = 0
    for i in range(len(items)):
        passed = items[i]["passed"] == 1
        table.set_text(i, PASSED, "yes" if passed else "no")
        if passed:
            table.mark(i, PASSED, "done")
        if flagged[i]:
            flagged_count += 1
            flagged_passed += 1 if passed else 0
        else:
            clean_passed += 1 if passed else 0
        if flagged[i] and items[i]["origin"] == "new":
            false_flags += 1
            table.mark(i, FLAGGED, "frontier")
        if not flagged[i] and items[i]["origin"] != "new":
            missed += 1
            table.set_text(i, FLAGGED, "miss")
            table.mark(i, FLAGGED, "frontier")
    clean_count = len(items) - flagged_count
    t.set("passed, flagged items", f"{flagged_passed} of {flagged_count}")
    t.set("passed, other items", f"{clean_passed} of {clean_count}")
    t.set("leaked items missed", missed)
    t.set("new items flagged", false_flags)
    if input["canary"] != "":
        document = find_canary(corpus, input["canary"])
        t.set("canary string", f"in document {document}" if document > 0 else "not in the corpus")
        if document > 0:
            t.note(f"The benchmark's canary string {input['canary']} is in document {document}: the benchmark file "
                   f"itself was collected, whatever the overlap scores say")
    if flagged_count == 0:
        t.note(f"No item shares {threshold}% of its {n}-word runs with the corpus. The stand-in passes "
               f"{clean_passed} of {clean_count} items")
    else:
        t.note(f"Flagged items: the stand-in passes {flagged_passed} of {flagged_count}. Other items: {clean_passed} of "
               f"{clean_count}. The second figure is the one to report, as far as the check can be trusted")
