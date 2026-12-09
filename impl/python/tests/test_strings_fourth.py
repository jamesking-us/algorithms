"""Boyer-Moore, run-length encoding, LZW, move-to-front, the Burrows-Wheeler transform and arithmetic coding,
each checked against an independent reference."""

import itertools
import math

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.strings import (
    arithmetic_coding,
    boyer_moore,
    burrows_wheeler_transform,
    lzw_compression,
    move_to_front,
    run_length_encoding,
)

# -- Boyer-Moore ---------------------------------------------------------------------------

texts = st.text(alphabet="ab", max_size=30) | st.text(alphabet="abc ", max_size=30)
patterns = st.text(alphabet="ab", min_size=1, max_size=7) | st.text(alphabet="abc ", min_size=1, max_size=5)


@given(texts, patterns)
def test_boyer_moore_finds_every_occurrence(text, pattern):
    t = Tracer.none()
    traced_text = t.text("text", text)
    traced_pattern = t.text("pattern", pattern)
    alphabet = boyer_moore.distinct_characters(traced_pattern)
    last = boyer_moore.bad_character_table(traced_pattern, alphabet, t)
    good = boyer_moore.good_suffix_table(traced_pattern, t)
    found = boyer_moore.find_all(traced_text, traced_pattern, alphabet, last, good, t)
    assert found == [i for i in range(len(text) - len(pattern) + 1) if text[i : i + len(pattern)] == pattern]


@given(patterns)
def test_good_suffix_shift_is_the_smallest_safe_one(pattern):
    """After a mismatch at j, the shift is the smallest s >= 1 at which the pattern agrees with
    every character it was seen to match, and does not put the same character under j again."""
    m = len(pattern)
    t = Tracer.none()
    good = boyer_moore.good_suffix_table(t.text("pattern", pattern), t)

    def consistent(j: int, s: int) -> bool:
        # The text holds pattern[j+1:] at j+1.. and something other than pattern[j] at j.
        for k in range(j + 1, m):
            if k - s >= 0 and pattern[k - s] != pattern[k]:
                return False
        return j - s < 0 or pattern[j - s] != pattern[j]

    for j in range(m):
        expected = next(s for s in range(1, m + 1) if consistent(j, s))
        assert good.value(boyer_moore.SHIFT, j) == expected
    # The entry for j = 0 is also the shift after a full match: the period of the pattern.
    period = next(s for s in range(1, m + 1) if pattern[s:] == pattern[: m - s])
    assert good.value(boyer_moore.SHIFT, 0) == period


@given(patterns)
def test_last_occurrence_table(pattern):
    t = Tracer.none()
    traced = t.text("pattern", pattern)
    alphabet = boyer_moore.distinct_characters(traced)
    last = boyer_moore.bad_character_table(traced, alphabet, t)
    for column, ch in enumerate(alphabet):
        assert last.value(0, column) == pattern.rfind(ch)
    assert last.value(0, len(alphabet)) == -1


# -- run-length encoding -------------------------------------------------------------------

run_texts = st.lists(st.tuples(st.sampled_from("ABW "), st.integers(1, 15)), max_size=6).map(
    lambda pairs: "".join(ch * n for ch, n in pairs)
)


@given(run_texts | st.text(alphabet="ABCD", max_size=20))
def test_run_length_encoding_matches_groupby_and_round_trips(text):
    t = Tracer.none()
    encoded = run_length_encoding.encode(t.text("input", text), t.text("encoded", ""))
    assert encoded == "".join(f"{len(list(group))}{ch}" for ch, group in itertools.groupby(text))
    assert run_length_encoding.decode(t.text("encoded", encoded), t.text("decoded", ""), t) == text


# -- move-to-front -------------------------------------------------------------------------

mtf_texts = st.text(alphabet="ab", min_size=1, max_size=20) | st.text(alphabet="abc$de", min_size=1, max_size=20)


def mtf_reference(text: str, alphabet: str) -> list[int]:
    symbols = list(alphabet)
    out = []
    for ch in text:
        index = symbols.index(ch)
        out.append(index)
        symbols.insert(0, symbols.pop(index))
    return out


@given(mtf_texts)
def test_move_to_front_matches_a_python_list_and_round_trips(text):
    t = Tracer.none()
    alphabet = "".join(sorted(set(text)))
    symbols = t.nodes("symbols", "list")
    output = t.text("output", "")
    head = move_to_front.encode(t.text("input", text), symbols, move_to_front.symbol_list(alphabet, symbols), output)
    assert [int(digit) for digit in output.to_string()] == mtf_reference(text, alphabet)
    assert head.peek() == ord(text[-1])  # the last character coded is at the front
    move_to_front.release(symbols, head)
    decoded = move_to_front.decode(output, symbols, move_to_front.symbol_list(alphabet, symbols), t.text("decoded", ""))
    assert decoded == text


# -- LZW -----------------------------------------------------------------------------------

lzw_texts = st.text(alphabet="AB", min_size=1, max_size=40) | st.text(alphabet="TOBERN", min_size=1, max_size=30)


def lzw_reference(text: str, alphabet: str) -> list[int]:
    """The textbook version with a hash map from phrase to code."""
    codes = {ch: k for k, ch in enumerate(alphabet)}
    out = []
    phrase = ""
    for ch in text:
        if phrase + ch in codes:
            phrase += ch
        else:
            out.append(codes[phrase])
            codes[phrase + ch] = len(codes)
            phrase = ch
    out.append(codes[phrase])
    return out


@given(lzw_texts)
def test_lzw_matches_a_hash_map_coder_and_round_trips(text):
    t = Tracer.none()
    alphabet = "".join(sorted(set(text)))
    dictionary = lzw_compression.Dictionary(alphabet, t)
    output = t.list("output")
    codes = lzw_compression.compress(t.text("input", text), dictionary, output)
    assert codes == lzw_reference(text, alphabet)
    assert dictionary.size() == len(alphabet) + len(codes) - 1
    decoded = lzw_compression.decompress(output, dictionary, len(alphabet), t.text("decoded", ""), t)
    assert decoded == text


# -- Burrows-Wheeler transform -------------------------------------------------------------

bwt_texts = st.text(alphabet="ab", min_size=1, max_size=12) | st.text(alphabet="abcnps", min_size=1, max_size=12)


@given(bwt_texts)
def test_burrows_wheeler_transform_and_its_inverse(text):
    t = Tracer.none()
    traced = t.text("text", text + burrows_wheeler_transform.SENTINEL)
    order = burrows_wheeler_transform.sort_rotations(traced, t)
    last = burrows_wheeler_transform.transform(traced, order, t)
    s = text + "$"
    rotations = sorted(s[i:] + s[:i] for i in range(len(s)))
    assert last.to_string() == "".join(rotation[-1] for rotation in rotations)
    lf = burrows_wheeler_transform.lf_mapping(last, t)
    # LF turns row j's rotation one step right.
    for j, rotation in enumerate(rotations):
        assert rotations[lf.value(0, j)] == rotation[-1] + rotation[:-1]
    assert burrows_wheeler_transform.inverse(last, lf, t) == text


# -- arithmetic coding ---------------------------------------------------------------------


@st.composite
def models_and_messages(draw):
    symbols = draw(st.sampled_from(["A!", "AB!", "ABC!", "ABCD!"]))
    counts = draw(st.lists(st.integers(1, 5), min_size=len(symbols), max_size=len(symbols)))
    body = draw(st.text(alphabet=symbols[:-1], max_size=20))
    return symbols, counts, body + symbols[-1]


def reference_encode(symbols: str, counts: list[int], message: str) -> str:
    """The same 32-bit-free integer coder, written plainly with a half-open interval [low, low + width)."""
    total = sum(counts)
    starts = [sum(counts[:k]) for k in range(len(counts) + 1)]
    low, width, pending, out = 0, 256, 0, []
    for ch in message:
        k = symbols.index(ch)
        low, width = low + width * starts[k] // total, width * starts[k + 1] // total - width * starts[k] // total
        while True:
            if low + width <= 128:
                out.append("0" + "1" * pending)
            elif low >= 128:
                out.append("1" + "0" * pending)
                low -= 128
            elif low >= 64 and low + width <= 192:
                out.append("")
                pending += 1
                low -= 64
                low, width = 2 * low, 2 * width
                continue
            else:
                break
            pending = 0
            low, width = 2 * low, 2 * width
    pending += 1
    out.append(("0" + "1" * pending) if low < 64 else ("1" + "0" * pending))
    return "".join(out)


@given(models_and_messages())
def test_arithmetic_coding_matches_a_plain_coder_and_round_trips(case):
    symbols, counts, message = case
    t = Tracer.none()
    model = arithmetic_coding.build_model(symbols, counts, t)
    interval = arithmetic_coding.Interval(symbols, model, t)
    bits = arithmetic_coding.encode(t.text("message", message), interval, t.text("bits", ""), t)
    assert bits == reference_encode(symbols, counts, message)
    # Close to the information content: rounding to 8-bit code values costs at most a little per symbol.
    total = sum(counts)
    information = sum(-math.log2(counts[symbols.index(ch)] / total) for ch in message)
    assert len(bits) <= information + 0.25 * len(message) + 3
    interval.reset()
    assert arithmetic_coding.decode(t.text("bits", bits), interval, t.text("decoded", ""), t) == message
