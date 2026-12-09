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
