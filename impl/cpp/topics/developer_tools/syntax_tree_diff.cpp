// Syntax-tree diff: compare two versions of a program as trees, not as lines. First match what did
// not change: going down from the root of the old tree, a subtree that occurs unchanged in the new tree is
// matched whole, found by its hash. Then, going up from the leaves, match each remaining node with the
// node of the same kind that shares the largest part of its children. What the matching leaves over is
// the edit script: an unmatched node is an insert or a delete, a matched node with another name is an
// update, and a matched node in another place is a move.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::size_t at(int i) { return static_cast<std::size_t>(i); }

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = 2166136261u;
  for (const char ch : text) {
    h ^= static_cast<unsigned char>(ch);
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// A syntax tree. Each node has a kind (a call, a name, an assignment), a name that may be empty, and
// children in order. The hash of a node covers its whole subtree.
class Tree {
 public:
  explicit Tree(const Json& spec) {
    for (const Json& node : spec.as_array()) {
      parent.push_back(static_cast<int>(node[0].as_int()));  // every parent comes before its children
      kind.push_back(node[1].as_string());
      name.push_back(node[2].as_string());
    }
    children.resize(parent.size());
    for (int k = 1; k < size(); k++) children[at(parent[at(k)])].push_back(k);
    hash.assign(parent.size(), 0);
    for (int k = size() - 1; k >= 0; k--) {
      std::string text = kind[at(k)] + ":" + name[at(k)];
      for (const int child : children[at(k)]) text += "," + std::to_string(hash[at(child)]);
      hash[at(k)] = fnv1a(text);
    }
  }

  std::vector<int> parent;
  std::vector<std::string> kind;
  std::vector<std::string> name;
  std::vector<std::vector<int>> children;
  std::vector<std::uint32_t> hash;

  int size() const { return static_cast<int>(parent.size()); }
  int count(int k) const { return static_cast<int>(children[at(k)].size()); }  // how many children node k has
  const std::string& label(int k) const { return name[at(k)].empty() ? kind[at(k)] : name[at(k)]; }
};

std::vector<TracedNode*> draw(const Tree& tree, TracedNodes& nodes) {
  std::vector<TracedNode*> picture;
  for (int k = 0; k < tree.size(); k++) picture.push_back(nodes.create(k, tree.label(k)));
  for (int k = 0; k < tree.size(); k++) {
    if (tree.children[at(k)].empty()) continue;
    std::vector<TracedNode*> below;
    for (const int child : tree.children[at(k)]) below.push_back(picture[at(child)]);
    picture[at(k)]->set_children(below);
  }
  return picture;
}

// One step of the edit script: what is done, to which old node (or -1) and which new node (or -1).
struct Edit {
  std::string what;
  int a;
  int b;
};

class Diff {
 public:
  Diff(const Tree& old, const Tree& fresh, std::vector<TracedNode*> old_picture, std::vector<TracedNode*> new_picture,
       TracedGrid& script)
      : old_(&old), new_(&fresh), old_picture_(std::move(old_picture)), new_picture_(std::move(new_picture)),
        script_(&script), to_new_(at(old.size()), -1), to_old_(at(fresh.size()), -1) {}

  std::vector<Edit> run() {
    top_down(0);
    bottom_up(0);
    describe(0, to_old_[0] == 0);
    remove(0);
    return edits_;
  }

 private:
  void pair(int a, int b, const std::string& state) {
    to_new_[at(a)] = b;
    to_old_[at(b)] = a;
    old_picture_[at(a)]->mark(state);
    new_picture_[at(b)]->mark(state);
  }

  // Two identical subtrees: every node is matched with the node in the same place.
  void pair_subtrees(int a, int b) {
    pair(a, b, "done");
    for (int i = 0; i < old_->count(a); i++) pair_subtrees(old_->children[at(a)][at(i)], new_->children[at(b)][at(i)]);
  }

  // Is nothing in the subtree of new node b matched yet?
  bool untouched(int b) const {
    if (to_old_[at(b)] >= 0) return false;
    for (const int child : new_->children[at(b)]) {
      if (!untouched(child)) return false;
    }
    return true;
  }

  // Match the subtree of old node a whole if the new tree holds the same subtree, and look inside it if
  // not. A single leaf says too little to be matched this way, unless it is the root.
  void top_down(int a) {
    if (old_->count(a) > 0 || old_->parent[at(a)] < 0) {
      for (int b = 0; b < new_->size(); b++) {
        if (new_->hash[at(b)] == old_->hash[at(a)] && untouched(b)) {
          pair_subtrees(a, b);
          return;
        }
      }
    }
    for (const int child : old_->children[at(a)]) top_down(child);
  }

  // How many children of old node a have a counterpart among the children of new node b: the child they
  // are matched with, or an identical leaf that is still free.
  int common(int a, int b) const {
    std::vector<bool> taken(at(new_->count(b)), false);
    int count = 0;
    for (const int child : old_->children[at(a)]) {
      if (to_new_[at(child)] >= 0) {
        if (new_->parent[at(to_new_[at(child)])] == b) count++;
        continue;
      }
      for (int j = 0; j < new_->count(b); j++) {
        const int other = new_->children[at(b)][at(j)];
        if (!taken[at(j)] && to_old_[at(other)] < 0 && new_->hash[at(other)] == old_->hash[at(child)]) {
          taken[at(j)] = true;
          count++;
          break;
        }
      }
    }
    return count;
  }

  // Nodes a and b are matched. Pair off their children that are still free: first the identical ones,
  // then those of the same kind, in order, and so on down. A pair that is not identical will show up as
  // an update.
  void adopt(int a, int b) {
    for (const bool exact : {true, false}) {
      for (const int child : old_->children[at(a)]) {
        if (to_new_[at(child)] >= 0) continue;
        for (const int other : new_->children[at(b)]) {
          if (to_old_[at(other)] >= 0 || new_->kind[at(other)] != old_->kind[at(child)]) continue;
          if (exact && new_->hash[at(other)] != old_->hash[at(child)]) continue;
          pair(child, other, "visited");
          adopt(child, other);
          break;
        }
      }
    }
  }

  // After its children, match old node a with the free new node of the same kind that shares the largest
  // part of its children, if that is at least half.
  void bottom_up(int a) {
    for (const int child : old_->children[at(a)]) bottom_up(child);
    if (to_new_[at(a)] >= 0 || old_->count(a) == 0) return;
    const int mine = old_->count(a);
    int best = -1;
    int best_common = 0;
    for (int b = 0; b < new_->size(); b++) {
      if (to_old_[at(b)] >= 0 || new_->kind[at(b)] != old_->kind[at(a)]) continue;
      const int shared = common(a, b);
      const int theirs = new_->count(b);
      // the share is 2 * shared / (mine + theirs); compare two shares without dividing
      if (4 * shared >= mine + theirs &&
          (best < 0 || shared * (mine + new_->count(best)) > best_common * (mine + theirs))) {
        best = b;
        best_common = shared;
      }
    }
    if (best >= 0) {
      pair(a, best, "visited");
      adopt(a, best);
    }
  }

  // Which children of new node b can stay where they are: of those that were children of old node a, a
  // longest run that is still in its old order. The others have to be moved.
  std::vector<bool> stay(int a, int b) const {
    const std::vector<int>& kids = new_->children[at(b)];
    const std::size_t count = kids.size();
    std::vector<int> was(count, -1);  // the place each child had among the children of a, or -1
    for (std::size_t j = 0; j < count; j++) {
      const int partner = to_old_[at(kids[j])];
      if (a >= 0 && partner >= 0 && old_->parent[at(partner)] == a) {
        const std::vector<int>& siblings = old_->children[at(a)];
        was[j] = static_cast<int>(std::find(siblings.begin(), siblings.end(), partner) - siblings.begin());
      }
    }
    std::vector<int> longest(count, 0);  // the longest rising run that ends at child j
    std::vector<int> before(count, -1);
    int end = -1;
    for (std::size_t j = 0; j < count; j++) {
      if (was[j] < 0) continue;
      longest[j] = 1;
      for (std::size_t i = 0; i < j; i++) {
        if (was[i] >= 0 && was[i] < was[j] && longest[i] + 1 > longest[j]) {
          longest[j] = longest[i] + 1;
          before[j] = static_cast<int>(i);
        }
      }
      if (end < 0 || longest[j] > longest[at(end)]) end = static_cast<int>(j);
    }
    std::vector<bool> keep(count, false);
    while (end >= 0) {
      keep[at(end)] = true;
      end = before[at(end)];
    }
    return keep;
  }

  void edit(const std::string& what, int a, int b, const std::string& text, const std::string& state) {
    edits_.push_back({what, a, b});
    if (a >= 0) old_picture_[at(a)]->mark(state);
    if (b >= 0) new_picture_[at(b)]->mark(state);
    const int row = script_->add_row(text);
    script_->set(row, 0, static_cast<int>(edits_.size()));
  }

  // Write the edits that produce new node b and everything below it.
  void describe(int b, bool stays) {
    const int a = to_old_[at(b)];
    if (a < 0) {
      edit("insert", -1, b, "insert " + new_->label(b), "target");
    } else {
      if (old_->name[at(a)] != new_->name[at(b)]) {
        edit("update", a, b, "update " + old_->label(a) + " to " + new_->label(b), "path");
      }
      if (!stays) edit("move", a, b, "move " + new_->label(b), "frontier");
    }
    const std::vector<bool> keep = stay(a, b);
    for (int j = 0; j < new_->count(b); j++) describe(new_->children[at(b)][at(j)], keep[at(j)]);
  }

  // Delete what is left of the old tree: the nodes nothing was matched with, children first.
  void remove(int a) {
    for (const int child : old_->children[at(a)]) remove(child);
    if (to_new_[at(a)] < 0) edit("delete", a, -1, "delete " + old_->label(a), "target");
  }

  const Tree* old_;
  const Tree* new_;
  std::vector<TracedNode*> old_picture_;
  std::vector<TracedNode*> new_picture_;
  TracedGrid* script_;
  std::vector<int> to_new_;  // the new node each old node is matched with, or -1
  std::vector<int> to_old_;
  std::vector<Edit> edits_;
};

std::vector<std::string> lines_of(const Json& list) {
  std::vector<std::string> lines;
  for (const Json& line : list.as_array()) lines.push_back(line.as_string());
  return lines;
}

// The length of a longest common subsequence of two lists of lines: what a line diff keeps.
int common_lines(const std::vector<std::string>& a, const std::vector<std::string>& b) {
  std::vector<std::vector<int>> longest(a.size() + 1, std::vector<int>(b.size() + 1, 0));
  for (std::size_t i = a.size(); i-- > 0;) {
    for (std::size_t j = b.size(); j-- > 0;) {
      if (a[i] == b[j]) {
        longest[i][j] = longest[i + 1][j + 1] + 1;
      } else {
        longest[i][j] = std::max(longest[i + 1][j], longest[i][j + 1]);
      }
    }
  }
  return longest[0][0];
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Matched: an identical subtree");
  t.legend("visited", "Matched: same kind, enough children in common");
  t.legend("path", "Update: same node, new name");
  t.legend("frontier", "Move: same node, new place");
  t.legend("target", "Inserted or deleted");
  const Tree old(input["old"]);
  const Tree fresh(input["new"]);
  TracedNodes old_nodes = t.nodes("old tree", "tree");
  const std::vector<TracedNode*> old_picture = draw(old, old_nodes);
  TracedNodes new_nodes = t.nodes("new tree", "tree");
  const std::vector<TracedNode*> new_picture = draw(fresh, new_nodes);
  TracedGrid script = t.table("edit script", {}, {"step"});
  const std::vector<Edit> edits = Diff(old, fresh, old_picture, new_picture, script).run();
  const std::vector<std::string> old_lines = lines_of(input["old_lines"]);
  const std::vector<std::string> new_lines = lines_of(input["new_lines"]);
  const int kept = common_lines(old_lines, new_lines);
  const int removed = static_cast<int>(old_lines.size()) - kept;
  const int added = static_cast<int>(new_lines.size()) - kept;
  const int count = static_cast<int>(edits.size());
  t.set("tree diff: edits", count);
  t.set("line diff: lines removed", removed);
  t.set("line diff: lines added", added);
  const bool only_whole = std::all_of(edits.begin(), edits.end(),
                                      [](const Edit& e) { return e.what == "insert" || e.what == "delete"; });
  if (edits.empty()) {
    t.note("The trees are the same: nothing to do");
  } else if (only_whole && count == old.size() + fresh.size()) {
    t.note("Nothing could be matched: the tree diff deletes all " + std::to_string(old.size()) +
           " old nodes and inserts all " + std::to_string(fresh.size()) +
           " new ones, and says no more than the line diff does");
  } else {
    t.note("The tree diff is " + std::to_string(count) + " edit" + (count != 1 ? "s" : "") +
           ". A line diff of the same change removes " + std::to_string(removed) + " line" + (removed != 1 ? "s" : "") +
           " and adds " + std::to_string(added));
  }
}

ALGOVIZ_TOPIC("developer-tools/syntax-tree-diff", run)

}  // namespace
