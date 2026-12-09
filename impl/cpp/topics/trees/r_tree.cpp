// An R-tree: rectangles grouped into nodes of bounded size, each node holding the bounding box of its group, so that a search visits only nodes whose box meets the query.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Rect = std::array<int, 4>;  // x_lo, y_lo, x_hi, y_hi
using Corners = std::vector<std::pair<double, double>>;

int area(const Rect& r) { return (r[2] - r[0]) * (r[3] - r[1]); }

Rect join(const Rect& a, const Rect& b) {
  return {std::min(a[0], b[0]), std::min(a[1], b[1]), std::max(a[2], b[2]), std::max(a[3], b[3])};
}

// How much the box's area grows if it has to cover r as well.
int enlargement(const Rect& box, const Rect& r) { return area(join(box, r)) - area(box); }

// Whether two rectangles share a point; touching edges count.
bool overlaps(const Rect& a, const Rect& b) { return a[0] <= b[2] && b[0] <= a[2] && a[1] <= b[3] && b[1] <= a[3]; }

Corners corners(const Rect& r) {
  return {{r[0], r[1]}, {r[2], r[1]}, {r[2], r[3]}, {r[0], r[3]}};
}

std::string rect_name(int i) { return "R" + std::to_string(i + 1); }

// A node of the R-tree: up to `capacity` entries, rectangles in a leaf and nodes above.
struct Node {
  int number;
  std::string name;
  bool leaf;
  TracedNode* box;           // how the node is drawn in the tree
  std::vector<int> entries;  // rectangle numbers in a leaf, node numbers above
  Node* parent = nullptr;
  Rect mbr = {0, 0, 0, 0};  // the bounding box of the entries
};

// Guttman's R-tree with the quadratic split.
//
// A node holds at most `capacity` entries and, unless it is the root, at least
// `capacity / 2`. A new rectangle goes down to the leaf whose box grows least to take it.
// A node that overflows is split in two, and the split may climb to the root, which is how
// the tree grows taller: from the top, so that every leaf stays at the same depth.
class RTree {
 public:
  RTree(Tracer& t, TracedPlane& plane, int capacity)
      : t_(t), plane_(plane), capacity_(capacity), minimum_(capacity / 2), tree_(t.nodes("tree", "tree")) {
    root_ = new_node(true);
    tree_.pointer("root", root_->box);
    t.legend("frontier", "Node box");
  }

  void insert(const Rect& r) {
    clear_marks();
    int i = static_cast<int>(rects_.size());
    rects_.push_back(r);
    plane_.path(rect_name(i), corners(r), true);
    points_.push_back(plane_.add((r[0] + r[2]) / 2.0, (r[1] + r[3]) / 2.0, rect_name(i)));
    items_.push_back(tree_.create(i, rect_name(i)));
    Node* leaf = choose_leaf(r);
    leaf->entries.push_back(i);
    show(leaf);
    Node* sibling = static_cast<int>(leaf->entries.size()) > capacity_ ? split(leaf) : nullptr;
    adjust(leaf, sibling);
  }

  // Every rectangle that meets q: only nodes whose box meets q are opened.
  std::vector<int> search(const Rect& q) {
    clear_marks();
    t_.note("Search: open only the nodes whose box meets the query");
    plane_.path("query", corners(q), true, "target");
    std::vector<int> found;
    mark(root_->box, "active");
    search(root_, q, found);
    found_ = found;
    t_.set("found", static_cast<int>(found.size()));
    return found;
  }

 private:
  Node* new_node(bool leaf) {
    int number = static_cast<int>(nodes_.size());
    const std::string name = "N" + std::to_string(number + 1);
    nodes_.push_back(std::make_unique<Node>(Node{number, name, leaf, tree_.create(number, name), {}}));
    return nodes_.back().get();
  }

  const Rect& entry_rect(const Node* node, int entry) const { return node->leaf ? rects_[entry] : nodes_[entry]->mbr; }

  TracedNode* entry_box(const Node* node, int entry) const { return node->leaf ? items_[entry] : nodes_[entry]->box; }

  std::string entry_name(const Node* node, int entry) const { return node->leaf ? rect_name(entry) : nodes_[entry]->name; }

  // From the root down, take the child whose box grows least; on a tie the smaller box, then the first.
  Node* choose_leaf(const Rect& r) {
    Node* node = root_;
    mark(node->box, "active");
    while (!node->leaf) {
      int best = -1;
      int best_growth = 0;
      int best_area = 0;
      std::string growths;
      for (int child : node->entries) {
        const Rect& mbr = nodes_[child]->mbr;
        int growth = enlargement(mbr, r);
        growths += (growths.empty() ? "" : ", ") + nodes_[child]->name + " +" + std::to_string(growth);
        if (best < 0 || growth < best_growth || (growth == best_growth && area(mbr) < best_area)) {
          best = child;
          best_growth = growth;
          best_area = area(mbr);
        }
      }
      t_.note("Choose a child of " + node->name + " by growth in area: " + growths);
      node = nodes_[best].get();
      mark(node->box, "active");
    }
    return node;
  }

  // Quadratic split: the two entries that would waste the most space together start two groups.
  Node* split(Node* node) {
    const std::vector<int> entries = node->entries;
    const int count = static_cast<int>(entries.size());
    int seed_a = -1;
    int seed_b = -1;
    int worst = 0;
    for (int a = 0; a < count; ++a) {
      for (int b = a + 1; b < count; ++b) {
        const Rect& ra = entry_rect(node, entries[a]);
        const Rect& rb = entry_rect(node, entries[b]);
        int waste = area(join(ra, rb)) - area(ra) - area(rb);
        if (seed_a < 0 || waste > worst) {
          seed_a = a;
          seed_b = b;
          worst = waste;
        }
      }
    }
    t_.note(node->name + " has " + std::to_string(count) + " entries, one too many: split it. " +
            entry_name(node, entries[seed_a]) + " and " + entry_name(node, entries[seed_b]) +
            " would waste the most area in one box (" + std::to_string(worst) + "): they start the two groups");
    std::vector<int> group_a = {entries[seed_a]};
    std::vector<int> group_b = {entries[seed_b]};
    Rect box_a = entry_rect(node, entries[seed_a]);
    Rect box_b = entry_rect(node, entries[seed_b]);
    std::vector<int> rest;
    for (int k = 0; k < count; ++k) {
      if (k != seed_a && k != seed_b) rest.push_back(entries[k]);
    }
    while (!rest.empty()) {
      // A group that needs every remaining entry to reach the minimum takes them all.
      if (static_cast<int>(group_a.size() + rest.size()) == minimum_) {
        for (int e : rest) {
          group_a.push_back(e);
          box_a = join(box_a, entry_rect(node, e));
        }
        break;
      }
      if (static_cast<int>(group_b.size() + rest.size()) == minimum_) {
        for (int e : rest) {
          group_b.push_back(e);
          box_b = join(box_b, entry_rect(node, e));
        }
        break;
      }
      // Next, the entry that cares most which group it joins.
      std::size_t pick = 0;
      int best_gap = -1;
      for (std::size_t k = 0; k < rest.size(); ++k) {
        const Rect& r = entry_rect(node, rest[k]);
        int gap = std::abs(enlargement(box_a, r) - enlargement(box_b, r));
        if (gap > best_gap) {
          pick = k;
          best_gap = gap;
        }
      }
      int e = rest[pick];
      rest.erase(rest.begin() + static_cast<long>(pick));
      const Rect& r = entry_rect(node, e);
      int grow_a = enlargement(box_a, r);
      int grow_b = enlargement(box_b, r);
      bool to_a;
      if (grow_a != grow_b) {
        to_a = grow_a < grow_b;  // the group whose box grows less
      } else if (area(box_a) != area(box_b)) {
        to_a = area(box_a) < area(box_b);  // then the smaller box
      } else {
        to_a = group_a.size() <= group_b.size();  // then the smaller group
      }
      if (to_a) {
        group_a.push_back(e);
        box_a = join(box_a, r);
      } else {
        group_b.push_back(e);
        box_b = join(box_b, r);
      }
    }
    Node* sibling = new_node(node->leaf);
    node->entries = group_a;
    sibling->entries = group_b;
    show(node);
    show(sibling);
    return sibling;
  }

  // Walk back up: each parent's box grows to cover its children, and takes in the sibling of a split.
  void adjust(Node* node, Node* sibling) {
    while (node != root_) {
      Node* parent = node->parent;
      if (sibling != nullptr) {
        parent->entries.push_back(sibling->number);
      }
      show(parent);
      sibling = static_cast<int>(parent->entries.size()) > capacity_ ? split(parent) : nullptr;
      node = parent;
    }
    if (sibling != nullptr) {
      // The root split: a new root above the two halves makes the tree one level taller.
      t_.note("The root split: a new root holds the two halves, and every leaf is one level deeper");
      Node* root = new_node(false);
      root->entries = {node->number, sibling->number};
      root_ = root;
      show(root);
      tree_.pointer("root", root->box);
    }
  }

  // Recompute a node's box from its entries and redraw it, in the plane and in the tree.
  void show(Node* node) {
    Rect box = entry_rect(node, node->entries[0]);
    for (std::size_t k = 1; k < node->entries.size(); ++k) {
      box = join(box, entry_rect(node, node->entries[k]));
    }
    node->mbr = box;
    if (!node->leaf) {
      for (int e : node->entries) nodes_[e]->parent = node;
    }
    plane_.path(node->name, corners(box), true, "frontier");
    std::vector<TracedNode*> children;
    for (int e : node->entries) children.push_back(entry_box(node, e));
    node->box->set_children(children);
  }

  void search(const Node* node, const Rect& q, std::vector<int>& found) {
    for (int e : node->entries) {
      const Rect& r = entry_rect(node, e);
      if (!overlaps(r, q)) {
        mark(entry_box(node, e), "rejected");  // nothing inside this box can meet q
        if (node->leaf) {
          plane_.mark(points_[e], "rejected");
        } else {
          skipped_.push_back(nodes_[e].get());
          plane_.path(nodes_[e]->name, corners(r), true, "rejected");
        }
      } else if (node->leaf) {
        mark(items_[e], "path");
        plane_.mark(points_[e], "path");
        plane_.path(rect_name(e), corners(r), true, "path");
        found.push_back(e);
      } else {
        mark(nodes_[e]->box, "active");
        search(nodes_[e].get(), q, found);
      }
    }
  }

  void mark(TracedNode* box, const std::string& state) {
    box->mark(state);
    marked_.push_back(box);
  }

  // Undo what the last operation marked, in the tree and in the plane.
  void clear_marks() {
    for (TracedNode* box : marked_) box->mark("idle");
    marked_.clear();
    if (!found_.empty() || !skipped_.empty()) {
      plane_.mark_all(points_, "idle");
    }
    for (int e : found_) plane_.path(rect_name(e), corners(rects_[e]), true);
    for (const Node* node : skipped_) plane_.path(node->name, corners(node->mbr), true, "frontier");
    found_.clear();
    skipped_.clear();
  }

  Tracer& t_;
  TracedPlane& plane_;
  int capacity_;
  int minimum_;
  TracedNodes tree_;
  std::vector<Rect> rects_;
  std::vector<TracedNode*> items_;  // each rectangle's box in the tree
  std::vector<int> points_;         // each rectangle's label in the plane
  std::vector<std::unique_ptr<Node>> nodes_;
  Node* root_ = nullptr;
  std::vector<TracedNode*> marked_;  // boxes the last operation marked
  std::vector<int> found_;           // rectangles the last search found
  std::vector<const Node*> skipped_;  // nodes the last search skipped
};

Rect rect(const Json& r) {
  return {static_cast<int>(r[0].as_int()), static_cast<int>(r[1].as_int()), static_cast<int>(r[2].as_int()),
          static_cast<int>(r[3].as_int())};
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("plane", input["plane"]);
  RTree tree(t, plane, static_cast<int>(input["capacity"].as_int()));
  for (const Json& r : input["rectangles"].as_array()) {
    tree.insert(rect(r));
  }
  for (const Json& q : input["searches"].as_array()) {
    tree.search(rect(q));
  }
}

ALGOVIZ_TOPIC("trees/r-tree", run)

}  // namespace
