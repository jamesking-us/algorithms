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


# -- binary tree traversals ------------------------------------------------------------

from topics.trees.binary_tree_traversals import BinaryTreeTraversals

TRAVERSALS = ["preorder", "inorder", "postorder", "levelorder"]

# A tree is None or (value, left, right).
nested_trees = st.recursive(
    st.none(),
    lambda subtree: st.tuples(st.integers(0, 99), subtree, subtree),
    max_leaves=12,
)


def level_order_with_gaps(tree) -> list:
    """The input shape: values level by level, None for a missing child of a node that exists."""
    if tree is None:
        return []
    values = [tree[0]]
    row = [tree]
    while row:
        below = []
        for _, left, right in row:
            for child in (left, right):
                values.append(None if child is None else child[0])
                if child is not None:
                    below.append(child)
        row = below
    return values


def as_nested(node):
    """The tree that was built, in the same nested form."""
    if node is None:
        return None
    return (node.peek(), as_nested(node.left), as_nested(node.right))


def by_definition(tree, name: str) -> list[int]:
    """Each recursive order written straight from its definition."""
    if tree is None:
        return []
    value, left, right = tree
    if name == "preorder":
        return [value] + by_definition(left, name) + by_definition(right, name)
    if name == "inorder":
        return by_definition(left, name) + [value] + by_definition(right, name)
    return by_definition(left, name) + by_definition(right, name) + [value]


def by_depth(tree) -> list[int]:
    """Level order without a queue: collect the values at each depth, then join the depths."""
    levels: list[list[int]] = []

    def collect(node, depth: int) -> None:
        if node is None:
            return
        if depth == len(levels):
            levels.append([])
        levels[depth].append(node[0])
        collect(node[1], depth + 1)
        collect(node[2], depth + 1)

    collect(tree, 0)
    return [value for level in levels for value in level]


@given(nested_trees, st.sampled_from(TRAVERSALS))
def test_traversals_match_their_definitions(tree, name):
    traversals = BinaryTreeTraversals(Tracer.none(), level_order_with_gaps(tree))
    assert as_nested(traversals.root) == tree
    expected = by_depth(tree) if name == "levelorder" else by_definition(tree, name)
    assert traversals.traverse(name) == expected


@given(st.lists(st.one_of(st.none(), st.integers(0, 99)), max_size=20), st.sampled_from(TRAVERSALS))
def test_traversals_cope_with_any_list_of_values_and_gaps(values, name):
    traversals = BinaryTreeTraversals(Tracer.none(), values)
    tree = as_nested(traversals.root)
    expected = by_depth(tree) if name == "levelorder" else by_definition(tree, name)
    assert traversals.traverse(name) == expected


# -- AVL tree --------------------------------------------------------------------------

from topics.trees.avl_tree import AvlTree


def check_avl(tree: AvlTree, node) -> int:
    """Assert the AVL invariants below `node` and return the real height of its subtree."""
    if node is None:
        return 0
    left = check_avl(tree, node.left)
    right = check_avl(tree, node.right)
    assert -1 <= left - right <= 1, f"node {node.peek()} is unbalanced"
    assert tree.height(node) == 1 + max(left, right), f"node {node.peek()} stores the wrong height"
    return 1 + max(left, right)


@given(st.lists(st.tuples(st.sampled_from(["insert", "insert", "insert", "contains"]), st.integers(0, 40)), max_size=80))
def test_avl_tree_matches_a_set_and_stays_balanced(operations):
    tree = AvlTree(Tracer.none())
    model: set[int] = set()
    for name, key in operations:
        if name == "insert":
            assert tree.insert(key) == (key not in model)
            model.add(key)
        else:
            assert tree.contains(key) == (key in model)
        assert tree.to_list() == sorted(model)
        assert is_search_tree(tree.root)
        check_avl(tree, tree.root)


@given(st.integers(1, 200), st.booleans())
def test_avl_tree_stays_shallow_on_sorted_input(count, descending):
    tree = AvlTree(Tracer.none())
    for key in range(count, 0, -1) if descending else range(count):
        tree.insert(key)
    # The sparsest AVL tree of height h holds fib(h + 2) - 1 keys, so `count` keys allow
    # only the heights whose sparsest tree is no bigger than that.
    tallest, a, b = 0, 1, 2  # b is fib(tallest + 3): the sparsest tree one level taller holds b - 1
    while b - 1 <= count:
        tallest, a, b = tallest + 1, b, a + b
    assert check_avl(tree, tree.root) <= tallest


# -- trie ------------------------------------------------------------------------------

from topics.trees.trie import Trie

short_words = st.text(alphabet="abc", min_size=1, max_size=5)


@given(st.lists(st.tuples(st.sampled_from(["insert", "insert", "contains", "starts_with"]), short_words), max_size=60))
def test_trie_matches_a_set_of_words(operations):
    trie = Trie(Tracer.none())
    model: set[str] = set()
    for name, word in operations:
        if name == "insert":
            assert trie.insert(word) == (word not in model)
            model.add(word)
        elif name == "contains":
            assert trie.contains(word) == (word in model)
        else:
            assert trie.starts_with(word) == any(stored.startswith(word) for stored in model)
        assert trie.words() == sorted(model)
