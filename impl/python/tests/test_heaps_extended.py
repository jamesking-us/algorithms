"""The d-ary, leftist, skew and pairing heaps and the 2-3, AA and scapegoat trees, each checked against an independent model."""

import heapq
import io
import json
from fractions import Fraction

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS


def keys_in_order(node) -> list[int]:
    """The keys of a binary tree in order, by plain recursion."""
    if node is None:
        return []
    return keys_in_order(node.left) + [node.peek()] + keys_in_order(node.right)


def is_search_tree(node, low=None, high=None) -> bool:
    """Every key lies strictly between the bounds its ancestors impose."""
    if node is None:
        return True
    key = node.peek()
    if (low is not None and key <= low) or (high is not None and key >= high):
        return False
    return is_search_tree(node.left, low, key) and is_search_tree(node.right, key, high)


def binary_heap_ordered(node) -> bool:
    """No child of a binary tree is smaller than its parent."""
    if node is None:
        return True
    for child in (node.left, node.right):
        if child is not None and child.peek() < node.peek():
            return False
    return binary_heap_ordered(node.left) and binary_heap_ordered(node.right)


def binary_keys(node) -> list[int]:
    return [] if node is None else binary_keys(node.left) + [node.peek()] + binary_keys(node.right)


heap_operations = st.lists(
    st.one_of(st.tuples(st.just("insert"), st.integers(0, 40)), st.just(("extract_min",))), max_size=60
)


def run_traced(topic: str, data: dict) -> list[dict]:
    """Run a topic with a real tracer and return its events."""
    import importlib

    out = io.StringIO()
    tracer = Tracer(out)
    tracer.header(topic, "test")
    importlib.import_module("topics." + topic.replace("/", ".").replace("-", "_")).run(data, tracer)
    return [json.loads(line) for line in out.getvalue().splitlines()[1:]]


# -- d-ary heap ------------------------------------------------------------------------

from topics.trees.d_ary_heap import DAryHeap  # noqa: E402


@given(st.integers(2, 6), st.lists(st.integers(0, 50), max_size=25), heap_operations)
def test_d_ary_heap_matches_heapq_and_keeps_its_tree_in_step(d, values, operations):
    capacity = len(values) + 10
    heap = DAryHeap(Tracer.none(), d, capacity, values)
    model = list(values)
    heapq.heapify(model)
    for operation in operations:
        if operation[0] == "insert":
            assert heap.insert(operation[1]) == (len(model) < capacity)
            if len(model) < capacity:
                heapq.heappush(model, operation[1])
        else:
            assert heap.extract_min() == (heapq.heappop(model) if model else None)
        items = heap.to_list()
        assert sorted(items) == sorted(model)
        for i in range(1, len(items)):
            assert items[(i - 1) // d] <= items[i]
        # The tree shows slot i in node i, and the children of node i are the slots d*i+1 to d*i+d.
        assert [node.peek() for node in heap.shown] == items
        for i, node in enumerate(heap.shown):
            assert node.children() == heap.shown[d * i + 1: d * i + d + 1]


@given(st.integers(0, 400))
def test_d_ary_heap_levels_match_the_formula(size):
    events = run_traced("trees/d-ary-heap", {"d": 3, "capacity": size, "values": list(range(size)), "operations": []})
    levels = [e["value"] for e in events if e.get("op") == "var" and e["name"] == "levels"][-1]
    # Levels 0..L-1 of a ternary tree hold (3^L - 1) / 2 slots.
    expected = 0
    while (3 ** expected - 1) // 2 < size:
        expected += 1
    assert levels == expected


# -- leftist and skew heaps --------------------------------------------------------------

from topics.trees.leftist_heap import LeftistHeap  # noqa: E402
from topics.trees.skew_heap import SkewHeap  # noqa: E402


def null_path_length(node) -> int:
    if node is None:
        return -1
    return 1 + min(null_path_length(node.left), null_path_length(node.right))


def is_leftist(heap: LeftistHeap, node) -> bool:
    """The stored npl is right, and no left child has a smaller npl than its right sibling."""
    if node is None:
        return True
    if heap.npl[node.id] != null_path_length(node):
        return False
    if null_path_length(node.left) < null_path_length(node.right):
        return False
    return is_leftist(heap, node.left) and is_leftist(heap, node.right)


def run_mergeable(make, first, second, operations, check):
    t = Tracer.none()
    nodes = t.nodes("heap", "tree")
    heap, other = make(t, nodes, "H1"), make(t, nodes, "H2")
    model, other_model = [], []
    for key in first:
        heap.insert(key)
        heapq.heappush(model, key)
    for key in second:
        other.insert(key)
        heapq.heappush(other_model, key)
    for operation in operations:
        if operation[0] == "insert":
            heap.insert(operation[1])
            heapq.heappush(model, operation[1])
        elif operation[0] == "union":
            heap.union(other)
            for key in other_model:
                heapq.heappush(model, key)
            other_model = []
        else:
            assert heap.extract_min() == (heapq.heappop(model) if model else None)
        for h, m in ((heap, model), (other, other_model)):
            assert sorted(binary_keys(h.root)) == sorted(m)
            assert h.size == len(m)
            assert binary_heap_ordered(h.root)
            check(h)


mergeable_operations = st.lists(
    st.one_of(st.tuples(st.just("insert"), st.integers(0, 40)), st.just(("extract_min",)), st.just(("union",))),
    max_size=40,
)


@given(st.lists(st.integers(0, 40), max_size=20), st.lists(st.integers(0, 40), max_size=20), mergeable_operations)
def test_leftist_heap_matches_heapq_and_keeps_its_right_spine_short(first, second, operations):
    npl: list[int] = []

    def check(h):
        assert is_leftist(h, h.root)
        spine, node = 0, h.root
        while node is not None:
            spine, node = spine + 1, node.right
        assert 2 ** spine <= h.size + 1  # the right spine has at most log2(n + 1) nodes

    run_mergeable(lambda t, nodes, name: LeftistHeap(t, nodes, npl, name, name), first, second, operations, check)


@given(st.lists(st.integers(0, 40), max_size=20), st.lists(st.integers(0, 40), max_size=20), mergeable_operations)
def test_skew_heap_matches_heapq(first, second, operations):
    run_mergeable(lambda t, nodes, name: SkewHeap(t, nodes, name, name), first, second, operations, lambda h: None)


@given(st.lists(st.integers(0, 1000), min_size=1, max_size=200))
def test_skew_heap_merge_work_is_logarithmic_on_average(keys):
    """Over a run of inserts, the merge calls add up to O(log n) each: the amortised bound."""
    t = Tracer.none()
    heap = SkewHeap(t, t.nodes("heap", "tree"), "H", "root")
    calls = 0
    merge = heap.merge

    def counting(a, b):
        nonlocal calls
        calls += 1
        return merge(a, b)

    heap.merge = counting
    for key in keys:
        heap.insert(key)
    n = len(keys)
    assert calls <= n * (3 * n.bit_length() + 3)


# -- pairing heap ----------------------------------------------------------------------

from topics.trees.pairing_heap import PairingHeap  # noqa: E402


def pairing_ordered(heap: PairingHeap, node) -> bool:
    for child in node.children():
        if child.peek() < node.peek() or heap.parent[child.id] is not node:
            return False
        if not pairing_ordered(heap, child):
            return False
    return True


def pairing_keys(node) -> list[int]:
    keys = [node.peek()]
    for child in node.children():
        keys += pairing_keys(child)
    return keys


@given(st.integers(0, 10_000))
def test_pairing_heap_matches_a_model_with_decrease_key(seed):
    data = GENERATORS["trees/pairing-heap"](Prng(seed))
    t = Tracer.none()
    heap = PairingHeap(t, t.nodes("heap", "tree"))
    model: set[int] = set()
    for operation in data["operations"]:
        if operation[0] == "insert":
            heap.insert(operation[1])
            model.add(operation[1])
        elif operation[0] == "extract_min":
            expected = min(model) if model else None
            assert heap.extract_min() == expected
            model.discard(expected)
        else:
            heap.decrease_key(operation[1], operation[2])
            model.remove(operation[1])
            model.add(operation[2])
        if model:
            assert heap.root.peek() == min(model)
            assert sorted(pairing_keys(heap.root)) == sorted(model)
            assert heap.parent[heap.root.id] is None
            assert pairing_ordered(heap, heap.root)
            assert heap.head.children() == [heap.root]
        else:
            assert heap.root is None
        assert heap.size == len(model)


@given(st.lists(st.integers(0, 1000), unique=True, min_size=1, max_size=40))
def test_pairing_heap_sorts(keys):
    t = Tracer.none()
    heap = PairingHeap(t, t.nodes("heap", "tree"))
    for key in keys:
        heap.insert(key)
    assert [heap.extract_min() for _ in keys] == sorted(keys)
    assert heap.extract_min() is None


# -- 2-3 tree ----------------------------------------------------------------------------

from topics.trees.two_three_tree import TwoThreeTree  # noqa: E402

set_operations = st.lists(
    st.tuples(st.sampled_from(["insert", "insert", "insert", "contains"]), st.integers(0, 40)), max_size=60
)


def check_two_three(node, low, high, depth: int, leaf_depths: set[int]) -> None:
    keys = node.keys()
    assert 1 <= len(keys) <= 2
    assert keys == sorted(set(keys))
    assert all((low is None or key > low) and (high is None or key < high) for key in keys)
    children = node.children()
    if not children:
        leaf_depths.add(depth)
        return
    assert len(children) == len(keys) + 1
    bounds = [low] + keys + [high]
    for i, child in enumerate(children):
        check_two_three(child, bounds[i], bounds[i + 1], depth + 1, leaf_depths)


@given(set_operations)
def test_two_three_tree_matches_a_set_and_keeps_every_leaf_at_one_depth(operations):
    tree = TwoThreeTree(Tracer.none())
    model: set[int] = set()
    for name, key in operations:
        if name == "insert":
            assert tree.insert(key) == (key not in model)
            model.add(key)
        else:
            assert tree.contains(key) == (key in model)
        assert tree.to_list() == sorted(model)
        if tree.root is not None:
            depths: set[int] = set()
            check_two_three(tree.root, None, None, 1, depths)
            assert depths == {tree.height}
            assert 2 ** tree.height - 1 <= len(model) <= 3 ** tree.height - 1


# -- AA tree -----------------------------------------------------------------------------

from topics.trees.aa_tree import AATree  # noqa: E402


def check_aa(tree: AATree, node, above: int | None) -> None:
    """Andersson's rules, and red exactly where a node is on its parent's level."""
    if node is None:
        return
    level = tree.level_of(node)
    left, right = node.left, node.right
    if left is None and right is None:
        assert level == 1
    assert tree.level_of(left) == level - 1
    assert tree.level_of(right) in (level, level - 1)
    if right is not None:
        assert tree.level_of(right.right) < level
    if level > 1:
        assert left is not None and right is not None
    assert tree.red[node.id] == (above is not None and level == above)
    check_aa(tree, left, level)
    check_aa(tree, right, level)


def height(node) -> int:
    return 0 if node is None else 1 + max(height(node.left), height(node.right))


@given(set_operations)
def test_aa_tree_matches_a_set_and_obeys_the_level_rules(operations):
    tree = AATree(Tracer.none())
    model: set[int] = set()
    for name, key in operations:
        if name == "insert":
            assert tree.insert(key) == (key not in model)
            model.add(key)
        else:
            assert tree.contains(key) == (key in model)
        assert tree.to_list() == sorted(model)
        assert keys_in_order(tree.root) == sorted(model)
        assert is_search_tree(tree.root)
        check_aa(tree, tree.root, None)
        assert 2 ** height(tree.root) <= (len(model) + 1) ** 2  # height at most 2 log2(n + 1)


# -- scapegoat tree --------------------------------------------------------------------

from topics.trees.scapegoat_tree import ScapegoatTree, depth_limit  # noqa: E402


@given(st.integers(1, 10_000))
def test_depth_limit_is_the_floor_of_log_three_halves(size):
    h = depth_limit(size)
    assert Fraction(3, 2) ** h <= size < Fraction(3, 2) ** (h + 1)


@given(set_operations)
def test_scapegoat_tree_matches_a_set_and_stays_shallow(operations):
    inserts = sum(1 for name, _ in operations if name == "insert")
    tree = ScapegoatTree(Tracer.none(), max(1, inserts))
    model: set[int] = set()
    for name, key in operations:
        if name == "insert":
            assert tree.insert(key) == (key not in model)
            model.add(key)
        else:
            assert tree.contains(key) == (key in model)
        assert tree.to_list() == sorted(model)
        assert keys_in_order(tree.root) == sorted(model)
        assert is_search_tree(tree.root)
        if model:
            # After every insert, rebuilding keeps every key within the depth limit.
            assert tree.height() - 1 <= depth_limit(len(model))


@given(st.integers(1, 60))
def test_scapegoat_tree_turns_rising_keys_into_a_shallow_tree(count):
    tree = ScapegoatTree(Tracer.none(), count)
    for key in range(count):
        tree.insert(key)
    assert tree.height() - 1 <= depth_limit(count)


# -- every generator runs ----------------------------------------------------------------


@given(st.integers(0, 10_000))
def test_generated_inputs_run(seed):
    for topic in ["trees/d-ary-heap", "trees/leftist-heap", "trees/skew-heap", "trees/pairing-heap",
                  "trees/two-three-tree", "trees/aa-tree", "trees/scapegoat-tree"]:
        events = run_traced(topic, GENERATORS[topic](Prng(seed)))
        assert all("op" in event for event in events)
