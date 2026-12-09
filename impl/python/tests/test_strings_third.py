"""Aho-Corasick, suffix arrays, regular expressions, the fast transform and RSA, each checked against an independent reference."""

import cmath
import math
import re

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.mathematics import fast_fourier_transform as fft
from topics.mathematics import rsa
from topics.strings import aho_corasick, suffix_array, thompson_nfa

# -- Aho-Corasick --------------------------------------------------------------------------

pattern_sets = st.lists(st.text(alphabet="abc", min_size=1, max_size=4), min_size=1, max_size=6, unique=True)


@given(pattern_sets, st.text(alphabet="abc", max_size=30))
def test_aho_corasick_finds_every_occurrence_of_every_pattern(patterns, text):
    t = Tracer.none()
    found = aho_corasick.Automaton(patterns, t).find_all(t.text("text", text))
    brute_force = [
        (start, index)
        for index, pattern in enumerate(patterns)
        for start in range(len(text) - len(pattern) + 1)
        if text[start : start + len(pattern)] == pattern
    ]
    assert sorted(found) == sorted(brute_force)
    assert len(found) == len(set(found))  # nothing is reported twice


@given(pattern_sets)
def test_failure_link_is_the_longest_proper_suffix_in_the_trie(patterns):
    automaton = aho_corasick.Automaton(patterns, Tracer.none())
    prefixes = {pattern[:length] for pattern in patterns for length in range(len(pattern) + 1)}
    assert set(automaton.spelled) == prefixes
    for node_id, spelled in enumerate(automaton.spelled):
        if spelled == "":
            continue
        longest = max((spelled[k:] for k in range(1, len(spelled) + 1) if spelled[k:] in prefixes), key=len)
        assert automaton.spelled[automaton.fail[node_id].id] == longest


# -- suffix array --------------------------------------------------------------------------

suffix_texts = st.text(alphabet="ab", min_size=1, max_size=24) | st.text(alphabet="abc$ ", min_size=1, max_size=24)


def common_prefix(a: str, b: str) -> int:
    length = 0
    while length < min(len(a), len(b)) and a[length] == b[length]:
        length += 1
    return length


@given(suffix_texts)
def test_suffix_array_lists_the_suffixes_in_sorted_order(text):
    t = Tracer.none()
    keys, order = suffix_array.suffix_array(t.text("text", text), t)
    n = len(text)
    sa = [order.value(suffix_array.SA, j) for j in range(n)]
    assert sa == sorted(range(n), key=lambda i: text[i:])
    assert [keys.value(suffix_array.RANK, sa[j]) for j in range(n)] == list(range(n))  # rank is the inverse


@given(suffix_texts)
def test_lcp_array_is_the_common_prefix_of_neighbours(text):
    t = Tracer.none()
    traced = t.text("text", text)
    keys, order = suffix_array.suffix_array(traced, t)
    suffix_array.lcp_array(traced, keys, order)
    suffixes = sorted(text[i:] for i in range(len(text)))
    direct = [0] + [common_prefix(suffixes[j - 1], suffixes[j]) for j in range(1, len(text))]
    assert [order.value(suffix_array.LCP, j) for j in range(len(text))] == direct
    repeat = suffix_array.longest_repeat(traced, order, t)
    assert len(repeat) == max(direct)
    assert repeat == "" or text.find(repeat, text.find(repeat) + 1) >= 0  # it does occur twice


@given(suffix_texts, st.text(alphabet="abc$ ", min_size=1, max_size=5))
def test_suffix_array_search_finds_every_occurrence(text, pattern):
    t = Tracer.none()
    traced = t.text("text", text)
    keys, order = suffix_array.suffix_array(traced, t)
    suffix_array.lcp_array(traced, keys, order)
    found = suffix_array.find_all(traced, t.text("pattern", pattern), order, t)
    expected = []
    position = text.find(pattern)
    while position >= 0:
        expected.append(position)
        position = text.find(pattern, position + 1)
    assert found == expected


# -- regular expressions -------------------------------------------------------------------

# The topic's own grammar: characters, grouping, alternation and one repetition operator per atom.
atoms = st.sampled_from("abc")
regexes = st.recursive(
    atoms,
    lambda inner: st.one_of(
        st.tuples(inner, st.sampled_from("*+?")).map(lambda pair: pair[0] + pair[1] if len(pair[0]) == 1 else f"({pair[0]}){pair[1]}"),
        st.lists(inner, min_size=2, max_size=3).map(lambda parts: "(" + "".join(parts) + ")"),
        st.lists(inner, min_size=2, max_size=3).map(lambda parts: "(" + "|".join(parts) + ")"),
    ),
    max_leaves=8,
)


@given(regexes, st.text(alphabet="abc", max_size=8))
def test_thompson_nfa_agrees_with_the_standard_library_on_whole_text_matches(regex, text):
    """`matches` asks whether the expression matches the whole text, as `re.fullmatch` does."""
    t = Tracer.none()
    nfa = thompson_nfa.Nfa(t.text("regex", regex), t)
    assert nfa.matches(t.text("text", text), t) == (re.fullmatch(regex, text) is not None)


@given(regexes)
def test_thompson_nfa_has_one_state_per_character_and_operator(regex):
    t = Tracer.none()
    nfa = thompson_nfa.Nfa(t.text("regex", regex), t)
    assert len(nfa.label) == sum(1 for ch in regex if ch not in "()") + 1
    assert all(nfa.out[s] >= 0 for s in range(len(nfa.label)) if s != nfa.accept)  # no arrow is left loose


def test_thompson_nfa_examples():
    cases = [("a(b|c)*d", "abcbd", True), ("a(b|c)*d", "abcad", False), ("(a|b)*abb", "ababb", True),
             ("a?a?a?aaa", "aaa", True), ("b(an)+a", "banana", True), ("b(an)+a", "ba", False), ("a*", "", True),
             ("ab|cd", "cd", True), ("a|b|c", "c", True), ("(a*)*b", "aab", True)]
    for regex, text, expected in cases:
        t = Tracer.none()
        assert thompson_nfa.Nfa(t.text("regex", regex), t).matches(t.text("text", text), t) == expected


# -- fast Fourier transform ----------------------------------------------------------------

coefficient_lists = st.lists(st.integers(-100, 100), min_size=1, max_size=12)
power_of_two_lists = st.integers(0, 5).flatmap(lambda k: st.lists(st.integers(-100, 100), min_size=1 << k, max_size=1 << k))


def schoolbook(a: list[int], b: list[int]) -> list[int]:
    product = [0] * (len(a) + len(b) - 1)
    for i, x in enumerate(a):
        for j, y in enumerate(b):
            product[i + j] += x * y
    return product


@given(power_of_two_lists)
def test_transform_gives_the_values_at_the_roots_of_one(given_values):
    t = Tracer.none()
    n = len(given_values)
    values = fft.coefficients("a", given_values, n, t)
    fft.transform(values, False, t)
    for k in range(n):
        root = cmath.exp(2j * cmath.pi * k / n)
        expected = sum(c * root**j for j, c in enumerate(given_values))
        assert abs(complex(values.re[k], values.im[k]) - expected) < 1e-9 * (1 + sum(map(abs, given_values)))


@given(power_of_two_lists)
def test_inverse_transform_undoes_transform(given_values):
    t = Tracer.none()
    values = fft.coefficients("a", given_values, len(given_values), t)
    fft.transform(values, False, t)
    fft.transform(values, True, t)
    assert all(abs(values.re[k] - c) < 1e-9 * (1 + abs(c)) for k, c in enumerate(given_values))
    assert all(abs(y) < 1e-9 * (1 + sum(map(abs, given_values))) for y in values.im)


@given(coefficient_lists, coefficient_lists)
def test_multiply_agrees_with_schoolbook_multiplication(a, b):
    assert fft.multiply(a, b, Tracer.none()).to_list() == schoolbook(a, b)


@given(st.integers(0, 2**31 - 1), st.integers(0, 2**31 - 1))
def test_multiply_numbers_is_multiplication(x, y):
    assert fft.multiply_numbers(x, y, Tracer.none()) == x * y


def test_fast_fourier_transform_examples():
    t = Tracer.none()
    assert fft.multiply([1, 2, 3], [4, 5], t).to_list() == [4, 13, 22, 15]
    assert fft.multiply([1, 3, 3, 1], [1, 3, 3, 1], t).to_list() == [1, 6, 15, 20, 15, 6, 1]
    assert fft.multiply_numbers(31415926, 27182818, t) == 853973398759468
    delta = fft.coefficients("a", [1, 0, 0, 0, 0, 0, 0, 0], 8, t)
    fft.transform(delta, False, t)
    assert delta.re == [1.0] * 8 and delta.im == [0.0] * 8


# -- RSA -----------------------------------------------------------------------------------


def is_prime(n: int) -> bool:
    return n > 1 and all(n % k for k in range(2, int(n**0.5) + 1))


odd_primes = st.sampled_from([n for n in range(3, 46000) if is_prime(n)])


@st.composite
def keys(draw):
    """Two different odd primes with a product below 2^31, and a public exponent below φ."""
    p = draw(odd_primes)
    q = draw(odd_primes.filter(lambda q: q != p))
    phi = (p - 1) * (q - 1)
    return p, q, draw(st.integers(1, phi // 2 - 1).map(lambda k: 2 * k + 1))  # odd, from 3 to phi - 1


@given(keys())
def test_rsa_key_has_exponents_that_are_inverses_modulo_phi(key):
    p, q, e = key
    t = Tracer.none()
    _, n, chosen, d = rsa.make_key(p, q, e, t)
    phi = (p - 1) * (q - 1)
    assert n == p * q
    assert chosen >= e and chosen % 2 == 1
    assert math.gcd(chosen, phi) == 1
    assert all(math.gcd(skipped, phi) != 1 for skipped in range(e, chosen, 2))  # no smaller odd e would do
    assert 0 <= d < phi and d == pow(chosen, -1, phi)


@given(keys(), st.data())
def test_rsa_decrypting_undoes_encrypting(key, data):
    p, q, e = key
    t = Tracer.none()
    _, n, e, d = rsa.make_key(p, q, e, t)
    message = data.draw(st.integers(0, n - 1))
    cipher = rsa.power_mod(message, e, n, "e", t)
    assert cipher == pow(message, e, n)
    assert rsa.power_mod(cipher, d, n, "d", t) == message


@given(st.integers(0, 2**31 - 1), st.integers(0, 2**31 - 1), st.integers(1, 2**31 - 1))
def test_rsa_power_mod_agrees_with_pow(base, exponent, modulus):
    assert rsa.power_mod(base, exponent, modulus, "e", Tracer.none()) == pow(base, exponent, modulus)


def test_rsa_examples():
    t = Tracer.none()
    _, n, e, d = rsa.make_key(61, 53, 17, t)
    assert (n, e, d) == (3233, 17, 2753)
    assert rsa.power_mod(65, e, n, "e", t) == 2790
    assert rsa.make_key(31, 41, 3, t)[2:] == (7, 343)
