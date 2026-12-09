"""String topics checked against the standard library."""

import re

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.strings import naive_pattern_matching

texts = st.text(alphabet="AB C", max_size=40)
patterns = st.text(alphabet="AB C", min_size=1, max_size=5)


def occurrences(text: str, pattern: str) -> list[int]:
    """Every position at which the pattern occurs, overlapping ones included."""
    return [match.start() for match in re.finditer(f"(?={re.escape(pattern)})", text)]


@given(texts, patterns)
def test_naive_pattern_matching_finds_every_occurrence(text, pattern):
    t = Tracer.none()
    found = naive_pattern_matching.find_all(t.text("text", text), t.text("pattern", pattern), t)
    assert found == occurrences(text, pattern)


# -- searching with preprocessing ----------------------------------------------------------

from topics.strings import boyer_moore_horspool, knuth_morris_pratt, rabin_karp  # noqa: E402


@given(texts, patterns)
def test_knuth_morris_pratt_finds_every_occurrence(text, pattern):
    t = Tracer.none()
    traced_pattern = t.text("pattern", pattern)
    failure = knuth_morris_pratt.failure_function(traced_pattern, t)
    found = knuth_morris_pratt.find_all(t.text("text", text), traced_pattern, failure, t)
    assert found == occurrences(text, pattern)


@given(patterns)
def test_failure_function_is_the_longest_border_of_every_prefix(pattern):
    t = Tracer.none()
    failure = knuth_morris_pratt.failure_function(t.text("pattern", pattern), t)
    for k in range(len(pattern)):
        prefix = pattern[: k + 1]
        borders = [length for length in range(len(prefix)) if prefix[:length] == prefix[len(prefix) - length :]]
        assert failure.value(0, k) == max(borders)


@given(texts, patterns)
def test_rabin_karp_finds_every_occurrence(text, pattern):
    t = Tracer.none()
    found = rabin_karp.find_all(t.text("text", text), t.text("pattern", pattern), t)
    assert found == occurrences(text, pattern)


@given(st.text(alphabet="AB C", max_size=12), st.integers(min_value=1, max_value=4))
def test_rolling_the_hash_equals_hashing_the_window(text, m):
    """Sliding the window one place and rolling gives the hash computed from scratch."""
    t = Tracer.none()
    high = pow(rabin_karp.BASE, m - 1, rabin_karp.MODULUS)
    for start in range(len(text) - m):
        window = rabin_karp.hash_of(t.text("window", text[start : start + m]), m)
        rolled = (window + rabin_karp.MODULUS - ord(text[start]) * high % rabin_karp.MODULUS) % rabin_karp.MODULUS
        rolled = (rolled * rabin_karp.BASE + ord(text[start + m])) % rabin_karp.MODULUS
        assert rolled == rabin_karp.hash_of(t.text("next", text[start + 1 : start + 1 + m]), m)


@given(texts, patterns)
def test_boyer_moore_horspool_finds_every_occurrence(text, pattern):
    t = Tracer.none()
    traced_pattern = t.text("pattern", pattern)
    alphabet = boyer_moore_horspool.distinct_characters(traced_pattern)
    shift = boyer_moore_horspool.shift_table(traced_pattern, alphabet, t)
    found = boyer_moore_horspool.find_all(t.text("text", text), traced_pattern, alphabet, shift, t)
    assert found == occurrences(text, pattern)


# -- Z array, palindromes, compression -----------------------------------------------------

from topics.strings import lz77_compression, manacher, z_algorithm  # noqa: E402

strings = st.text(alphabet="ABC", max_size=30)


@given(strings)
def test_z_array_is_the_longest_common_prefix_with_every_suffix(s):
    t = Tracer.none()
    z = z_algorithm.z_array(t.text("string", s), t)
    for i in range(1, len(s)):
        length = 0
        while i + length < len(s) and s[length] == s[i + length]:
            length += 1
        assert z.value(0, i) == length


@given(texts, patterns)
def test_z_algorithm_finds_every_occurrence(text, pattern):
    assert z_algorithm.find_all(text, pattern, Tracer.none()) == occurrences(text, pattern)


@given(strings)
def test_manacher_finds_the_first_longest_palindrome(s):
    substrings = [s[i:j] for i in range(len(s)) for j in range(i + 1, len(s) + 1)]
    palindromes = [sub for sub in substrings if sub == sub[::-1]]
    longest = max(palindromes, key=len, default="")  # max keeps the first of equals
    assert manacher.longest_palindrome(s, Tracer.none()) == longest


@given(st.text(alphabet="ABC", max_size=40))
def test_lz77_round_trip_and_every_match_is_the_longest_in_the_window(s):
    t = Tracer.none()
    output = t.text("output", "")
    tokens = lz77_compression.compress(t.text("input", s), output)
    assert output.to_string() == "".join(lz77_compression.written(token) for token in tokens)
    assert lz77_compression.decompress(tokens, output, t.text("decoded", "")) == s

    position = 0
    for offset, length, literal in tokens:
        # No start in the window gives a longer match, and no nearer start gives one as long.
        rest = s[position : len(s) - 1]
        lengths = {}
        for back in range(1, min(lz77_compression.WINDOW, position) + 1):
            matched = 0
            while matched < len(rest) and s[position - back + matched] == rest[matched]:
                matched += 1
            lengths[back] = matched
        assert length == max(lengths.values(), default=0)
        if length > 0:
            assert lengths[offset] == length
            assert all(lengths[back] < length for back in range(1, offset))
        else:
            assert offset == 0
        assert literal == s[position + length]
        position += length + 1
    assert position == len(s)
