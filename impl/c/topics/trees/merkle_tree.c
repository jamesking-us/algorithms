// A Merkle tree: a tree of hashes over a list of data blocks, whose root stands for all of them.
#include <stdint.h>

#include "algoviz/topic.h"

static const int64_t OFFSET = 2166136261;  // where the 32-bit FNV-1a hash starts
static const int64_t PRIME = 16777619;  // what it multiplies by after every byte
static const int64_t LEAF = 0;  // the first byte hashed for a block
static const int64_t INNER = 1;  // the first byte hashed for a pair of hashes
static const char HEX[] = "0123456789abcdef";

typedef AV_VEC(AvNode *) NodeList;

// One step of FNV-1a: fold one byte into a 32-bit state. The product stays below 2^57.
static int64_t mix(int64_t state, int64_t byte) { return ((state ^ byte) * PRIME) & 0xFFFFFFFF; }

// Fold a 32-bit state into the 16 bits that this tree stores and shows.
static int fold(int64_t state) { return (int)((state >> 16) ^ (state & 0xFFFF)); }

// The hash of a data block: a string of ASCII characters.
static int hash_block(const char *block) {
  int64_t state = mix(OFFSET, LEAF);
  for (const char *letter = block; *letter != '\0'; letter++) {
    state = mix(state, (unsigned char)*letter);
  }
  return fold(state);
}

// The hash of two hashes, in this order.
static int hash_pair(int left, int right) {
  int64_t state = mix(OFFSET, INNER);
  state = mix(state, left >> 8);
  state = mix(state, left & 0xFF);
  state = mix(state, right >> 8);
  state = mix(state, right & 0xFF);
  return fold(state);
}

// A 16-bit hash as four hexadecimal digits.
static const char *hex4(int value) {
  return av_format("%c%c%c%c", HEX[(value >> 12) & 15], HEX[(value >> 8) & 15], HEX[(value >> 4) & 15], HEX[value & 15]);
}

// One step of an inclusion proof: a sibling, and whether it is on the left.
typedef struct {
  AvNode *sibling;
  bool on_left;
} Step;

typedef AV_VEC(Step) Proof;

// A hash tree over a fixed list of blocks. Every leaf holds the hash of a block, every other node the hash of its two children.
//
// A node over n > 1 blocks puts the largest power of two below n on its left and the rest
// on its right. A block left over at the end of a level is therefore not paired with a
// copy of itself: it moves up unchanged until it has a partner.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  NodeList leaves;   // the leaf of each block, by block number
  NodeList parents;  // by node id
  AvInts sizes;      // how many blocks lie under each node, by node id
  NodeList marked;   // nodes still marked by the last operation
  int compared;      // how many pairs of nodes the last comparison of two trees looked at
} MerkleTree;

// A new node that holds a hash and stands over `size` blocks.
static AvNode *create(MerkleTree *tree, int value, int size) {
  av_push(&tree->parents, NULL);
  av_push(&tree->sizes, size);
  return av_nodes_create_label(tree->nodes, value, hex4(value));
}

// Mark a node until the next operation clears it.
static void mark(MerkleTree *tree, AvNode *node, const char *state) {
  av_node_mark(node, state);
  bool known = false;
  for (int k = 0; k < tree->marked.len; k++) {
    if (tree->marked.items[k] == node) known = true;
  }
  if (!known) {
    av_push(&tree->marked, node);
  }
}

// Remove the marks the last operation left.
static void clear_marks(MerkleTree *tree) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_node_mark(tree->marked.items[k], "idle");
  }
  tree->marked.len = 0;
}

// Build the subtree over `count` blocks starting at block `first`. Returns its top node.
static AvNode *build(MerkleTree *tree, const char *const *blocks, int first, int count) {
  if (count == 1) {
    const char *block = blocks[first];
    AvNode *leaf = create(tree, hash_block(block), 1);
    av_node_note(leaf, block);
    av_push(&tree->leaves, leaf);
    return leaf;
  }
  int half = 1;
  while (half * 2 < count) {
    half *= 2;
  }
  AvNode *left = build(tree, blocks, first, half);
  AvNode *right = build(tree, blocks, first + half, count - half);
  if (count - half < half) {
    av_notef(tree->t,
             "The left side takes %d of these %d blocks and the right side the other %d: the shorter subtree is paired as it is, not padded with copies",
             half, count, count - half);
  }
  int left_hash = av_node_value(left);
  int right_hash = av_node_value(right);
  AvNode *top = create(tree, hash_pair(left_hash, right_hash), count);
  av_node_set_right(top, right);
  av_node_set_left(top, left);
  tree->parents.items[av_node_id(left)] = top;
  tree->parents.items[av_node_id(right)] = top;
  return top;
}

static MerkleTree merkle_tree_new(AvTracer *t, const char *id, const char *const *blocks, int n) {
  MerkleTree tree = {t, av_nodes(t, id, "tree"), NULL, {0}, {0}, {0}, {0}, 0};
  tree.root = build(&tree, blocks, 0, n);
  av_nodes_pointer(tree.nodes, "root", tree.root);
  return tree;
}

// The inclusion proof for block `index`: the sibling at every level from its leaf up to the root.
//
// Each step also says whether the sibling is on the left. The proof holds one hash for
// each level, however many blocks there are.
static Proof prove(MerkleTree *tree, int index) {
  clear_marks(tree);
  av_notef(tree->t, "Prove that block %d is in the tree: collect the sibling of every node on the way up", index);
  Proof proof = {0};
  const char *shown = "";
  AvNode *node = tree->leaves.items[index];
  mark(tree, node, "target");
  while (node != tree->root) {
    AvNode *above = tree->parents.items[av_node_id(node)];
    bool on_left = av_node_right(above) == node;
    AvNode *sibling = on_left ? av_node_left(above) : av_node_right(above);
    mark(tree, sibling, "frontier");
    av_push(&proof, (Step){sibling, on_left});
    shown = av_format("%s%s%s%s", shown, shown[0] == '\0' ? "" : ", ", on_left ? "left " : "right ",
                      hex4(av_node_peek(sibling)));
    av_set(tree->t, "proof", av_str(shown));
    node = above;
    mark(tree, node, "path");
  }
  return proof;
}

// Does `block` with this proof lead to the root?
//
// The answer comes from the block, the proof hashes and the root hash only. `index` is
// used just to show the verdict on the leaf that the proof was made for.
static bool verify(MerkleTree *tree, int index, const char *block, const Proof *proof) {
  av_notef(tree->t, "Verify \"%s\": hash it, then combine with each proof hash in turn", block);
  int current = hash_block(block);
  av_set(tree->t, "hash", av_str(hex4(current)));
  for (int k = 0; k < proof->len; k++) {
    const Step step = proof->items[k];
    int other = av_node_value(step.sibling);
    current = step.on_left ? hash_pair(other, current) : hash_pair(current, other);
    av_set(tree->t, "hash", av_str(hex4(current)));
  }
  int expected = av_node_value(tree->root);
  bool accepted = current == expected;
  if (accepted) {
    av_notef(tree->t, "%s is the root: \"%s\" is the block that was hashed into the tree", hex4(current), block);
    mark(tree, tree->leaves.items[index], "done");
  } else {
    av_notef(tree->t, "%s is not the root %s: \"%s\" is not what was hashed into the tree", hex4(current),
             hex4(expected), block);
    mark(tree, tree->leaves.items[index], "rejected");
  }
  return accepted;
}

// Compare two nodes in the same place in the two trees, over the blocks from `first` on.
static void compare(MerkleTree *tree, AvNode *mine, AvNode *theirs, int first, AvInts *found) {
  int my_hash = av_node_value(mine);
  int their_hash = av_node_value(theirs);
  ++tree->compared;
  av_set(tree->t, "compared", av_int(tree->compared));
  if (my_hash == their_hash) {
    // Everything below is the same: there is nothing to look for here.
    mark(tree, mine, "rejected");
    av_node_mark(theirs, "rejected");
    return;
  }
  AvNode *left = av_node_left(mine);
  if (left == NULL) {
    mark(tree, mine, "target");
    av_node_mark(theirs, "target");
    av_push(found, first);
    av_notef(tree->t, "Block %d differs", first);
    return;
  }
  mark(tree, mine, "path");
  av_node_mark(theirs, "path");
  compare(tree, left, av_node_left(theirs), first, found);
  compare(tree, av_node_right(mine), av_node_right(theirs), first + tree->sizes.items[av_node_id(left)], found);
}

// The numbers of the blocks in which a tree over equally many blocks differs from this one.
static AvInts differences(MerkleTree *tree, MerkleTree *other) {
  clear_marks(tree);
  av_note(tree->t, "Compare the two trees from the roots down: equal hashes mean equal blocks below");
  AvInts found = {0};
  tree->compared = 0;
  compare(tree, tree->root, other->root, 0, &found);
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  const char **blocks = av_as_strs(av_get(input, "blocks"));
  int n = av_len(av_get(input, "blocks"));
  MerkleTree tree = merkle_tree_new(t, "tree", blocks, n);
  av_set(t, "root", av_str(hex4(av_node_peek(tree.root))));
  int proved = 0;  // the block that the last proof was made for
  Proof proof = {0};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "prove") == 0) {
      proved = (int)av_at_int(operation, 1);
      proof = prove(&tree, proved);
    } else if (strcmp(name, "verify") == 0) {
      verify(&tree, proved, av_at_str(operation, 1), &proof);
    }
  }
  // A second tree over as many blocks, to be compared with the first.
  const char **copy = av_as_strs(av_get(input, "copy"));
  if (av_len(av_get(input, "copy")) == n) {
    MerkleTree other = merkle_tree_new(t, "copy", copy, n);
    differences(&tree, &other);
  }
}

ALGOVIZ_TOPIC("trees/merkle-tree", run);
