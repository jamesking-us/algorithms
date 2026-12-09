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
