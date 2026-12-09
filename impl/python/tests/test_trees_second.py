"""The second group of tree topics, each checked against an independent model."""

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer


def is_search_tree(node, low=None, high=None) -> bool:
    """Every key lies strictly between the bounds its ancestors impose."""
    if node is None:
        return True
    key = node.peek()
    if (low is not None and key <= low) or (high is not None and key >= high):
        return False
    return is_search_tree(node.left, low, key) and is_search_tree(node.right, key, high)


def depth_of(root, key: int) -> int:
    """How many links below the root the key is."""
    depth = 0
    node = root
    while node.peek() != key:
        node = node.left if key < node.peek() else node.right
        depth += 1
    return depth


set_operations = st.lists(
    st.tuples(st.sampled_from(["insert", "insert", "contains", "remove"]), st.integers(0, 20)), max_size=60
)


# -- splay tree ------------------------------------------------------------------------

from topics.trees.splay_tree import SplayTree  # noqa: E402


@given(set_operations)
def test_splay_tree_matches_a_set_and_brings_what_it_touched_to_the_root(operations):
    tree = SplayTree(Tracer.none())
    model: set[int] = set()
    for name, key in operations:
        before = sorted(model)
        if name == "insert":
            assert tree.insert(key) == (key not in model)
            model.add(key)
            assert tree.root.peek() == key
        elif name == "contains":
            assert tree.contains(key) == (key in model)
            if key in model:
                assert tree.root.peek() == key
            elif model:
                # A miss splays the last key on the way down: a neighbour of where the key would be.
                smaller = [k for k in before if k < key]
                larger = [k for k in before if k > key]
                assert tree.root.peek() in smaller[-1:] + larger[:1]
        else:
            assert tree.remove(key) == (key in model)
            model.discard(key)
        assert tree.to_list() == sorted(model)
        assert is_search_tree(tree.root)
        assert (tree.root is None) == (not model)


@given(st.integers(2, 40))
def test_splay_tree_folds_a_chain_when_its_deepest_key_is_touched(count):
    tree = SplayTree(Tracer.none())
    for key in range(count):
        tree.insert(key)
    assert tree.height() == count  # rising keys make a chain: each new key becomes the root
    depths = {key: depth_of(tree.root, key) for key in range(count)}
    tree.contains(0)
    assert tree.root.peek() == 0
    # Every node on the walk ends at about half its old depth, give or take a few levels.
    for key in range(count):
        assert depth_of(tree.root, key) <= depths[key] // 2 + 3
    assert tree.height() <= count // 2 + 3


# -- treap -----------------------------------------------------------------------------

from topics.trees.treap import PRIORITY_BOUND, Treap  # noqa: E402


def is_heap(tree: Treap, node) -> bool:
    """No node has a higher priority than its parent."""
    if node is None:
        return True
    for child in (node.left, node.right):
        if child is not None and tree.priority(child) > tree.priority(node):
            return False
    return is_heap(tree, node.left) and is_heap(tree, node.right)


def shape(node):
    """The tree as nested tuples of keys."""
    return None if node is None else (node.peek(), shape(node.left), shape(node.right))


def cartesian(items: list[tuple[int, int]]):
    """The one tree over distinct (key, priority) pairs that is a search tree and a heap, built from its definition."""
    if not items:
        return None
    top = max(items, key=lambda item: item[1])
    return (top[0], cartesian([item for item in items if item[0] < top[0]]),
            cartesian([item for item in items if item[0] > top[0]]))


@given(st.integers(0, 10_000), set_operations)
def test_treap_matches_a_set_and_keeps_both_orders(seed, operations):
    tree = Treap(Tracer.none(), Prng(seed))
    oracle = Prng(seed)
    model: dict[int, int] = {}  # key to priority
    for name, key in operations:
        if name == "insert":
            added = key not in model
            if added:
                model[key] = oracle.next_int(PRIORITY_BOUND)  # one draw for each node created, in order
            assert tree.insert(key) == added
        elif name == "contains":
            assert tree.contains(key) == (key in model)
        else:
            assert tree.remove(key) == (key in model)
            model.pop(key, None)
        assert tree.to_list() == sorted(model)
        assert is_search_tree(tree.root)
        assert is_heap(tree, tree.root)
        if len(set(model.values())) == len(model):
            # With distinct priorities there is exactly one such tree, whatever the history.
            assert shape(tree.root) == cartesian(list(model.items()))


@given(st.integers(0, 10_000), st.lists(st.integers(0, 50), max_size=30))
def test_treap_shows_each_priority_it_drew(seed, keys):
    tree = Treap(Tracer.none(), Prng(seed))
    for key in keys:
        tree.insert(key)
    oracle = Prng(seed)
    assert tree.priorities == [oracle.next_int(PRIORITY_BOUND) for _ in range(len(set(keys)))]
    assert all(0 <= priority < PRIORITY_BOUND for priority in tree.priorities)


# -- B+ tree ---------------------------------------------------------------------------

from topics.trees.b_plus_tree import BPlusTree  # noqa: E402


def check_b_plus_tree(tree: BPlusTree, node, depth: int, low, high, leaves: list, leaf_depths: set[int]) -> None:
    """The rules of a B+ tree in the subtree under `node`, whose keys must lie in `[low, high)`."""
    order = tree.order
    keys = node.keys()
    is_root = node is tree.root
    assert keys == sorted(set(keys))
    assert len(keys) <= order - 1
    assert all((low is None or low <= key) and (high is None or key < high) for key in keys)
    if node.child_count() == 0:
        assert len(keys) >= (1 if is_root else order // 2)  # a leaf is at least half full
        leaves.append(node)
        leaf_depths.add(depth)
        return
    assert node.next is None  # only leaves are chained
    assert node.child_count() == len(keys) + 1
    assert node.child_count() >= (2 if is_root else (order + 1) // 2)  # so is an internal node
    bounds = [low, *keys, high]
    for i in range(node.child_count()):
        check_b_plus_tree(tree, node.child_at(i), depth + 1, bounds[i], bounds[i + 1], leaves, leaf_depths)


def smallest_key(node) -> int:
    while node.child_count() > 0:
        node = node.child_at(0)
    return node.peek_key(0)


def check_separators(node) -> None:
    """With nothing ever removed, each separator is a copy of the smallest key in the subtree to its right."""
    for i in range(node.child_count()):
        if i > 0:
            assert node.peek_key(i - 1) == smallest_key(node.child_at(i))
        check_separators(node.child_at(i))


@given(st.integers(3, 7), st.lists(st.integers(0, 80), max_size=70), st.lists(st.integers(0, 80), max_size=6),
       st.integers(-5, 85), st.integers(0, 40))
def test_b_plus_tree_keeps_its_rules_its_keys_and_its_chain(order, keys, lookups, low, width):
    tree = BPlusTree(Tracer.none(), order)
    model: set[int] = set()
    for key in keys:
        assert tree.insert(key) == (key not in model)
        model.add(key)
        if tree.root is not None:
            leaves: list = []
            leaf_depths: set[int] = set()
            check_b_plus_tree(tree, tree.root, 0, None, None, leaves, leaf_depths)
            assert len(leaf_depths) == 1  # every leaf is at the same depth
            # The chain of links visits exactly the leaves, from left to right.
            chain = []
            leaf = tree.first_leaf()
            while leaf is not None:
                chain.append(leaf)
                leaf = leaf.next
            assert [leaf.id for leaf in chain] == [leaf.id for leaf in leaves]
            check_separators(tree.root)
        # Every key is in a leaf, once, and the leaves hold nothing else.
        assert tree.to_list() == sorted(model)
    for key in lookups + keys[:6]:
        assert tree.contains(key) == (key in model)
    found = Tracer.none().list("found")
    tree.range_scan(low, low + width, found)
    assert found.to_list() == [key for key in sorted(model) if low <= key <= low + width]
    assert tree.to_list() == sorted(model)


# -- interval tree ---------------------------------------------------------------------

from topics.trees.interval_tree import HIGH, LOW, IntervalTree  # noqa: E402

intervals = st.tuples(st.integers(0, 40), st.integers(0, 12)).map(lambda pair: (pair[0], pair[0] + pair[1]))


def overlaps(a: tuple[int, int], b: tuple[int, int]) -> bool:
    """Two closed intervals overlap unless one ends before the other starts."""
    return not (a[1] < b[0] or b[1] < a[0])


def as_interval(node) -> tuple[int, int]:
    return (node.peek_key(LOW), node.peek_key(HIGH))


def check_maxes(tree: IntervalTree, node) -> int:
    """Every node's badge is the largest end point in its subtree. Returns that end point, or -1 for no subtree."""
    if node is None:
        return -1
    largest = max(node.peek_key(HIGH), check_maxes(tree, node.left), check_maxes(tree, node.right))
    assert tree.maxes[node.id] == largest
    return largest


@given(st.lists(st.tuples(st.sampled_from(["insert", "insert", "insert", "find_overlap", "find_all"]), intervals),
                max_size=50))
def test_interval_tree_matches_a_brute_force_search(operations):
    tree = IntervalTree(Tracer.none())
    model: set[tuple[int, int]] = set()
    for name, (low, high) in operations:
        expected = sorted(interval for interval in model if overlaps(interval, (low, high)))
        if name == "insert":
            assert tree.insert(low, high) == ((low, high) not in model)
            model.add((low, high))
        elif name == "find_overlap":
            found = tree.find_overlap(low, high)
            if expected:
                assert as_interval(found) in expected
            else:
                assert found is None
        else:
            assert [as_interval(node) for node in tree.find_all(low, high)] == expected
        # In-order the intervals come out sorted by start, then end: the search-tree order holds.
        assert tree.to_list() == sorted(model)
        check_maxes(tree, tree.root)


@given(st.lists(intervals, min_size=1, max_size=40), intervals)
def test_interval_tree_reads_one_path_to_find_one_overlap(stored, query):
    reads = []

    class Counting(Tracer):
        def emit(self, op, **fields):
            if op == "nodes.pointer" and fields.get("name") == "cur":
                reads.append(fields["node"])

    tree = IntervalTree(Counting(None))
    for low, high in stored:
        tree.insert(low, high)
    height = 0
    stack = [(tree.root, 1)]
    while stack:
        node, level = stack.pop()
        height = max(height, level)
        stack.extend((child, level + 1) for child in (node.left, node.right) if child is not None)
    reads.clear()
    tree.find_overlap(*query)
    assert len(reads) <= height  # never more than one node on each level
