// Hash array mapped trie: a persistent map. A key's hash is used two bits at a time, one pair per
// level of the tree, to choose one of four slots. A node stores only the children it has, in slot order,
// and a four-bit bitmap that says which slots those are: the child for a slot is found by counting the
// filled slots before it. Nodes are never changed. An insert copies the nodes on one path from the root
// and shares everything else, so an older version stays valid for as long as its root is kept.
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kBits = 2;    // hash bits used per level
constexpr int kFan = 4;     // slots per node: two bits choose one of four
constexpr int kLevels = 4;  // the 8-bit hash is used up after four levels
enum Kind { kBranch, kLeaf, kClash };  // the kinds of node

// The 32-bit FNV-1a hash of an ASCII string.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (char ch : text) {
    h ^= static_cast<std::uint32_t>(static_cast<unsigned char>(ch));
    h *= 16777619u;
  }
  return h;
}

// The low eight bits of the hash: short, so that a path can be read and full collisions are easy to find.
int short_hash(const std::string& key) { return static_cast<int>(fnv1a(key) % 256u); }

// The two bits of the hash that choose a slot at this level: the lowest pair at the root.
int slot_of(int h, int level) { return (h >> (kBits * level)) % kFan; }

// How many bits are 1.
int popcount(int bits) {
  int count = 0;
  while (bits > 0) {
    count += bits % 2;
    bits /= 2;
  }
  return count;
}

// The bitmap as four digits, slot 0 on the left, in the order the children are drawn.
std::string bitmap_text(int bitmap) {
  std::string text;
  for (int slot = 0; slot < kFan; slot++) text += (bitmap >> slot & 1) ? '1' : '0';
  return text;
}

// The slots a hash chooses, level by level.
std::string slots_text(int h) {
  std::string text;
  for (int level = 0; level < kLevels; level++) {
    if (level > 0) text += "-";
    text += std::to_string(slot_of(h, level));
  }
  return text;
}

// A map from short strings to integers, with every saved version still readable.
class Hamt {
 public:
  explicit Hamt(Tracer& t) : t_(&t), nodes_(t.nodes("trie", "tree")) {
    root_ = branch(0, {});
    nodes_.pointer("root", root_);
  }

  // Make a new version in which the key maps to the value. The old root is untouched.
  void insert(const std::string& key, int value) {
    clear_marks();
    TracedNode* old = root_;
    const int first_new = static_cast<int>(kind_.size());  // nodes numbered from here on are made by this insert
    root_ = put(old, key, value, short_hash(key), 0);
    nodes_.pointer("root", root_);
    release(old);
    if (std::find(saved_.begin(), saved_.end(), old) != saved_.end()) {
      const std::vector<TracedNode*> copies = marked_;
      for (TracedNode* copy : copies) {
        for (TracedNode* child : copy->children()) {
          if (child->id() < first_new) mark(child, "tree");  // the old version has this subtree too
        }
      }
    }
  }

  // Keep the current version. Returns its number, counting from 1.
  int save() {
    saved_.push_back(root_);
    nodes_.pointer("v" + std::to_string(saved_.size()), root_);
    return static_cast<int>(saved_.size());
  }

  // The value of the key in a saved version, or in the current one (version 0). Nothing if it has none.
  std::optional<int> get(const std::string& key, int version = 0) {
    clear_marks();
    const int h = short_hash(key);
    TracedNode* node = version == 0 ? root_ : saved_[static_cast<std::size_t>(version - 1)];
    int level = 0;
    while (kind_of(node) == kBranch) {
      nodes_.pointer("cur", node);
      const int slot = slot_of(h, level);
      const int bitmap = bitmap_[static_cast<std::size_t>(node->id())];
      const int bit = 1 << slot;
      if ((bitmap & bit) == 0) {
        mark(node, "target");
        t_->note("Slot " + std::to_string(slot) + " of bitmap " + bitmap_text(bitmap) +
                 " is 0: no key whose hash goes this way is stored");
        nodes_.drop("cur");
        return std::nullopt;
      }
      const int index = popcount(bitmap & (bit - 1));
      t_->note("Slot " + std::to_string(slot) + " of bitmap " + bitmap_text(bitmap) + " is 1, with " +
               std::to_string(index) + " filled before it: follow child " + std::to_string(index));
      node = node->child_at(index);
      level++;
    }
    nodes_.pointer("cur", node);
    std::vector<TracedNode*> entries;
    if (kind_of(node) == kLeaf) {
      entries.push_back(node);
    } else {
      entries = node->children();
    }
    std::optional<int> found;
    for (TracedNode* entry : entries) {
      if (!found && key_of(entry) == key) {
        mark(entry, "path");
        found = entry->value();
      }
    }
    if (!found) {
      mark(node, "target");
      t_->note("The hash leads here, but the key stored here is not \"" + key + "\"");
    }
    nodes_.drop("cur");
    return found;
  }

 private:
  int kind_of(const TracedNode* node) const { return kind_[static_cast<std::size_t>(node->id())]; }
  const std::string& key_of(const TracedNode* node) const { return key_[static_cast<std::size_t>(node->id())]; }

  TracedNode* enrol(TracedNode* node, int kind, int bitmap, const std::string& key) {
    kind_.push_back(kind);
    bitmap_.push_back(bitmap);
    key_.push_back(key);
    mark(node, "frontier");
    return node;
  }

  // A new node with a child for each 1 in the bitmap, in slot order.
  TracedNode* branch(int bitmap, const std::vector<TracedNode*>& children) {
    TracedNode* node = nodes_.create(bitmap, bitmap_text(bitmap));
    node->set_children(children);
    return enrol(node, kBranch, bitmap, "");
  }

  TracedNode* leaf(const std::string& key, int value) {
    TracedNode* node = nodes_.create(value, key);
    node->note(std::to_string(value));
    return enrol(node, kLeaf, 0, key);
  }

  // A node for keys whose whole hashes are equal: a plain list, searched key by key.
  TracedNode* clash(const std::vector<TracedNode*>& entries) {
    TracedNode* node = nodes_.create(0, "same");
    node->set_children(entries);
    return enrol(node, kClash, 0, "");
  }

  // A copy of the branch `node`, which is at `level`, with the key added or replaced below it.
  TracedNode* put(TracedNode* node, const std::string& key, int value, int h, int level) {
    const int bitmap = bitmap_[static_cast<std::size_t>(node->id())];
    const int bit = 1 << slot_of(h, level);
    const int index = popcount(bitmap & (bit - 1));  // the filled slots before this one
    std::vector<TracedNode*> children = node->children();
    if ((bitmap & bit) == 0) {
      TracedNode* added = leaf(key, value);
      children.insert(children.begin() + index, added);
      return branch(bitmap | bit, children);
    }
    TracedNode* child = children[static_cast<std::size_t>(index)];
    TracedNode* replacement = nullptr;
    if (kind_of(child) == kBranch) {
      replacement = put(child, key, value, h, level + 1);
    } else if (kind_of(child) == kLeaf) {
      TracedNode* added = leaf(key, value);
      if (key_of(child) == key) {
        replacement = added;
      } else {
        replacement = split(child, added, level + 1);
      }
    } else {
      std::vector<TracedNode*> entries;
      for (TracedNode* entry : child->children()) {
        if (key_of(entry) != key) entries.push_back(entry);
      }
      TracedNode* added = leaf(key, value);
      entries.push_back(added);
      replacement = clash(entries);
    }
    children[static_cast<std::size_t>(index)] = replacement;
    return branch(bitmap, children);
  }

  // A subtree for two leaves whose hashes agree on every level above `level`: branch until they part.
  TracedNode* split(TracedNode* old, TracedNode* fresh, int level) {
    if (level == kLevels) return clash({old, fresh});
    const int a = slot_of(short_hash(key_of(old)), level);
    const int b = slot_of(short_hash(key_of(fresh)), level);
    if (a == b) {
      TracedNode* below = split(old, fresh, level + 1);
      return branch(1 << a, {below});
    }
    if (a < b) return branch((1 << a) | (1 << b), {old, fresh});
    return branch((1 << a) | (1 << b), {fresh, old});
  }

  void reach(const TracedNode* node, std::vector<bool>& live) const {
    const std::size_t id = static_cast<std::size_t>(node->id());
    if (!live[id]) {
      live[id] = true;
      for (const TracedNode* child : node->children()) reach(child, live);
    }
  }

  // Free the nodes of a replaced root that no kept version and no newer root can reach.
  void release(TracedNode* old) {
    std::vector<bool> live(kind_.size(), false);
    reach(root_, live);
    for (const TracedNode* root : saved_) reach(root, live);
    sweep(old, live);
  }

  void sweep(TracedNode* node, std::vector<bool>& live) {
    const std::size_t id = static_cast<std::size_t>(node->id());
    if (!live[id]) {
      live[id] = true;  // freed: not to be visited again
      nodes_.free(node);
      for (TracedNode* child : node->children()) sweep(child, live);
    }
  }

  void mark(TracedNode* node, const std::string& state) {
    node->mark(state);
    marked_.push_back(node);
  }

  void clear_marks() {
    for (TracedNode* node : marked_) node->mark("idle");
    marked_.clear();
  }

  Tracer* t_;
  TracedNodes nodes_;
  std::vector<int> kind_;  // by node number
  std::vector<int> bitmap_;
  std::vector<std::string> key_;
  std::vector<TracedNode*> marked_;
  std::vector<TracedNode*> saved_;  // the roots of the versions that are kept
  TracedNode* root_ = nullptr;
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "New node");
  t.legend("tree", "Shared with the saved version");
  t.legend("path", "Found");
  t.legend("target", "Miss decided here");
  Hamt hamt(t);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& kind = operation[0].as_string();
    if (kind == "insert") {
      const std::string& key = operation[1].as_string();
      const int value = static_cast<int>(operation[2].as_int());
      t.note("Insert \"" + key + "\" = " + std::to_string(value) + ". Its hash chooses slots " +
             slots_text(short_hash(key)) + ", one per level");
      hamt.insert(key, value);
    } else if (kind == "save") {
      const int version = hamt.save();
      t.note("Keep this version as v" + std::to_string(version) +
             ": from now on its nodes may be shared but never changed or freed");
    } else if (kind == "get") {
      const std::string& key = operation[1].as_string();
      const int version = operation.size() > 2 ? static_cast<int>(operation[2].as_int()) : 0;
      const std::string where = version > 0 ? "v" + std::to_string(version) : "the current version";
      t.note("Look up \"" + key + "\" in " + where + ". Its hash chooses slots " + slots_text(short_hash(key)));
      const std::optional<int> value = hamt.get(key, version);
      const std::string name = "\"" + key + "\" in " + where;
      if (value) {
        t.set(name, *value);
      } else {
        t.set(name, "none");
      }
    }
  }
}

ALGOVIZ_TOPIC("hashing/hash-array-mapped-trie", run)

}  // namespace
