"""Every sorting topic must agree with Python's built-in sort on arbitrary input."""

import pytest
from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.sorting import quicksort

SORTS = {
    "quicksort": quicksort.quicksort,
}


@pytest.mark.parametrize("name", SORTS)
@given(values=st.lists(st.integers(-1000, 1000), max_size=60))
def test_sorts_like_builtin(name, values):
    t = Tracer.none()
    a = t.array("a", values)
    SORTS[name](a, t)
    assert a.to_list() == sorted(values)
