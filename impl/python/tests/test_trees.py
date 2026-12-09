"""Tree topics checked against independent reference implementations."""

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.trees.binary_search_tree import BinarySearchTree


def is_search_tree(node, low=None, high=None) -> bool:
    """Every key lies strictly between the bounds its ancestors impose."""
    if node is None:
        return True
    key = node.peek()
    if (low is not None and key <= low) or (high is not None and key >= high):
        return False
    return is_search_tree(node.left, low, key) and is_search_tree(node.right, key, high)


@given(st.lists(st.tuples(st.sampled_from(["insert", "insert", "contains", "remove"]), st.integers(0, 20)), max_size=60))
def test_binary_search_tree_matches_a_set(operations):
    tree = BinarySearchTree(Tracer.none())
    model: set[int] = set()
    for name, key in operations:
        if name == "insert":
            assert tree.insert(key) == (key not in model)
            model.add(key)
        elif name == "contains":
            assert tree.contains(key) == (key in model)
        else:
            assert tree.remove(key) == (key in model)
            model.discard(key)
        assert tree.to_list() == sorted(model)
        assert is_search_tree(tree.root)
