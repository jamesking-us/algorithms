"""Generators for the developer-tools topics of the eighth phase: bisecting a history, delta debugging,
three-way merge, coverage-guided fuzzing, trigram code search, Merkle tree sync, incremental builds,
the typosquat check and the text CRDT."""

from algoviz import Prng, Tracer
from topics.developer_tools.text_crdt import Session

from . import generator


def random_string(prng: Prng, alphabet: str, length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(length))


@generator("developer-tools/git-bisect")
def history(prng: Prng) -> dict:
    """2 to 24 commits with the breaking change anywhere after the first. Sometimes a few of the
    commits in between cannot be tested, and sometimes the test lies on a few."""
    commits = 2 + prng.next_int(23)
    first_bad = 1 + prng.next_int(commits - 1)
    untestable = []
    flaky = []
    if prng.next_int(2) == 0:
        untestable = [c for c in range(1, commits - 1) if prng.next_int(4) == 0]
    if prng.next_int(3) == 0:
        flaky = [c for c in range(1, commits - 1) if prng.next_int(6) == 0]
    return {"commits": commits, "first_bad": first_bad, "untestable": untestable, "flaky": flaky}


@generator("developer-tools/delta-debugging")
def failing_input(prng: Prng) -> dict:
    """1 to 12 elements over a small vocabulary, so that repeats are common. The trigger is usually
    one to three of the elements in their order; sometimes it is random, and then the input may pass."""
    words = ["a", "b", "c", "d", "e"]
    elements = [words[prng.next_int(len(words))] for _ in range(1 + prng.next_int(12))]
    if prng.next_int(6) == 0:
        trigger = [words[prng.next_int(len(words))] for _ in range(1 + prng.next_int(3))]
    else:
        chosen = [i for i in range(len(elements)) if prng.next_int(len(elements)) < 2][:3]
        if not chosen:
            chosen = [prng.next_int(len(elements))]
        trigger = [elements[i] for i in chosen]
    return {"elements": elements, "trigger": trigger}


def edited(prng: Prng, base: str, alphabet: str) -> str:
    """A copy of the base with some lines deleted, replaced or inserted."""
    out = ""
    for line in base:
        choice = prng.next_int(8)
        if choice == 0:
            continue
        if choice == 1:
            out += alphabet[prng.next_int(len(alphabet))]
        elif choice == 2:
            out += alphabet[prng.next_int(len(alphabet))] + line
        else:
            out += line
    if prng.next_int(6) == 0:
        out += alphabet[prng.next_int(len(alphabet))]
    return out


@generator("developer-tools/three-way-merge")
def three_versions(prng: Prng) -> dict:
    """A base of up to 9 lines over a small alphabet, so that repeated lines are common, and two
    copies of it edited independently. Sometimes one copy is left alone."""
    alphabet = ["ABCDEFGH", "ABC"][prng.next_int(2)]
    base = random_string(prng, alphabet, prng.next_int(10))
    ours = base if prng.next_int(6) == 0 else edited(prng, base, alphabet + "XY")
    theirs = base if prng.next_int(6) == 0 else edited(prng, base, alphabet + "XZ")
    return {"base": base, "ours": ours, "theirs": theirs}


@generator("developer-tools/coverage-guided-fuzzing")
def fuzz_target(prng: Prng) -> dict:
    """A first input of 2 to 6 bytes, 1 to 3 nested checks of one byte (sometimes two) at random
    places, a small alphabet, sometimes a dictionary that holds the constants, and a small budget."""
    size = 2 + prng.next_int(5)
    alphabet = ["ab", "abc", "abcd"][prng.next_int(3)]
    checks = []
    for _ in range(1 + prng.next_int(3)):
        length = 2 if prng.next_int(4) == 0 else 1
        checks.append({"at": prng.next_int(size - length + 1), "text": random_string(prng, alphabet, length)})
    dictionary = []
    if prng.next_int(3) == 0:
        dictionary = [check["text"] for check in checks if prng.next_int(3) > 0]
        dictionary.append(random_string(prng, alphabet, 1 + prng.next_int(2)))
    return {
        "first_input": random_string(prng, "." + alphabet[0], size),
        "checks": checks,
        "alphabet": alphabet,
        "dictionary": dictionary,
        "guided": prng.next_int(4) > 0,
        "budget": 1 + prng.next_int(120),
        "seed": prng.next_int(1_000_000),
    }


@generator("developer-tools/trigram-code-search")
def files_and_query(prng: Prng) -> dict:
    """1 to 6 files of up to 14 characters over four symbols, and a query of up to 6 characters that
    is usually cut from one of the files and sometimes has a character changed."""
    alphabet = "ab_("
    contents = [random_string(prng, alphabet, prng.next_int(15)) for _ in range(1 + prng.next_int(6))]
    source = contents[prng.next_int(len(contents))]
    if prng.next_int(5) == 0 or not source:
        query = random_string(prng, alphabet, prng.next_int(7))
    else:
        start = prng.next_int(len(source))
        query = source[start:start + 1 + prng.next_int(6)]
        if prng.next_int(3) == 0:
            at = prng.next_int(len(query))
            query = query[:at] + alphabet[prng.next_int(len(alphabet))] + query[at + 1:]
    return {"names": [f"f{i}.py" for i in range(len(contents))], "contents": contents, "query": query}


@generator("developer-tools/merkle-tree-sync")
def two_copies(prng: Prng) -> dict:
    """1 to 16 file slots, each empty or holding one of three versions, and a second copy in which
    each slot differs with a chance that is itself drawn, so that equal copies are common."""
    versions = ["", "v1", "v1", "v2", "v3"]
    count = 1 + prng.next_int(16)
    ours = [versions[prng.next_int(len(versions))] for _ in range(count)]
    theirs = list(ours)
    chance = prng.next_int(5)
    for i in range(count):
        if prng.next_int(8) < chance:
            theirs[i] = versions[prng.next_int(len(versions))]
    return {"names": [chr(ord("a") + i) for i in range(count)], "ours": ours, "theirs": theirs}


@generator("developer-tools/incremental-build")
def build_graph(prng: Prng) -> dict:
    """1 to 8 targets on a lattice, each depending on some earlier ones, with a line of source that
    may end in a comment. The edit changes the code or only the comment of one target."""
    n = 1 + prng.next_int(8)
    nodes = [{"label": f"t{i}", "x": (1 + 2 * (i % 3)) / 6, "y": (1 + 2 * (i // 3)) / 6} for i in range(n)]
    edges = [[u, v] for v in range(n) for u in range(v) if prng.next_int(3) == 0]
    codes = ["a = 1", "b = f(a)", "c = g(b)", "run()"]
    comments = ["", "", "  # note", " # todo", "#x"]
    sources = [codes[prng.next_int(len(codes))] + comments[prng.next_int(len(comments))] for _ in range(n)]
    target = prng.next_int(n)
    code = sources[target].split("#")[0].rstrip(" ")
    if prng.next_int(2) == 0:
        code = codes[prng.next_int(len(codes))]
    source = code + comments[prng.next_int(len(comments))]
    if prng.next_int(8) == 0:
        source = sources[target]  # an edit that changes nothing
    return {
        "graph": {"directed": True, "nodes": nodes, "edges": edges},
        "sources": sources,
        "costs": [1 + prng.next_int(9) for _ in range(n)],
        "edit": {"target": target, "source": source},
        "rule": ["hash", "hash", "timestamp"][prng.next_int(3)],
    }


@generator("developer-tools/typosquat-check")
def package_names(prng: Prng) -> dict:
    """1 to 6 distinct names of 1 to 6 letters over three letters, and a proposed name that is one
    of them, one of them with up to three random edits, or random."""
    alphabet = "abc"
    registry: list[str] = []
    for _ in range(1 + prng.next_int(6)):
        name = random_string(prng, alphabet, 1 + prng.next_int(6))
        if name not in registry:
            registry.append(name)
    proposed = registry[prng.next_int(len(registry))]
    choice = prng.next_int(6)
    if choice == 0:
        proposed = random_string(prng, alphabet, 1 + prng.next_int(6))
    elif choice > 1:
        for _ in range(1 + prng.next_int(3)):
            at = prng.next_int(len(proposed) + 1)
            kind = prng.next_int(3)
            letter = alphabet[prng.next_int(len(alphabet))]
            if kind == 0:
                proposed = proposed[:at] + letter + proposed[at:]
            elif kind == 1 and at < len(proposed) and len(proposed) > 1:
                proposed = proposed[:at] + proposed[at + 1:]
            elif at < len(proposed):
                proposed = proposed[:at] + letter + proposed[at + 1:]
    return {"proposed": proposed, "registry": registry, "max_distance": 1 + prng.next_int(2)}


@generator("developer-tools/text-crdt")
def editing_session(prng: Prng) -> dict:
    """A starting text of up to 4 characters and up to 12 steps: either replica types or deletes at
    a position that exists in its own text at that moment, or an operation made earlier is delivered
    to either replica, in any order. The session is played here to know what each replica shows."""
    start = random_string(prng, "abc", prng.next_int(5))
    session = Session(start, Tracer.none())
    steps = []
    for _ in range(1 + prng.next_int(12)):
        choice = prng.next_int(5)
        by = prng.next_int(2)
        length = len(session.replicas[by].text())
        if choice < 2 or not session.operations:
            step = {"do": "insert", "at": "AB"[by], "position": prng.next_int(length + 1), "char": "xyz"[prng.next_int(3)]}
            session.made(session.replicas[by].type(step["position"], step["char"]), by)
        elif choice == 2 and length > 0:
            step = {"do": "delete", "at": "AB"[by], "position": 1 + prng.next_int(length)}
            session.made(session.replicas[by].erase(step["position"]), by)
        else:
            step = {"do": "deliver", "operation": 1 + prng.next_int(len(session.operations)), "to": "AB"[by]}
            session.deliver(step["operation"] - 1, by)
        steps.append(step)
    return {"start": start, "steps": steps}
