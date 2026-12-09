"""Monotonic stack and queue, gap buffer, piece table, bitset, unrolled linked list and CSR sparse
matrix, each checked against a brute-force answer or a plain Python model."""

from hypothesis import example, given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.linear.bitset import WORD, Bitsets
from topics.linear.gap_buffer import GapBuffer
from topics.linear.monotonic_queue import sliding_maximum
from topics.linear.monotonic_stack import largest_rectangle, next_greater
from topics.linear.piece_table import PieceTable
from topics.linear.sparse_matrix import CsrMatrix
from topics.linear.unrolled_linked_list import UnrolledLinkedList

small_values = st.lists(st.integers(0, 9), min_size=1, max_size=20)
letters = st.text(alphabet="abcxyz_", min_size=1, max_size=5)


# -- monotonic stack -------------------------------------------------------------------


@given(small_values)
@example([9, 8, 6, 5, 4, 3, 2, 10, 7, 1])
def test_next_greater_matches_a_scan_to_the_right(values):
    t = Tracer.none()
    array = t.array("values", values)
    answer = t.array("next greater", [-1] * len(values))
    next_greater(array, answer, t.stack("stack"))
    expected = [next((v for v in values[i + 1 :] if v > values[i]), -1) for i in range(len(values))]
    assert answer.to_list() == expected


@given(small_values)
@example([2, 1, 5, 6, 2, 3, 4, 1, 3])
@example([3, 3, 3])
def test_largest_rectangle_matches_every_pair_of_ends(values):
    t = Tracer.none()
    best = largest_rectangle(t.array("heights", values), t.stack("stack"), t)
    expected = max(min(values[lo : hi + 1]) * (hi - lo + 1) for lo in range(len(values)) for hi in range(lo, len(values)))
    assert best == expected


# -- monotonic queue -------------------------------------------------------------------


@given(small_values, st.integers(1, 20))
@example([5, 5, 3, 5, 5, 2, 2, 2, 6], 3)
def test_sliding_maximum_matches_max_of_each_window(values, k):
    k = min(k, len(values))
    t = Tracer.none()
    maximum = t.array("maximum", [0] * (len(values) - k + 1))
    sliding_maximum(t.array("values", values), k, t.array("deque", [0] * len(values)), maximum)
    assert maximum.to_list() == [max(values[s : s + k]) for s in range(len(values) - k + 1)]


# -- gap buffer ------------------------------------------------------------------------

edits = st.lists(
    st.one_of(
        st.tuples(st.just("insert"), letters),
        st.tuples(st.just("backspace"), st.integers(0, 4)),
        st.tuples(st.just("move"), st.integers(0, 15)),
    ),
    max_size=12,
)


@given(st.text(alphabet="abc_", max_size=6), st.integers(0, 4), edits)
def test_gap_buffer_matches_a_string_and_cursor(text, spare, operations):
    buffer = GapBuffer(Tracer.none(), max(1, len(text) + spare), text)
    model, cursor = text, len(text)
    for name, arg in operations:
        if name == "insert":
            for ch in arg:
                buffer.insert(ch)
            model, cursor = model[:cursor] + arg + model[cursor:], cursor + len(arg)
        elif name == "backspace":
            for _ in range(arg):
                buffer.backspace()
            gone = min(arg, cursor)
            model, cursor = model[: cursor - gone] + model[cursor:], cursor - gone
        else:
            buffer.move_to(min(arg, buffer.length()))
            cursor = min(arg, len(model))
        assert buffer.to_string() == model
        assert buffer.gap_start == cursor
        assert buffer.length() == len(model)


# -- piece table -----------------------------------------------------------------------


@st.composite
def piece_edits(draw):
    text = draw(st.text(alphabet="abcdef_", max_size=10))
    length = len(text)
    operations = []
    for _ in range(draw(st.integers(0, 8))):
        if length > 0 and draw(st.booleans()):
            position = draw(st.integers(0, length - 1))
            count = draw(st.integers(0, length - position))
            operations.append(("delete", position, count))
            length -= count
        else:
            word = draw(letters)
            operations.append(("insert", draw(st.integers(0, length)), word))
            length += len(word)
    return text, operations


@given(piece_edits())
@example(("one_two_three", [("insert", 4, "and_"), ("delete", 2, 8)]))
def test_piece_table_matches_string_edits(case):
    text, operations = case
    table = PieceTable(Tracer.none(), text)
    model = text
    for name, position, arg in operations:
        if name == "insert":
            table.insert(position, arg)
            model = model[:position] + arg + model[position:]
        else:
            table.delete(position, arg)
            model = model[:position] + model[position + arg :]
        assert table.to_string() == model
    # The original is never changed, and the add buffer holds exactly what was inserted.
    assert table.buffers[0].to_string() == text
    assert table.buffers[1].to_string() == "".join(arg for name, _, arg in operations if name == "insert")
    # No piece is empty.
    node = table.head
    while node is not None:
        assert node.peek() > 0
        node = node.next


# -- bitset ----------------------------------------------------------------------------


@st.composite
def bitset_cases(draw):
    universe = draw(st.integers(1, 30))
    element = st.integers(0, universe - 1)
    a = draw(st.lists(element, max_size=10))
    b = draw(st.lists(element, max_size=10))
    operations = draw(st.lists(st.one_of(
        st.tuples(st.sampled_from(["add", "remove", "contains"]), st.integers(0, 2), element),
        st.tuples(st.just("count"), st.integers(0, 2)),
        st.tuples(st.sampled_from(["union", "intersection", "difference"])),
    ), max_size=15))
    return universe, a, b, operations


@given(bitset_cases())
def test_bitset_matches_python_sets(case):
    universe, a, b, operations = case
    sets = Bitsets(Tracer.none(), universe, a, b)
    model = [set(a), set(b), set()]
    for name, *args in operations:
        if name == "add":
            sets.add(args[0], args[1])
            model[args[0]].add(args[1])
        elif name == "remove":
            sets.remove(args[0], args[1])
            model[args[0]].discard(args[1])
        elif name == "contains":
            assert sets.contains(args[0], args[1]) == (args[1] in model[args[0]])
        elif name == "count":
            assert sets.count(args[0]) == len(model[args[0]])
        else:
            sets.combine(name)
            model[2] = {"union": model[0] | model[1], "intersection": model[0] & model[1],
                        "difference": model[0] - model[1]}[name]
        for s in range(3):
            assert sets.members(s) == sorted(model[s])
            # Every word fits in WORD bits, and each bit shown agrees with the word.
            for w in range(sets.words):
                row = s * sets.words + w
                word = sets.table.value(row, WORD)
                assert 0 <= word < 1 << WORD
                for bit in range(WORD):
                    assert sets.table.value(row, WORD - 1 - bit) == (word >> bit) & 1


# -- unrolled linked list --------------------------------------------------------------

list_operations = st.lists(
    st.one_of(
        st.tuples(st.just("insert"), st.integers(0, 40), st.integers(0, 99)),
        st.tuples(st.sampled_from(["remove", "get"]), st.integers(0, 40)),
    ),
    max_size=40,
)


@given(st.integers(2, 6), list_operations)
def test_unrolled_linked_list_matches_a_python_list(capacity, operations):
    items = UnrolledLinkedList(Tracer.none(), capacity)
    model: list[int] = []
    for name, *args in operations:
        if name == "insert":
            index = min(args[0], len(model))
            items.insert(index, args[1])
            model.insert(index, args[1])
        elif args[0] < len(model):
            if name == "remove":
                assert items.remove(args[0]) == model.pop(args[0])
            else:
                assert items.get(args[0]) == model[args[0]]
        assert items.to_list() == model
        assert items.size == len(model)
        # Every node holds at most `capacity` values, and every node but the last at least half that.
        node = items.head
        while node is not None:
            # The count drawn in the node matches the array it holds.
            assert node.peek() == len(items.values[node.id])
            assert 1 <= node.peek() <= capacity
            if node.next is not None:
                assert node.peek() >= capacity // 2
            node = node.next


# -- sparse matrix ---------------------------------------------------------------------


@st.composite
def matrices(draw):
    rows = draw(st.integers(1, 6))
    cols = draw(st.integers(1, 6))
    cells = draw(st.lists(st.integers(0, rows * cols - 1), unique=True, max_size=rows * cols))
    triples = [[cell // cols, cell % cols, draw(st.integers(-9, 9).filter(lambda v: v != 0))] for cell in cells]
    vector = draw(st.lists(st.integers(-9, 9), min_size=cols, max_size=cols))
    return rows, cols, triples, vector


@given(matrices())
def test_csr_matches_the_dense_matrix(case):
    rows, cols, triples, vector = case
    t = Tracer.none()
    dense = [[0] * cols for _ in range(rows)]
    for r, c, v in triples:
        dense[r][c] = v
    matrix = t.grid("matrix", {"values": [[None] * cols for _ in range(rows)]})
    csr = CsrMatrix(t, rows, triples, matrix)
    row_start = csr.row_start.to_list()
    assert row_start[0] == 0 and row_start[rows] == len(triples)
    for r in range(rows):
        # Each row's entries, in the order its triples came, and nothing else.
        assert csr.row(r) == [(c, v) for rr, c, v in triples if rr == r]
    x = t.array("x", vector)
    y = t.array("y", [0] * rows)
    csr.multiply(x, y)
    assert y.to_list() == [sum(dense[r][c] * vector[c] for c in range(cols)) for r in range(rows)]
