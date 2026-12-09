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


# -- radix tree ------------------------------------------------------------------------

from topics.trees.radix_tree import ALPHABET, RadixTree  # noqa: E402

words = st.text(alphabet="abc", min_size=1, max_size=7)


def check_radix_tree(tree: RadixTree) -> int:
    """The rules of a compressed trie hold at every node. Returns how many nodes hang from the root, itself included."""
    count = 0
    stack = [tree.root]
    while stack:
        node = stack.pop()
        count += 1
        labels = [label for label in tree.labels[node.id] if label != ""]
        for label in labels:
            # A link is filed under its first letter, so no two links out of a node start alike.
            assert tree.labels[node.id][ALPHABET.index(label[0])] == label
            assert node.child(label) is not None
            stack.append(node.child(label))
        # No link is recorded on the node that the tree does not know about.
        assert sorted(field for field, to in node._links.items() if to is not None) == sorted(labels)
        if node is not tree.root and not tree.ends_word[node.id]:
            # A node that ends no word must be a place where words part: never a leaf, never an only child's parent.
            assert len(labels) >= 2
    return count


@given(st.lists(st.tuples(st.sampled_from(["insert", "insert", "insert", "contains", "starts_with"]), words), max_size=50))
def test_radix_tree_matches_a_set_of_words_and_stays_compressed(operations):
    tree = RadixTree(Tracer.none())
    model: set[str] = set()
    for name, word in operations:
        if name == "insert":
            assert tree.insert(word) == (word not in model)
            model.add(word)
        elif name == "contains":
            assert tree.contains(word) == (word in model)
        else:
            assert tree.starts_with(word) == sorted(stored for stored in model if stored.startswith(word))
        assert tree.words() == sorted(model)
        reachable = check_radix_tree(tree)
        assert reachable == len(tree.ends_word)  # nothing was created and then left hanging
        # One node for each word at most, one for each place where words part, and the root.
        assert reachable <= max(1, 2 * len(model))
        # Never more nodes than the trie of the same words, which has one for every distinct prefix.
        assert reachable <= 1 + len({stored[:end] for stored in model for end in range(1, len(stored) + 1)})


@given(st.lists(words, min_size=1, max_size=30), words)
def test_radix_tree_splits_a_link_only_where_words_part(stored, word):
    created = []

    class Counting(Tracer):
        def emit(self, op, **fields):
            if op == "nodes.add":
                created.append(fields["node"])

    tree = RadixTree(Counting(None))
    for other in stored:
        tree.insert(other)
    created.clear()
    added = tree.insert(word)
    # An insert makes at most two nodes: one in the middle of a link and one leaf. A word already there makes none.
    assert len(created) <= 2
    if not added:
        assert created == []


# -- Merkle tree -----------------------------------------------------------------------

from topics.trees.merkle_tree import MerkleTree, hash_block, hash_pair, hex4  # noqa: E402

blocks_of = st.lists(st.text(alphabet="abc012 ", min_size=0, max_size=5), min_size=1, max_size=13)


def fnv1a(data: bytes) -> int:
    """The 32-bit FNV-1a hash, written the way its definition reads."""
    state = 0x811C9DC5
    for byte in data:
        state = ((state ^ byte) * 0x01000193) % 2**32
    return state


def folded(data: bytes) -> int:
    state = fnv1a(data)
    return (state >> 16) ^ (state % 2**16)


def model_root(blocks: list[str]) -> int:
    """The root by the other description of the same tree: hash a level in pairs, and move an odd last hash up as it is."""
    level = [folded(b"\x00" + block.encode("ascii")) for block in blocks]
    while len(level) > 1:
        above = [folded(bytes([1, level[i] >> 8, level[i] & 255, level[i + 1] >> 8, level[i + 1] & 255]))
                 for i in range(0, len(level) - 1, 2)]
        if len(level) % 2 == 1:
            above.append(level[-1])
        level = above
    return level[0]


def check_merkle_tree(tree: MerkleTree, node, blocks: list[str], seen: list) -> int:
    """Every node holds the hash of what is below it. Adds the leaves to `seen` from left to right. Returns the height."""
    assert 0 <= node.peek() < 2**16
    if node.left is None:
        assert node.right is None
        assert node.peek() == hash_block(blocks[len(seen)])
        assert tree.sizes[node.id] == 1
        seen.append(node)
        return 0
    assert node.peek() == hash_pair(node.left.peek(), node.right.peek())
    assert tree.parents[node.left.id] is node and tree.parents[node.right.id] is node
    left = check_merkle_tree(tree, node.left, blocks, seen)
    right = check_merkle_tree(tree, node.right, blocks, seen)
    assert tree.sizes[node.id] == tree.sizes[node.left.id] + tree.sizes[node.right.id]
    # The left side is a full tree over a power of two, and never the smaller side.
    assert tree.sizes[node.left.id] == 2**left and tree.sizes[node.right.id] <= tree.sizes[node.left.id]
    return 1 + max(left, right)


def test_merkle_hash_is_fnv1a_folded_to_16_bits():
    assert fnv1a(b"") == 0x811C9DC5 and fnv1a(b"a") == 0xE40C292C and fnv1a(b"foobar") == 0xBF9CF968
    for block in ["", "a", "ant", "foobar", "0 1 2"]:
        assert hash_block(block) == folded(b"\x00" + block.encode("ascii"))
    for left, right in [(0, 0), (1, 2), (2, 1), (0xFFFF, 0xABCD), (0x1234, 0xFFFF)]:
        assert hash_pair(left, right) == folded(bytes([1, left >> 8, left & 255, right >> 8, right & 255]))
    assert hash_pair(1, 2) != hash_pair(2, 1)  # the order of the two children matters
    assert [hex4(0), hex4(0xBEEF), hex4(0x00A0)] == ["0000", "beef", "00a0"]


@given(blocks_of)
def test_merkle_tree_holds_the_hashes_of_what_is_below(blocks):
    tree = MerkleTree(Tracer.none(), "tree", blocks)
    seen: list = []
    height = check_merkle_tree(tree, tree.root, blocks, seen)
    assert seen == tree.leaves and len(seen) == len(blocks)
    assert tree.root.peek() == model_root(blocks)
    assert 2**height >= len(blocks) > 2**height // 2  # as shallow as a tree over this many blocks can be


@given(blocks_of, st.data())
def test_merkle_proof_leads_to_the_root_for_the_right_block_only(blocks, data):
    tree = MerkleTree(Tracer.none(), "tree", blocks)
    index = data.draw(st.integers(0, len(blocks) - 1))
    proof = tree.prove(index)
    assert len(proof) <= (len(blocks) - 1).bit_length()  # one hash for each level at most
    assert tree.verify(index, blocks[index], proof)
    for claimed in [data.draw(st.text(alphabet="abc012 ", max_size=5)), blocks[data.draw(st.integers(0, len(blocks) - 1))]]:
        # Recompute the path independently from the claimed block and the hashes in the proof.
        current = folded(b"\x00" + claimed.encode("ascii"))
        for sibling, on_left in proof:
            pair = (sibling.peek(), current) if on_left else (current, sibling.peek())
            current = folded(bytes([1, pair[0] >> 8, pair[0] & 255, pair[1] >> 8, pair[1] & 255]))
        assert tree.verify(index, claimed, proof) == (current == model_root(blocks))
        if hash_block(claimed) == hash_block(blocks[index]):
            assert tree.verify(index, claimed, proof)


@given(blocks_of, st.data())
def test_merkle_trees_differ_exactly_where_the_hashes_part(blocks, data):
    changed = list(blocks)
    for _ in range(data.draw(st.integers(0, 3))):
        changed[data.draw(st.integers(0, len(blocks) - 1))] = data.draw(st.text(alphabet="abc012 ", max_size=5))
    tree = MerkleTree(Tracer.none(), "tree", blocks)
    other = MerkleTree(Tracer.none(), "copy", changed)
    found = tree.differences(other)
    assert found == sorted(set(found))
    for index in range(len(blocks)):
        # A block is reported exactly when the hashes differ at its leaf and at every node above it.
        mine, theirs = tree.leaves[index], other.leaves[index]
        differs_all_the_way = True
        while mine is not None:
            differs_all_the_way = differs_all_the_way and mine.peek() != theirs.peek()
            mine, theirs = tree.parents[mine.id], other.parents[theirs.id]
        assert (index in found) == differs_all_the_way
        if index in found:
            assert blocks[index] != changed[index]
    # Equal trees are settled at the roots; one differing block costs two nodes on each level below the root.
    if not found:
        assert tree.compared == 1 or tree.root.peek() != other.root.peek()
    height = (len(blocks) - 1).bit_length()
    assert tree.compared <= 1 + 2 * height * max(1, len(found))
