"""The LCP array, Ukkonen's suffix tree, LZ78, wildcard matching and Earley parsing, each checked against an independent reference."""

import fnmatch
import io
import json
from functools import lru_cache

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p6_strings import earley_case, wildcard_case
from topics.strings import earley_parser, kasai_lcp_array, lz78_compression, ukkonen_suffix_tree, wildcard_matching

seeds = st.integers(min_value=0, max_value=2**63)


def recorded(run, data: dict) -> list[dict]:
    """The events a topic records for an input."""
    out = io.StringIO()
    run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


# -- LCP array (Kasai) ---------------------------------------------------------------------


def lcp_by_brute_force(s: str) -> list[int]:
    order = sorted(range(len(s)), key=lambda i: s[i:])
    lcp = [0] * len(s)
    for k in range(1, len(s)):
        a, b = s[order[k - 1]:], s[order[k]:]
        while lcp[k] < min(len(a), len(b)) and a[lcp[k]] == b[lcp[k]]:
            lcp[k] += 1
    return lcp


@given(st.text(alphabet="abc", min_size=1, max_size=40))
def test_kasai_matches_comparing_neighbours_from_scratch(s):
    t = Tracer.none()
    order = t.table("sorted", ["sa", "lcp"], [str(k) for k in range(len(s))])
    rank = t.table("rank", ["rank"], list(s))
    sa = kasai_lcp_array.sorted_suffixes(s)
    for k, i in enumerate(sa):
        order.set(kasai_lcp_array.SA, k, i)
        rank.set(0, i, k)
    assert kasai_lcp_array.lcp_array(t.text("text", s), order, rank, t) == lcp_by_brute_force(s)


@given(st.text(alphabet="ab", min_size=1, max_size=30))
def test_kasai_compares_fewer_than_2n_characters(s):
    events = recorded(kasai_lcp_array.run, {"text": s})
    assert sum(1 for e in events if e["op"] == "text.compare") < 2 * len(s)
    distinct = [e["value"] for e in events if e["op"] == "var" and e["name"] == "distinct substrings"]
    assert distinct == [len({s[i:j] for i in range(len(s)) for j in range(i + 1, len(s) + 1)})]


# -- suffix tree (Ukkonen) -----------------------------------------------------------------


def build_tree(s: str) -> ukkonen_suffix_tree.SuffixTree:
    t = Tracer.none()
    tree = ukkonen_suffix_tree.SuffixTree(t.text("text", s), t)
    for i in range(len(s)):
        tree.extend(i)
    return tree


def spelled(tree: ukkonen_suffix_tree.SuffixTree) -> dict[int, str]:
    """The string on the path from the root to every node."""
    found = {ukkonen_suffix_tree.ROOT: ""}
    waiting = [ukkonen_suffix_tree.ROOT]
    while waiting:
        v = waiting.pop()
        for w in tree.children[v].values():
            found[w] = found[v] + tree.s[tree.start[w]: tree.last(w) + 1]
            waiting.append(w)
    return found


@given(st.text(alphabet="abc", max_size=14))
def test_ukkonen_tree_holds_every_suffix_once_with_correct_suffix_links(body):
    s = body + "$"
    tree = build_tree(s)
    paths = spelled(tree)
    leaves = sorted(paths[v] for v in paths if tree.is_leaf[v])
    assert leaves == sorted(s[i:] for i in range(len(s)))
    for v in paths:
        if tree.is_leaf[v]:
            assert paths[v] == s[int(tree.names[v]):]  # a leaf is named by where its suffix starts
        elif v != ukkonen_suffix_tree.ROOT:
            assert len(tree.children[v]) >= 2  # an internal node is where suffixes part
            assert paths[tree.link[v]] == paths[v][1:]  # its suffix link drops the first character


@given(st.text(alphabet="ab", max_size=9))
def test_ukkonen_draws_exactly_the_tree_it_builds(body):
    s = body + "$"
    links: dict[int, dict[str, int]] = {}
    notes: dict[int, str] = {}
    for e in recorded(ukkonen_suffix_tree.run, {"text": s}):
        if e["op"] == "nodes.link":
            links.setdefault(e["node"], {})
            if e["to"] is None:
                del links[e["node"]][e["field"]]
            else:
                links[e["node"]][e["field"]] = e["to"]
        elif e["op"] == "nodes.note":
            notes[e["node"]] = e["text"]
    tree = build_tree(s)
    for v in range(len(tree.start)):
        expected = {tree.s[tree.start[w]: tree.last(w) + 1]: w for w in tree.children[v].values()}
        assert links.get(v, {}) == expected
        if v != ukkonen_suffix_tree.ROOT and not tree.is_leaf[v]:
            assert notes[v] == "→" + tree.names[tree.link[v]]


# -- LZ78 ----------------------------------------------------------------------------------


def lz78_by_dictionary(s: str) -> list[tuple[int, str]]:
    """LZ78 with a plain dictionary from phrase to number."""
    known = {"": 0}
    pairs = []
    phrase = ""
    for ch in s:
        if phrase + ch in known:
            phrase += ch
        else:
            pairs.append((known[phrase], ch))
            known[phrase + ch] = len(known)
            phrase = ""
    if phrase:
        pairs.append((known[phrase], ""))
    return pairs


@given(st.text(alphabet="ABC", min_size=1, max_size=40))
def test_lz78_sends_the_same_pairs_and_decodes_the_text(s):
    t = Tracer.none()
    dictionary = lz78_compression.Dictionary(t)
    output = t.table("output", ["index", "char"], [str(k + 1) for k in range(len(s))])
    pairs = lz78_compression.compress(t.text("input", s), dictionary, output)
    assert pairs == lz78_by_dictionary(s)
    decoded = lz78_compression.decompress(output, pairs, dictionary, t.text("decoded", ""), t)
    assert decoded == s


# -- wildcard matching ---------------------------------------------------------------------


def matches(method, text: str, pattern: str) -> bool:
    t = Tracer.none()
    return method(t.text("text", text), t.text("pattern", pattern), t)


@given(st.text(alphabet="ab", max_size=10), st.text(alphabet="ab?*", max_size=8))
def test_wildcard_both_methods_agree_with_fnmatch(text, pattern):
    expected = fnmatch.fnmatchcase(text, pattern)
    assert matches(wildcard_matching.match_table, text, pattern) == expected
    assert matches(wildcard_matching.match_greedy, text, pattern) == expected


@given(seeds)
def test_wildcard_generated_cases_agree_with_fnmatch(seed):
    case = wildcard_case(Prng(seed))
    expected = fnmatch.fnmatchcase(case["text"], case["pattern"])
    events = recorded(wildcard_matching.run, case)
    assert events[-1] == {"op": "var", "name": "match", "value": "yes" if expected else "no", "line": events[-1]["line"]}


# -- Earley parsing ------------------------------------------------------------------------


def derives_by_splitting(rules: list[tuple[str, str]], start: str, words: str) -> bool:
    """Try every way of cutting the string among the symbols of every rule. Every body is
    non-empty, so every symbol stands for at least one character and the search ends."""

    @lru_cache(maxsize=None)
    def sequence(symbols: str, piece: str) -> bool:
        if not symbols:
            return piece == ""
        if len(piece) < len(symbols):
            return False
        first, rest = symbols[0], symbols[1:]
        for cut in range(1, len(piece) - len(rest) + 1):
            if symbol(first, piece[:cut]) and sequence(rest, piece[cut:]):
                return True
        return False

    @lru_cache(maxsize=None)
    def symbol(sym: str, piece: str) -> bool:
        if not earley_parser.is_nonterminal(sym):
            return piece == sym
        return any(sequence(body, piece) for head, body in rules if head == sym)

    return symbol(start, words)


@given(seeds)
def test_earley_agrees_with_trying_every_split(seed):
    case = earley_case(Prng(seed))
    rules = [(head, body) for head, body in case["rules"]]
    t = Tracer.none()
    parser = earley_parser.Parser(rules, t.text("input", case["input"]), t)
    assert parser.parse() == derives_by_splitting(rules, rules[0][0], case["input"])


def test_earley_accepts_left_recursion_and_rejects_a_dangling_operator():
    rules = [("E", "E+T"), ("E", "T"), ("T", "T*F"), ("T", "F"), ("F", "x")]
    for words, expected in [("x+x*x", True), ("x", True), ("x+*x", False), ("x*x+", False), ("", False)]:
        t = Tracer.none()
        assert earley_parser.Parser(rules, t.text("input", words), t).parse() == expected
