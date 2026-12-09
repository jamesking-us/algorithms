"""Dynamic programming topics checked against independent reference implementations."""

from functools import lru_cache

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.dynamic_programming import longest_common_subsequence as lcs


def is_subsequence(needle: str, haystack: str) -> bool:
    remaining = iter(haystack)
    return all(ch in remaining for ch in needle)


def reference_lcs_length(a: str, b: str) -> int:
    """Top-down recursion on suffixes, the mirror image of the table on prefixes."""

    @lru_cache(maxsize=None)
    def best(i: int, j: int) -> int:
        if i == len(a) or j == len(b):
            return 0
        if a[i] == b[j]:
            return 1 + best(i + 1, j + 1)
        return max(best(i + 1, j), best(i, j + 1))

    return best(0, 0)


@given(a=st.text("ABCD", max_size=12), b=st.text("ABCD", max_size=12))
def test_longest_common_subsequence(a, b):
    answer = lcs.longest_common_subsequence(a, b, Tracer.none())
    assert is_subsequence(answer, a) and is_subsequence(answer, b)
    assert len(answer) == reference_lcs_length(a, b)
