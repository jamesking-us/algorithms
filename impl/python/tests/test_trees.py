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


# -- binary heap -----------------------------------------------------------------------

import heapq

from topics.trees.binary_heap import BinaryHeap


def is_min_heap(values: list[int]) -> bool:
    """No value is smaller than its parent."""
    return all(values[(i - 1) // 2] <= values[i] for i in range(1, len(values)))


heap_operations = st.lists(
    st.one_of(st.tuples(st.just("insert"), st.integers(-50, 50)), st.tuples(st.sampled_from(["extract_min", "peek"]))),
    max_size=60,
)


@given(st.lists(st.integers(-50, 50), max_size=12), st.integers(0, 6), heap_operations)
def test_binary_heap_matches_heapq(values, spare, operations):
    capacity = len(values) + spare
    heap = BinaryHeap(Tracer.none(), capacity, values)
    model = list(values)
    heapq.heapify(model)
    assert is_min_heap(heap.to_list())
    for name, *args in operations:
        if name == "insert":
            fits = len(model) < capacity
            assert heap.insert(args[0]) == fits  # an insert into a full heap is refused
            if fits:
                heapq.heappush(model, args[0])
        elif name == "peek":
            assert heap.peek() == (model[0] if model else None)
        else:
            assert heap.extract_min() == (heapq.heappop(model) if model else None)
        assert heap.size == len(model)
        assert sorted(heap.to_list()) == sorted(model)
        assert is_min_heap(heap.to_list())
        assert heap.items.to_list()[heap.size :] == [0] * (capacity - heap.size)  # unused slots hold 0


# -- priority queue --------------------------------------------------------------------

from topics.trees.priority_queue import PriorityQueue, merge_sorted

queue_operations = st.lists(
    st.one_of(
        st.tuples(st.just("push"), st.integers(0, 20)),
        st.tuples(st.sampled_from(["pop", "peek"])),
        st.tuples(st.just("change_priority"), st.integers(0, 12), st.integers(0, 20)),
    ),
    max_size=60,
)


@given(st.integers(0, 8), st.booleans(), queue_operations)
def test_priority_queue_matches_a_search_through_a_dictionary(capacity, highest_first, operations):
    pushes = sum(1 for operation in operations if operation[0] == "push")
    queue = PriorityQueue(Tracer.none(), capacity, highest_first, item_limit=pushes)
    model: dict[int, int] = {}  # item -> priority, for the items that are waiting
    best = max if highest_first else min
    next_item = 0
    for name, *args in operations:
        if name == "push":
            fits = len(model) < capacity
            assert queue.push(next_item, args[0]) == fits  # a push into a full queue is refused
            if fits:
                model[next_item] = args[0]
            next_item += 1
        elif name == "peek":
            entry = queue.peek()
            if not model:
                assert entry is None
            else:
                assert entry[1] == best(model.values()) and model[entry[0]] == entry[1]
        elif name == "pop":
            entry = queue.pop()
            if not model:
                assert entry is None
            else:
                # Among equal priorities any item may come first, so only the priority is fixed.
                assert entry[1] == best(model.values()) and model.pop(entry[0]) == entry[1]
        else:
            item, priority = args
            assert queue.change_priority(item, priority) == (item in model)
            if item in model:
                model[item] = priority
        assert dict(queue.to_list()) == model
        slots = queue.position.to_list()
        assert all(slots[item] == slot for slot, (item, _) in enumerate(queue.to_list()))
        assert all(slots[item] == -1 for item in range(pushes) if item not in model)
        assert queue.priority.to_list()[queue.size :] == [0] * (capacity - queue.size)


@given(st.lists(st.lists(st.integers(0, 99), max_size=8).map(sorted), max_size=5))
def test_merge_sorted_matches_heapq_merge(lists):
    assert merge_sorted(lists, Tracer.none()) == list(heapq.merge(*lists))


# -- segment tree ----------------------------------------------------------------------

from topics.trees.segment_tree import SegmentTree


@given(st.lists(st.integers(-50, 50), min_size=1, max_size=20), st.data())
def test_segment_tree_matches_summing_the_slice(values, data):
    tree = SegmentTree(Tracer.none(), values)
    model = list(values)
    index = st.integers(0, len(values) - 1)
    for _ in range(data.draw(st.integers(0, 30))):
        if data.draw(st.booleans()):
            lo = data.draw(index)
            hi = data.draw(st.integers(lo, len(values) - 1))
            assert tree.range_sum(lo, hi) == sum(model[lo : hi + 1])
        else:
            i, value = data.draw(index), data.draw(st.integers(-50, 50))
            tree.update(i, value)
            model[i] = value
        assert tree.to_list() == model
    cells = tree.tree.to_list()
    assert cells[0] == sum(model)
    assert all(cells[i] == cells[2 * i + 1] + cells[2 * i + 2] for i in range(tree.leaves - 1))


# -- Fenwick tree ----------------------------------------------------------------------

from topics.trees.fenwick_tree import FenwickTree


@given(st.lists(st.integers(-50, 50), max_size=20), st.data())
def test_fenwick_tree_matches_summing_the_slice(values, data):
    tree = FenwickTree(Tracer.none(), values)
    model = [0] + values  # 1-based, like the tree
    n = len(values)
    for _ in range(data.draw(st.integers(0, 30))):
        kind = data.draw(st.sampled_from(["prefix_sum", "range_sum", "add"])) if n else "prefix_sum"
        if kind == "prefix_sum":
            i = data.draw(st.integers(0, n))
            assert tree.prefix_sum(i) == sum(model[1 : i + 1])
        elif kind == "range_sum":
            lo = data.draw(st.integers(1, n))
            hi = data.draw(st.integers(lo, n))
            assert tree.range_sum(lo, hi) == sum(model[lo : hi + 1])
        else:
            i, delta = data.draw(st.integers(1, n)), data.draw(st.integers(-50, 50))
            tree.add(i, delta)
            model[i] += delta
        assert tree.to_list() == model[1:]
    # Each cell holds the sum of the block that ends at it and is as long as its lowest set bit.
    cells = tree.tree.to_list()
    assert all(cells[i] == sum(model[i - (i & -i) + 1 : i + 1]) for i in range(1, n + 1))


# -- Red-black tree --------------------------------------------------------------------

import math  # noqa: E402

from topics.trees.red_black_tree import RedBlackTree  # noqa: E402


def black_height(tree: RedBlackTree, node) -> int:
    """The number of black nodes on every path below `node`, checking the red-black rules on the way."""
    if node is None:
        return 1
    if tree.is_red(node):
        assert not tree.is_red(node.left) and not tree.is_red(node.right), "a red node has a red child"
    left = black_height(tree, node.left)
    assert left == black_height(tree, node.right), "two paths pass different numbers of black nodes"
    return left + (0 if tree.is_red(node) else 1)


def levels(node) -> int:
    return 0 if node is None else 1 + max(levels(node.left), levels(node.right))


@given(st.lists(st.integers(0, 60), max_size=80))
def test_red_black_tree_keeps_its_rules_and_its_keys(keys):
    tree = RedBlackTree(Tracer.none())
    model: set[int] = set()
    for key in keys:
        assert tree.insert(key) == (key not in model)
        model.add(key)
        assert not tree.is_red(tree.root)
        black_height(tree, tree.root)
    assert tree.to_list() == sorted(model)
    # No path is more than twice as long as another, so the height is at most 2 log2(n + 1).
    assert levels(tree.root) <= 2 * math.log2(len(model) + 1) + 1e-9
    for key in range(61):
        assert tree.contains(key) == (key in model)


# -- B-tree ----------------------------------------------------------------------------

from topics.trees.b_tree import BTree  # noqa: E402


def check_b_tree(tree: BTree, node, depth: int, leaf_depths: set[int], low, high) -> None:
    """Every rule of a B-tree, for the subtree under `node`, whose keys must lie strictly between the bounds."""
    keys = node.keys()
    assert keys == sorted(set(keys))
    assert len(keys) <= tree.order - 1
    if node is not tree.root:
        assert len(keys) >= (tree.order - 1) // 2
    assert all((low is None or key > low) and (high is None or key < high) for key in keys)
    if node.child_count() == 0:
        leaf_depths.add(depth)
        return
    assert node.child_count() == len(keys) + 1
    bounds = [low, *keys, high]
    for i in range(node.child_count()):
        check_b_tree(tree, node.child_at(i), depth + 1, leaf_depths, bounds[i], bounds[i + 1])


@given(st.integers(3, 7), st.lists(st.integers(0, 80), max_size=90))
def test_b_tree_keeps_its_rules_and_its_keys(order, keys):
    tree = BTree(Tracer.none(), order)
    model: set[int] = set()
    for key in keys:
        assert tree.insert(key) == (key not in model)
        model.add(key)
        leaf_depths: set[int] = set()
        check_b_tree(tree, tree.root, 0, leaf_depths, None, None)
        assert len(leaf_depths) == 1
    assert tree.to_list() == sorted(model)
    for key in range(81):
        assert tree.contains(key) == (key in model)
