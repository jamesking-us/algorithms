// Merkle tree sync: two machines each hold a copy of the same set of files and want to find the files
// that differ without sending them all. Each side summarises its copy as a tree of hashes: a leaf is the
// hash of one file, and every node above is the hash of its two children. Compare the roots; where two
// hashes are equal everything below is equal and is skipped, and where they differ the comparison moves
// down to the children, until it reaches the files that differ.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (const char ch : text) {
    h ^= static_cast<unsigned char>(ch);
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
int fold16(std::uint32_t h) { return static_cast<int>((h >> 16) ^ (h % 65536)); }

// A 16-bit hash as four hexadecimal digits.
std::string hex4(int h) {
  const std::string digits = "0123456789abcdef";
  std::string out;
  for (int shift = 12; shift >= 0; shift -= 4) out += digits[static_cast<std::size_t>((h >> shift) % 16)];
  return out;
}

std::size_t at(int i) { return static_cast<std::size_t>(i); }

// A hash tree over the slots of a fixed list of file names. The shape depends only on the number of
// names, so two machines that agree on the names build trees whose nodes correspond one to one. Nodes
// are numbered in the order they are finished: children before their parent, the root last.
class HashTree {
 public:
  HashTree(const std::vector<std::string>& names, const std::vector<std::string>& contents) {
    root_ = build(names, contents, 0, static_cast<int>(names.size()));
  }

  int root() const { return root_; }
  int size() const { return static_cast<int>(hash_.size()); }
  int hash(int node) const { return hash_[at(node)]; }
  int left(int node) const { return left_[at(node)]; }  // the children of a node, or -1 for a leaf
  int right(int node) const { return right_[at(node)]; }
  int file(int node) const { return file_[at(node)]; }  // the first file under a node: for a leaf, its own

 private:
  // Build the subtree over `count` files starting at file `first`. Return its top node.
  int build(const std::vector<std::string>& names, const std::vector<std::string>& contents, int first, int count) {
    if (count == 1) {
      // A leaf hashes the name with the content; a file that is absent has empty content.
      return add(fold16(fnv1a(names[at(first)] + "=" + contents[at(first)])), -1, -1, first);
    }
    const int half = (count + 1) / 2;
    const int left = build(names, contents, first, half);
    const int right = build(names, contents, first + half, count - half);
    return add(fold16(fnv1a(hex4(hash_[at(left)]) + hex4(hash_[at(right)]))), left, right, first);
  }

  int add(int h, int left, int right, int file) {
    hash_.push_back(h);
    left_.push_back(left);
    right_.push_back(right);
    file_.push_back(file);
    return static_cast<int>(hash_.size()) - 1;
  }

  std::vector<int> hash_;
  std::vector<int> left_;
  std::vector<int> right_;
  std::vector<int> file_;
  int root_ = -1;
};

// Draw a tree: one traced node per tree node, showing its hash, with the file name under a leaf.
std::vector<TracedNode*> draw(const HashTree& tree, const std::vector<std::string>& names, TracedNodes& nodes) {
  std::vector<TracedNode*> picture;
  for (int k = 0; k < tree.size(); k++) {
    TracedNode* node = nodes.create(tree.hash(k), hex4(tree.hash(k)));
    if (tree.left(k) < 0) {
      node->note(names[at(tree.file(k))]);
    } else {
      node->set_left(picture[at(tree.left(k))]);
      node->set_right(picture[at(tree.right(k))]);
    }
    picture.push_back(node);
  }
  return picture;
}

class Sync {
 public:
  Sync(const HashTree& ours, const HashTree& theirs, const std::vector<TracedNode*>& picture, Tracer& t)
      : ours_(ours), theirs_(theirs), picture_(picture), t_(t) {}

  int compared() const { return compared_; }
  const std::vector<int>& differing() const { return differing_; }

  // Compare one node of our tree with the same node of theirs, and go down only if they differ.
  void compare(int node) {
    const int mine = picture_[at(node)]->value();
    const int yours = theirs_.hash(node);  // in a real sync this is one request to the other machine
    compared_++;
    t_.set("their hash", hex4(yours));
    t_.set("hashes compared", compared_);
    if (mine == yours) {
      picture_[at(node)]->mark("done");  // everything below is the same: skip it
    } else if (ours_.left(node) < 0) {
      picture_[at(node)]->mark("target");
      differing_.push_back(ours_.file(node));
    } else {
      picture_[at(node)]->mark("path");
      compare(ours_.left(node));
      compare(ours_.right(node));
    }
  }

 private:
  const HashTree& ours_;
  const HashTree& theirs_;
  const std::vector<TracedNode*>& picture_;
  Tracer& t_;
  int compared_ = 0;  // how many hashes have been asked for and compared
  std::vector<int> differing_;  // the files found to differ
};

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_string());
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Same hash: skip everything below");
  t.legend("path", "Hashes differ: look below");
  t.legend("target", "This file differs");
  const std::vector<std::string> names = strings(input["names"]);
  const std::vector<std::string> our_files = strings(input["ours"]);
  const std::vector<std::string> their_files = strings(input["theirs"]);
  const HashTree ours(names, our_files);
  const HashTree theirs(names, their_files);
  TracedNodes nodes = t.nodes("our tree", "tree");
  const std::vector<TracedNode*> picture = draw(ours, names, nodes);
  Sync sync(ours, theirs, picture, t);
  sync.compare(ours.root());
  const std::string files = std::to_string(names.size());
  if (sync.differing().empty()) {
    t.note("The roots are equal, so all " + files + " files are: one comparison instead of " + files);
    return;
  }
  std::string found;
  for (const int file : sync.differing()) {
    if (our_files[at(file)].empty()) {
      t.note("File " + names[at(file)] + " exists only on their side: fetch it");
    } else if (their_files[at(file)].empty()) {
      t.note("File " + names[at(file)] + " exists only on our side: send it");
    }
    found += (found.empty() ? "" : ", ") + names[at(file)];
  }
  t.note(std::to_string(sync.compared()) + " hashes compared to find " + std::to_string(sync.differing().size()) +
         " of " + files + " files that differ (" + found + "). Comparing the hash of every file takes " + files);
}

ALGOVIZ_TOPIC("developer-tools/merkle-tree-sync", run)

}  // namespace
