"""Shunting-yard, recursive descent, backtracking regular expressions, the suffix automaton, subset construction and DFA minimisation, each checked against an independent reference."""

import ast
import io
import json
import re
from pathlib import Path

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.strings_fifth import checked_expression, random_dfa, random_nfa
from topics.strings import backtracking_regex, dfa_minimisation, recursive_descent_parsing, shunting_yard, subset_construction, suffix_automaton

seeds = st.integers(min_value=0, max_value=2**63)
CATALOG = Path(__file__).resolve().parents[3] / "catalog" / "strings"

# -- shunting-yard -------------------------------------------------------------------------

PYTHON_OPERATORS = {ast.Add: "+", ast.Sub: "-", ast.Mult: "*", ast.Pow: "^"}


def postfix_by_python(expression: str) -> str:
    """The postfix form read off Python's own parse tree, in which ** has the same precedence and grouping as ^."""

    def walk(node: ast.expr) -> str:
        if isinstance(node, ast.BinOp):
            return walk(node.left) + walk(node.right) + PYTHON_OPERATORS[type(node.op)]
        return str(node.value)

    return walk(ast.parse(expression.replace("^", "**"), mode="eval").body)


@given(seeds)
def test_shunting_yard_matches_pythons_parse_and_value(seed):
    expression = checked_expression(Prng(seed), "+-*^")
    t = Tracer.none()
    postfix = shunting_yard.to_postfix(t.text("expression", expression), t)
    assert postfix.to_string() == postfix_by_python(expression)
    assert shunting_yard.evaluate(postfix, t) == eval(expression.replace("^", "**"))


def test_shunting_yard_groups_minus_left_and_power_right():
    t = Tracer.none()
    assert shunting_yard.to_postfix(t.text("e", "8-3-2"), t).to_string() == "83-2-"
    assert shunting_yard.to_postfix(t.text("e", "2^3^2"), t).to_string() == "232^^"


# -- recursive descent ---------------------------------------------------------------------


def parse_traced(expression: str) -> tuple[int | None, list[dict]]:
    """The parser's value (None for a syntax error) and the events it recorded."""
    out = io.StringIO()
    t = Tracer(out)
    try:
        value = recursive_descent_parsing.Parser(t.text("input", expression), t).parse()
    except recursive_descent_parsing.ParseError:
        value = None
    return value, [json.loads(line) for line in out.getvalue().splitlines()]


def python_value(expression: str) -> int | None:
    """Python's value for the expression, or None if Python's grammar, cut down to ours, rejects it."""
    if re.search(r"[0-9]{2}", expression):
        return None  # a number of several digits
    try:
        tree = ast.parse(expression, mode="eval")
    except SyntaxError:
        return None
    for node in ast.walk(tree.body):
        if isinstance(node, ast.BinOp) and type(node.op) in (ast.Add, ast.Sub, ast.Mult):
            continue
        if isinstance(node, (ast.Add, ast.Sub, ast.Mult)) or (isinstance(node, ast.Constant) and type(node.value) is int):
            continue
        return None  # a sign in front, **, a call such as (1)(2), an empty tuple ()
    return eval(expression)


def bracketed(events: list[dict]) -> str:
    """The parse tree drawn from the recorded events, as label(child child ...)."""
    labels: dict[int, str] = {}
    children: dict[int, list[int]] = {}
    for e in events:
        if e["op"] == "nodes.add":
            labels[e["node"]] = e["label"]
        elif e["op"] == "nodes.children":
            children[e["node"]] = e["children"]

    def show(node: int) -> str:
        if node not in children:
            return labels[node]
        return labels[node] + "(" + " ".join(show(child) for child in children[node]) + ")"

    return show(0)


def leaves(events: list[dict]) -> str:
    """The labels of the parse tree's leaves, left to right."""
    labels = {e["node"]: e["label"] for e in events if e["op"] == "nodes.add"}
    children = {e["node"]: e["children"] for e in events if e["op"] == "nodes.children"}

    def walk(node: int) -> str:
        return "".join(walk(child) for child in children[node]) if node in children else labels[node]

    return walk(0)


@given(seeds)
def test_recursive_descent_agrees_with_python_on_valid_expressions(seed):
    expression = checked_expression(Prng(seed), "+-*")
    value, events = parse_traced(expression)
    assert value == eval(expression)
    assert leaves(events) == expression  # the leaves of a parse tree spell its input


@given(st.text(alphabet="12()+-*", max_size=10))
def test_recursive_descent_accepts_exactly_what_python_accepts(expression):
    assert parse_traced(expression)[0] == python_value(expression)


def test_recursive_descent_builds_the_tree_of_the_grammar():
    assert bracketed(parse_traced("1+2*3")[1]) == "expr(term(factor(1)) + term(factor(2) * factor(3)))"
    assert bracketed(parse_traced("(1)")[1]) == "expr(term(factor(( expr(term(factor(1))) ))))"


# -- backtracking regular expressions ------------------------------------------------------

patterns = st.lists(
    st.tuples(st.sampled_from("ab."), st.sampled_from(["", "*", "+", "?"])), min_size=1, max_size=5
).map(lambda pieces: "".join(atom + op for atom, op in pieces))


@given(patterns, st.text(alphabet="ab", max_size=8))
def test_backtracking_matches_exactly_when_python_re_fullmatches(pattern, text):
    t = Tracer.none()
    matcher = backtracking_regex.Matcher(t.text("regex", pattern), t.text("text", text), t)
    assert matcher.matches() == (re.fullmatch(pattern, text) is not None)


def test_backtracking_takes_exponentially_many_calls_on_the_pathological_pattern():
    calls = []
    for n in range(1, 8):
        t = Tracer.none()
        matcher = backtracking_regex.Matcher(t.text("regex", "a?" * n + "a" * n), t.text("text", "a" * n), t)
        assert matcher.matches()
        calls.append(matcher.calls)
    assert all(later >= 2 * earlier for earlier, later in zip(calls, calls[1:]))



# -- suffix automaton ----------------------------------------------------------------------


def build_automaton(text: str) -> suffix_automaton.SuffixAutomaton:
    t = Tracer.none()
    traced = t.text("text", text)
    automaton = suffix_automaton.SuffixAutomaton(traced, t)
    for i in range(len(text)):
        automaton.extend(text[i])
    return automaton


def accepts(automaton: suffix_automaton.SuffixAutomaton, word: str) -> bool:
    """Can the word be read from state 0 without falling off?"""
    node = automaton.nodes[0]
    for letter in word:
        node = node.child(letter)
        if node is None:
            return False
    return True


@given(st.text(alphabet="abc", max_size=14))
def test_suffix_automaton_reads_exactly_the_substrings(text):
    automaton = build_automaton(text)
    substrings = {""} | {text[i:j] for i in range(len(text)) for j in range(i, len(text) + 1)}
    assert automaton.count_distinct() == len(substrings) - 1  # the empty string is not counted
    for word in substrings:
        assert accepts(automaton, word)
    for length in range(1, 5):
        for k in range(3**length):
            word = "".join("abc"[(k // 3**d) % 3] for d in range(length))
            assert accepts(automaton, word) == (word in substrings)


@given(st.text(alphabet="ab", max_size=14))
def test_suffix_automaton_is_small_and_marks_exactly_the_suffix_states(text):
    automaton = build_automaton(text)
    assert len(automaton.nodes) <= max(len(text) + 1, 2 * len(text) - 1)
    # The final states are those that the suffixes of the text lead to.
    suffix_states = set()
    for i in range(len(text)):
        node = automaton.nodes[0]
        for letter in text[i:]:
            node = node.child(letter)
        suffix_states.add(node.id)
    on_links = set()
    p = automaton.last
    while p > 0:
        on_links.add(p)
        p = automaton.table.value(p, suffix_automaton.LINK)
    assert on_links == suffix_states


# -- subset construction -------------------------------------------------------------------


def nfa_accepts(nfa: dict, word: str) -> bool:
    """Simulate the NFA directly: the set of states it can be in, closed under ε-arrows by repeated sweeps."""

    def closed(states: set[int]) -> set[int]:
        while True:
            more = states | {v for u, v, letters in nfa["edges"] if u in states and letters == ""}
            if more == states:
                return states
            states = more

    current = closed({nfa["start"]})
    for letter in word:
        current = closed({v for u, v, letters in nfa["edges"] if u in current and letter in letters})
    return any(s in current for s in nfa["accept"])


def dfa_accepts(built: subset_construction.SubsetConstruction, word: str) -> bool:
    k = 0
    for letter in word:
        if letter in built.loops[k]:
            continue
        child = built.states[k].child(letter)
        if child is None:
            return False
        k = child.id
    return any(built.accepting[s] for s in built.sets[k])


@given(seeds)
def test_subset_construction_accepts_what_the_nfa_accepts(seed):
    nfa = random_nfa(Prng(seed))
    built = subset_construction.SubsetConstruction(nfa, Tracer.none())
    built.build()
    assert len({tuple(states) for states in built.sets}) == len(built.sets)  # each set becomes one state
    for length in range(6):
        for k in range(2**length):
            word = "".join("ab"[(k >> d) & 1] for d in range(length))
            assert dfa_accepts(built, word) == nfa_accepts(nfa, word)


def test_subset_construction_finds_the_five_states_of_the_dragon_book():
    nfa = json.loads((CATALOG / "subset-construction" / "inputs" / "abb.json").read_text())
    built = subset_construction.SubsetConstruction(nfa, Tracer.none())
    built.build()
    assert built.sets == [[0, 1, 2, 4, 7], [1, 2, 3, 4, 6, 7, 8], [1, 2, 4, 5, 6, 7], [1, 2, 4, 5, 6, 7, 9], [1, 2, 4, 5, 6, 7, 10]]


# -- DFA minimisation ----------------------------------------------------------------------


def words(alphabet: str, longest: int):
    for length in range(longest + 1):
        for k in range(len(alphabet) ** length):
            yield "".join(alphabet[(k // len(alphabet) ** d) % len(alphabet)] for d in range(length))


@given(seeds)
def test_minimisation_merges_exactly_the_states_no_word_tells_apart(seed):
    dfa = random_dfa(Prng(seed))
    minimiser = dfa_minimisation.Minimiser(dfa, Tracer.none())
    minimiser.find_reachable()
    count = minimiser.refine()
    alphabet = "".join(minimiser.alphabet)

    def accepts_from(state: int, word: str) -> bool:
        for letter in word:
            state = minimiser.delta[state][alphabet.index(letter)]
        return minimiser.accepting[state]

    # Reachable by brute force: every state some word of length below n leads to.
    n = len(minimiser.delta)
    reached = set()
    for word in words(alphabet, n - 1):
        state = 0
        for letter in word:
            state = minimiser.delta[state][alphabet.index(letter)]
        reached.add(state)
    assert minimiser.reachable == sorted(reached)
    # Two states are equivalent when no word of length up to n separates them.
    behaviour = {s: tuple(accepts_from(s, word) for word in words(alphabet, n)) for s in minimiser.reachable}
    assert count == len(set(behaviour.values()))
    for s in minimiser.reachable:
        for r in minimiser.reachable:
            same_block = minimiser.table.value(s, 0) == minimiser.table.value(r, 0)
            assert same_block == (behaviour[s] == behaviour[r])


def test_minimisation_of_the_dragon_book_dfa_merges_its_first_and_third_states():
    dfa = json.loads((CATALOG / "dfa-minimisation" / "inputs" / "abb.json").read_text())
    minimiser = dfa_minimisation.Minimiser(dfa, Tracer.none())
    minimiser.find_reachable()
    assert minimiser.refine() == 4
    assert [minimiser.table.value(s, 0) for s in range(5)] == [0, 1, 0, 2, 3]
