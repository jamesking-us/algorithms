"""More tree topics: sparse table, Cartesian tree, order statistic tree, ternary search tree,
lazy and persistent segment trees, and binary lifting, each checked against a plain model."""

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer

small_values = st.lists(st.integers(-50, 50), min_size=1, max_size=30)


def ranges(n: int):
    """Every (lo, hi) range of a list of length n, or a sample when there are many."""
    pairs = [(lo, hi) for lo in range(n) for hi in range(lo, n)]
    return pairs if len(pairs) <= 120 else pairs[:: len(pairs) // 120 + 1]


# -- sparse table ----------------------------------------------------------------------

from topics.trees.sparse_table import SparseTable  # noqa: E402


@given(small_values)
def test_sparse_table_answers_every_range_minimum(values):
    table = SparseTable(Tracer.none(), values)
    for lo, hi in ranges(len(values)):
        assert table.range_min(lo, hi) == min(values[lo : hi + 1])


@given(st.integers(1, 70))
def test_sparse_table_log_is_the_largest_power_of_two_that_fits(n):
    table = SparseTable(Tracer.none(), list(range(n)))
    for m in range(1, n + 1):
        k = table.log.peek(m)
        assert 1 << k <= m < 1 << (k + 1)
    assert table.levels == n.bit_length()


# -- Cartesian tree --------------------------------------------------------------------

from topics.trees.cartesian_tree import CartesianTree  # noqa: E402


def cartesian_shape(values, lo, hi):
    """The tree built by definition: the leftmost minimum at the root, the parts beside it below. As (position, left, right)."""
    if lo > hi:
        return None
    root = min(range(lo, hi + 1), key=lambda i: (values[i], i))
    return (root, cartesian_shape(values, lo, root - 1), cartesian_shape(values, root + 1, hi))


def shape_of(node):
    if node is None:
        return None
    return (node.id, shape_of(node.left), shape_of(node.right))


@given(st.lists(st.integers(0, 20), min_size=1, max_size=30))
def test_cartesian_tree_matches_the_recursive_definition(values):
    tree = CartesianTree(Tracer.none(), values)
    assert tree.in_order() == values
    assert shape_of(tree.root) == cartesian_shape(values, 0, len(values) - 1)
    for lo, hi in ranges(len(values)):
        assert tree.range_min(lo, hi) == min(values[lo : hi + 1])


@given(st.integers(1, 30))
def test_cartesian_tree_of_rising_values_is_a_right_spine(n):
    tree = CartesianTree(Tracer.none(), list(range(n)))
    node, depth = tree.root, 0
    while node is not None:
        assert node.left is None and node.id == depth
        node, depth = node.right, depth + 1
    assert depth == n


# -- order statistic tree --------------------------------------------------------------

from topics.trees.order_statistic_tree import OrderStatisticTree  # noqa: E402


def sizes_are_right(tree, node) -> int:
    """Check every stored size against a count; return the subtree's size."""
    if node is None:
        return 0
    size = sizes_are_right(tree, node.left) + 1 + sizes_are_right(tree, node.right)
    assert tree.size(node) == size
    return size


@given(st.lists(st.tuples(st.sampled_from(["insert", "insert", "select", "rank"]), st.integers(0, 30)), max_size=60))
def test_order_statistic_tree_matches_a_sorted_list(operations):
    tree = OrderStatisticTree(Tracer.none())
    model: set[int] = set()
    for name, argument in operations:
        if name == "insert":
            assert tree.insert(argument) == (argument not in model)
            model.add(argument)
        elif name == "select":
            k = argument % (len(model) + 2)  # sometimes 0 or one past the end
            expected = sorted(model)[k - 1] if 1 <= k <= len(model) else None
            assert tree.select(k) == expected
        else:
            assert tree.rank(argument) == 1 + sum(1 for key in model if key < argument)
        assert tree.to_list() == sorted(model)
        assert sizes_are_right(tree, tree.root) == len(model)


# -- ternary search tree ---------------------------------------------------------------

from topics.trees.ternary_search_tree import TernarySearchTree  # noqa: E402

words = st.text(alphabet="abcd", min_size=1, max_size=5)


@given(st.lists(st.tuples(st.sampled_from(["insert", "insert", "contains", "with_prefix"]), words), max_size=50))
def test_ternary_search_tree_matches_a_set_of_words(operations):
    tree = TernarySearchTree(Tracer.none())
    model: set[str] = set()
    for name, word in operations:
        if name == "insert":
            assert tree.insert(word) == (word not in model)
            model.add(word)
        elif name == "contains":
            assert tree.contains(word) == (word in model)
        else:
            assert tree.with_prefix(word) == sorted(w for w in model if w.startswith(word))
        assert tree.words() == sorted(model)


def test_ternary_search_tree_shares_a_prefix_and_branches_by_letter():
    tree = TernarySearchTree(Tracer.none())
    for word in ["cat", "cap", "cut"]:
        tree.insert(word)
    root = tree.root
    assert chr(root.peek()) == "c" and root.child("<") is None and root.child(">") is None
    a = root.child("=")
    assert chr(a.peek()) == "a" and chr(a.child(">").peek()) == "u"
    t = a.child("=")
    assert chr(t.peek()) == "t" and chr(t.child("<").peek()) == "p"


# -- lazy segment tree -----------------------------------------------------------------

from topics.trees.lazy_segment_tree import LazySegmentTree  # noqa: E402


@st.composite
def lazy_operations(draw):
    values = draw(st.lists(st.integers(-20, 20), min_size=1, max_size=20))
    n = len(values)
    operations = []
    for _ in range(draw(st.integers(0, 25))):
        lo = draw(st.integers(0, n - 1))
        hi = draw(st.integers(lo, n - 1))
        if draw(st.booleans()):
            operations.append(("add", lo, hi, draw(st.integers(-10, 10))))
        else:
            operations.append(("sum", lo, hi, 0))
    return values, operations


@given(lazy_operations())
def test_lazy_segment_tree_matches_a_plain_list(case):
    values, operations = case
    tree = LazySegmentTree(Tracer.none(), values)
    model = list(values)
    for name, lo, hi, delta in operations:
        if name == "add":
            tree.range_add(lo, hi, delta)
            for i in range(lo, hi + 1):
                model[i] += delta
        else:
            assert tree.range_sum(lo, hi) == sum(model[lo : hi + 1])
        assert tree.current() == model
        assert tree.root.peek() == sum(model)


# -- persistent segment tree -----------------------------------------------------------

from topics.trees.persistent_segment_tree import PersistentSegmentTree  # noqa: E402


@st.composite
def persistent_operations(draw):
    values = draw(st.lists(st.integers(-20, 20), min_size=1, max_size=16))
    n = len(values)
    operations = []
    versions = 1
    for _ in range(draw(st.integers(0, 20))):
        if draw(st.booleans()):
            operations.append(("update", draw(st.integers(0, versions - 1)), draw(st.integers(0, n - 1)),
                               draw(st.integers(-20, 20))))
            versions += 1
        else:
            lo = draw(st.integers(0, n - 1))
            operations.append(("sum", draw(st.integers(0, versions - 1)), lo, draw(st.integers(lo, n - 1))))
    return values, operations


@given(persistent_operations())
def test_persistent_segment_tree_keeps_every_version(case):
    values, operations = case
    tree = PersistentSegmentTree(Tracer.none(), values)
    history = [list(values)]
    for name, version, a, b in operations:
        if name == "update":
            created = tree.nodes._count
            assert tree.update(version, a, b) == len(history)
            changed = list(history[version])
            changed[a] = b
            history.append(changed)
            # Only one path was copied: at most one node per level.
            assert tree.nodes._count - created <= (len(values) - 1).bit_length() + 1
        else:
            assert tree.range_sum(version, a, b) == sum(history[version][a : b + 1])
        for v, expected in enumerate(history):
            assert tree.version_values(v) == expected


@given(st.integers(0, 6))
def test_persistent_segment_tree_copies_one_node_per_level(levels):
    n = 1 << levels
    tree = PersistentSegmentTree(Tracer.none(), list(range(n)))
    before = tree.nodes._count
    tree.update(0, n - 1, 100)
    assert tree.nodes._count - before == levels + 1
    assert tree.version_values(0) == list(range(n))


# -- lowest common ancestor ------------------------------------------------------------

from topics.trees.lowest_common_ancestor import BinaryLifting  # noqa: E402


@st.composite
def rooted_trees(draw):
    """A random tree as parent links (node 0 is the root), with the edges in a shuffled order."""
    n = draw(st.integers(1, 30))
    parents = [-1] + [draw(st.integers(0, v - 1)) for v in range(1, n)]
    edges = [[parents[v], v, 1] for v in range(1, n)]
    edges = draw(st.permutations(edges)) if edges else edges
    queries = draw(st.lists(st.tuples(st.integers(0, n - 1), st.integers(0, n - 1)), max_size=15))
    return parents, edges, queries


def ancestors(parents, v):
    """v, its parent, its grandparent... up to the root."""
    chain = [v]
    while parents[chain[-1]] >= 0:
        chain.append(parents[chain[-1]])
    return chain


@given(rooted_trees())
def test_binary_lifting_finds_the_deepest_shared_ancestor(case):
    parents, edges, queries = case
    n = len(parents)
    spec = {"directed": False, "nodes": [{"label": str(v)} for v in range(n)], "edges": edges}
    t = Tracer.none()
    lifting = BinaryLifting(t, t.graph("tree", spec), 0)
    for v in range(n):
        assert lifting.depth[v] == len(ancestors(parents, v)) - 1
    for a, b in queries:
        above_b = set(ancestors(parents, b))
        expected = next(x for x in ancestors(parents, a) if x in above_b)
        assert lifting.lca(a, b) == expected
