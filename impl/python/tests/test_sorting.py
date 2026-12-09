"""Every sorting topic must agree with Python's built-in sort on arbitrary input."""

import pytest
from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.sorting import (
    bubble_sort,
    counting_sort,
    heapsort,
    insertion_sort,
    merge_sort,
    quicksort,
    radix_sort,
    selection_sort,
    shellsort,
    three_way_quicksort,
)

# Comparison sorts: any integers.
SORTS = {
    "quicksort": quicksort.quicksort,
    "bubble-sort": lambda a, t: bubble_sort.bubble_sort(a),
    "selection-sort": lambda a, t: selection_sort.selection_sort(a),
    "insertion-sort": lambda a, t: insertion_sort.insertion_sort(a),
    "merge-sort": merge_sort.merge_sort,
    "heapsort": heapsort.heapsort,
    "shellsort": shellsort.shellsort,
    "three-way-quicksort": three_way_quicksort.three_way_quicksort,
}

# Sorts that use the values as array indices or digits: non-negative integers only.
KEY_SORTS = {
    "counting-sort": (counting_sort.counting_sort, 40),
    "radix-sort": (radix_sort.radix_sort, 99_999),
}


@pytest.mark.parametrize("name", SORTS)
@given(values=st.lists(st.integers(-1000, 1000), max_size=60))
def test_sorts_like_builtin(name, values):
    t = Tracer.none()
    a = t.array("a", values)
    SORTS[name](a, t)
    assert a.to_list() == sorted(values)


@pytest.mark.parametrize("name", KEY_SORTS)
@given(data=st.data())
def test_key_sorts_like_builtin(name, data):
    sort, limit = KEY_SORTS[name]
    values = data.draw(st.lists(st.integers(0, limit), max_size=60))
    t = Tracer.none()
    a = t.array("a", values)
    sort(a, t, max(values, default=0))
    assert a.to_list() == sorted(values)
