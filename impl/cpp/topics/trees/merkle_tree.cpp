// A Merkle tree: a tree of hashes over a list of data blocks, whose root stands for all of them.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::int64_t kOffset = 2166136261;  // where the 32-bit FNV-1a hash starts
const std::int64_t kPrime = 16777619;  // what it multiplies by after every byte
const std::int64_t kLeaf = 0;  // the first byte hashed for a block
const std::int64_t kInner = 1;  // the first byte hashed for a pair of hashes
const std::string kHex = "0123456789abcdef";

// One step of FNV-1a: fold one byte into a 32-bit state. The product stays below 2^57.
std::int64_t mix(std::int64_t state, std::int64_t byte) { return ((state ^ byte) * kPrime) & 0xFFFFFFFF; }

// Fold a 32-bit state into the 16 bits that this tree stores and shows.
int fold(std::int64_t state) { return static_cast<int>((state >> 16) ^ (state & 0xFFFF)); }

// The hash of a data block: a string of ASCII characters.
int hash_block(const std::string& block) {
  std::int64_t state = mix(kOffset, kLeaf);
  for (char letter : block) {
    state = mix(state, static_cast<unsigned char>(letter));
  }
  return fold(state);
}

// The hash of two hashes, in this order.
int hash_pair(int left, int right) {
  std::int64_t state = mix(kOffset, kInner);
  state = mix(state, left >> 8);
  state = mix(state, left & 0xFF);
  state = mix(state, right >> 8);
  state = mix(state, right & 0xFF);
  return fold(state);
}

// A 16-bit hash as four hexadecimal digits.
std::string hex4(int value) {
  std::string text;
  text += kHex[static_cast<std::size_t>((value >> 12) & 15)];
  text += kHex[static_cast<std::size_t>((value >> 8) & 15)];
  text += kHex[static_cast<std::size_t>((value >> 4) & 15)];
  text += kHex[static_cast<std::size_t>(value & 15)];
  return text;
}

// One step of an inclusion proof: a sibling, and whether it is on the left.
struct Step {
  TracedNode* sibling;
  bool on_left;
};

// A hash tree over a fixed list of blocks. Every leaf holds the hash of a block, every other node the hash of its two children.
//
// A node over n > 1 blocks puts the largest power of two below n on its left and the rest
// on its right. A block left over at the end of a level is therefore not paired with a
// copy of itself: it moves up unchanged until it has a partner.
class MerkleTree {
 public:
  MerkleTree(Tracer& t, const std::string& id, const std::vector<std::string>& blocks)
      : t_(t), nodes_(t.nodes(id, "tree")) {
    root_ = build(blocks, 0, static_cast<int>(blocks.size()));
    nodes_.pointer("root", root_);
  }

  TracedNode* root() const { return root_; }

  // The inclusion proof for block `index`: the sibling at every level from its leaf up to the root.
  //
  // Each step also says whether the sibling is on the left. The proof holds one hash for
  // each level, however many blocks there are.
  std::vector<Step> prove(int index) {
    clear_marks();
    t_.note("Prove that block " + std::to_string(index) +
            " is in the tree: collect the sibling of every node on the way up");
    std::vector<Step> proof;
    std::string shown;
    TracedNode* node = leaves_[static_cast<std::size_t>(index)];
    mark(node, "target");
    while (node != root_) {
      TracedNode* above = parents_[node->id()];
      bool on_left = above->right() == node;
      TracedNode* sibling = on_left ? above->left() : above->right();
      mark(sibling, "frontier");
      proof.push_back({sibling, on_left});
      shown += std::string(shown.empty() ? "" : ", ") + (on_left ? "left " : "right ") + hex4(sibling->peek());
      t_.set("proof", shown);
      node = above;
      mark(node, "path");
    }
    return proof;
  }

  // Does `block` with this proof lead to the root?
  //
  // The answer comes from the block, the proof hashes and the root hash only. `index` is
  // used just to show the verdict on the leaf that the proof was made for.
  bool verify(int index, const std::string& block, const std::vector<Step>& proof) {
    t_.note("Verify \"" + block + "\": hash it, then combine with each proof hash in turn");
    int current = hash_block(block);
    t_.set("hash", hex4(current));
    for (const Step& step : proof) {
      int other = step.sibling->value();
      current = step.on_left ? hash_pair(other, current) : hash_pair(current, other);
      t_.set("hash", hex4(current));
    }
    int expected = root_->value();
    bool accepted = current == expected;
    if (accepted) {
      t_.note(hex4(current) + " is the root: \"" + block + "\" is the block that was hashed into the tree");
      mark(leaves_[static_cast<std::size_t>(index)], "done");
    } else {
      t_.note(hex4(current) + " is not the root " + hex4(expected) + ": \"" + block +
              "\" is not what was hashed into the tree");
      mark(leaves_[static_cast<std::size_t>(index)], "rejected");
    }
    return accepted;
  }

  // The numbers of the blocks in which a tree over equally many blocks differs from this one.
  std::vector<int> differences(MerkleTree& other) {
    clear_marks();
    t_.note("Compare the two trees from the roots down: equal hashes mean equal blocks below");
    std::vector<int> found;
    compared_ = 0;
    compare(root_, other.root_, 0, found);
    return found;
  }

 private:
  // Build the subtree over `count` blocks starting at block `first`. Returns its top node.
  TracedNode* build(const std::vector<std::string>& blocks, int first, int count) {
    if (count == 1) {
      const std::string& block = blocks[static_cast<std::size_t>(first)];
      TracedNode* leaf = create(hash_block(block), 1);
      leaf->note(block);
      leaves_.push_back(leaf);
      return leaf;
    }
    int half = 1;
    while (half * 2 < count) {
      half *= 2;
    }
    TracedNode* left = build(blocks, first, half);
    TracedNode* right = build(blocks, first + half, count - half);
    if (count - half < half) {
      t_.note("The left side takes " + std::to_string(half) + " of these " + std::to_string(count) +
              " blocks and the right side the other " + std::to_string(count - half) +
              ": the shorter subtree is paired as it is, not padded with copies");
    }
    int left_hash = left->value();
    int right_hash = right->value();
    TracedNode* top = create(hash_pair(left_hash, right_hash), count);
    top->set_right(right);
    top->set_left(left);
    parents_[left->id()] = top;
    parents_[right->id()] = top;
    return top;
  }

  // Compare two nodes in the same place in the two trees, over the blocks from `first` on.
  void compare(TracedNode* mine, TracedNode* theirs, int first, std::vector<int>& found) {
    int my_hash = mine->value();
    int their_hash = theirs->value();
    ++compared_;
    t_.set("compared", compared_);
    if (my_hash == their_hash) {
      // Everything below is the same: there is nothing to look for here.
      mark(mine, "rejected");
      theirs->mark("rejected");
      return;
    }
    TracedNode* left = mine->left();
    if (left == nullptr) {
      mark(mine, "target");
      theirs->mark("target");
      found.push_back(first);
      t_.note("Block " + std::to_string(first) + " differs");
      return;
    }
    mark(mine, "path");
    theirs->mark("path");
    compare(left, theirs->left(), first, found);
    compare(mine->right(), theirs->right(), first + sizes_[left->id()], found);
  }

  // A new node that holds a hash and stands over `size` blocks.
  TracedNode* create(int value, int size) {
    parents_.push_back(nullptr);
    sizes_.push_back(size);
    return nodes_.create(value, hex4(value));
  }

  // Mark a node until the next operation clears it.
  void mark(TracedNode* node, const std::string& state) {
    node->mark(state);
    if (std::find(marked_.begin(), marked_.end(), node) == marked_.end()) {
      marked_.push_back(node);
    }
  }

  // Remove the marks the last operation left.
  void clear_marks() {
    for (TracedNode* node : marked_) {
      node->mark("idle");
    }
    marked_.clear();
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<TracedNode*> leaves_;  // the leaf of each block, by block number
  std::vector<TracedNode*> parents_;  // by node id
  std::vector<int> sizes_;  // how many blocks lie under each node, by node id
  std::vector<TracedNode*> marked_;  // nodes still marked by the last operation
  int compared_ = 0;  // how many pairs of nodes the last comparison of two trees looked at
};

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> values;
  for (const Json& item : list.as_array()) {
    values.push_back(item.as_string());
  }
  return values;
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> blocks = strings(input["blocks"]);
  MerkleTree tree(t, "tree", blocks);
  t.set("root", hex4(tree.root()->peek()));
  int proved = 0;  // the block that the last proof was made for
  std::vector<Step> proof;
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "prove") {
      proved = static_cast<int>(operation[1].as_int());
      proof = tree.prove(proved);
    } else if (name == "verify") {
      tree.verify(proved, operation[1].as_string(), proof);
    }
  }
  // A second tree over as many blocks, to be compared with the first.
  std::vector<std::string> copy = strings(input["copy"]);
  if (copy.size() == blocks.size()) {
    MerkleTree other(t, "copy", copy);
    tree.differences(other);
  }
}

ALGOVIZ_TOPIC("trees/merkle-tree", run)

}  // namespace
