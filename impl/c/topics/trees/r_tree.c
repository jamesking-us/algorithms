// An R-tree: rectangles grouped into nodes of bounded size, each node holding the bounding box of its group, so that a search visits only nodes whose box meets the query.
#include <stdlib.h>

#include "algoviz/topic.h"

// x_lo, y_lo, x_hi, y_hi
typedef struct {
  int v[4];
} Rect;

typedef AV_VEC(Rect) Rects;
typedef AV_VEC(AvNode *) Boxes;

static int area(Rect r) { return (r.v[2] - r.v[0]) * (r.v[3] - r.v[1]); }

static int min_int(int a, int b) { return a < b ? a : b; }
static int max_int(int a, int b) { return a > b ? a : b; }

static Rect join(Rect a, Rect b) {
  return (Rect){{min_int(a.v[0], b.v[0]), min_int(a.v[1], b.v[1]), max_int(a.v[2], b.v[2]), max_int(a.v[3], b.v[3])}};
}

// How much the box's area grows if it has to cover r as well.
static int enlargement(Rect box, Rect r) { return area(join(box, r)) - area(box); }

// Whether two rectangles share a point; touching edges count.
static bool overlaps(Rect a, Rect b) {
  return a.v[0] <= b.v[2] && b.v[0] <= a.v[2] && a.v[1] <= b.v[3] && b.v[1] <= a.v[3];
}

// The four corners of a rectangle, as x0, y0, x1, y1, ...
static double *corners(Rect r) {
  double *xy = AV_NEW(double, 8);
  double values[] = {r.v[0], r.v[1], r.v[2], r.v[1], r.v[2], r.v[3], r.v[0], r.v[3]};
  memcpy(xy, values, sizeof values);
  return xy;
}

static const char *rect_name(int i) { return av_format("R%d", i + 1); }

// A node of the R-tree: up to `capacity` entries, rectangles in a leaf and nodes above.
typedef struct Node Node;
struct Node {
  int number;
  const char *name;
  bool leaf;
  AvNode *box;     // how the node is drawn in the tree
  AvInts entries;  // rectangle numbers in a leaf, node numbers above
  Node *parent;
  Rect mbr;  // the bounding box of the entries
};

typedef AV_VEC(Node *) Nodes;

// Guttman's R-tree with the quadratic split.
//
// A node holds at most `capacity` entries and, unless it is the root, at least
// `capacity / 2`. A new rectangle goes down to the leaf whose box grows least to take it.
// A node that overflows is split in two, and the split may climb to the root, which is how
// the tree grows taller: from the top, so that every leaf stays at the same depth.
typedef struct {
  AvTracer *t;
  AvPlane *plane;
  int capacity;
  int minimum;
  AvNodes *tree;
  Rects rects;
  Boxes items;    // each rectangle's box in the tree
  AvInts points;  // each rectangle's label in the plane
  Nodes nodes;
  Node *root;
  Boxes marked;   // boxes the last operation marked
  AvInts found;   // rectangles the last search found
  Nodes skipped;  // nodes the last search skipped
} RTree;

static Node *new_node(RTree *rt, bool leaf) {
  int number = rt->nodes.len;
  const char *name = av_format("N%d", number + 1);
  Node *node = AV_NEW(Node, 1);
  *node = (Node){number, name, leaf, av_nodes_create_label(rt->tree, number, name), {0}, NULL, {{0, 0, 0, 0}}};
  av_push(&rt->nodes, node);
  return node;
}

static Rect entry_rect(const RTree *rt, const Node *node, int entry) {
  return node->leaf ? rt->rects.items[entry] : rt->nodes.items[entry]->mbr;
}

static AvNode *entry_box(const RTree *rt, const Node *node, int entry) {
  return node->leaf ? rt->items.items[entry] : rt->nodes.items[entry]->box;
}

static const char *entry_name(const RTree *rt, const Node *node, int entry) {
  return node->leaf ? rect_name(entry) : rt->nodes.items[entry]->name;
}

static void mark(RTree *rt, AvNode *box, const char *state) {
  av_node_mark(box, state);
  av_push(&rt->marked, box);
}

// Undo what the last operation marked, in the tree and in the plane.
static void clear_marks(RTree *rt) {
  for (int k = 0; k < rt->marked.len; k++) av_node_mark(rt->marked.items[k], "idle");
  rt->marked.len = 0;
  if (rt->found.len > 0 || rt->skipped.len > 0) {
    av_plane_mark_all(rt->plane, rt->points.items, rt->points.len, "idle");
  }
  for (int k = 0; k < rt->found.len; k++) {
    int e = rt->found.items[k];
    av_plane_path(rt->plane, rect_name(e), corners(rt->rects.items[e]), 4, true, NULL);
  }
  for (int k = 0; k < rt->skipped.len; k++) {
    const Node *node = rt->skipped.items[k];
    av_plane_path(rt->plane, node->name, corners(node->mbr), 4, true, "frontier");
  }
  rt->found.len = 0;
  rt->skipped.len = 0;
}

// Recompute a node's box from its entries and redraw it, in the plane and in the tree.
static void show(RTree *rt, Node *node) {
  Rect box = entry_rect(rt, node, node->entries.items[0]);
  for (int k = 1; k < node->entries.len; ++k) {
    box = join(box, entry_rect(rt, node, node->entries.items[k]));
  }
  node->mbr = box;
  if (!node->leaf) {
    for (int k = 0; k < node->entries.len; k++) rt->nodes.items[node->entries.items[k]]->parent = node;
  }
  av_plane_path(rt->plane, node->name, corners(box), 4, true, "frontier");
  Boxes children = {0};
  for (int k = 0; k < node->entries.len; k++) av_push(&children, entry_box(rt, node, node->entries.items[k]));
  av_node_set_children(node->box, children.items, children.len);
}

// From the root down, take the child whose box grows least; on a tie the smaller box, then the first.
static Node *choose_leaf(RTree *rt, Rect r) {
  Node *node = rt->root;
  mark(rt, node->box, "active");
  while (!node->leaf) {
    int best = -1;
    int best_growth = 0;
    int best_area = 0;
    const char *growths = "";
    for (int k = 0; k < node->entries.len; k++) {
      int child = node->entries.items[k];
      const Rect mbr = rt->nodes.items[child]->mbr;
      int growth = enlargement(mbr, r);
      growths = av_format("%s%s%s +%d", growths, growths[0] == '\0' ? "" : ", ", rt->nodes.items[child]->name, growth);
      if (best < 0 || growth < best_growth || (growth == best_growth && area(mbr) < best_area)) {
        best = child;
        best_growth = growth;
        best_area = area(mbr);
      }
    }
    av_notef(rt->t, "Choose a child of %s by growth in area: %s", node->name, growths);
    node = rt->nodes.items[best];
    mark(rt, node->box, "active");
  }
  return node;
}

// Quadratic split: the two entries that would waste the most space together start two groups.
static Node *split(RTree *rt, Node *node) {
  const AvInts entries = av_ints_copy(&node->entries);
  const int count = entries.len;
  int seed_a = -1;
  int seed_b = -1;
  int worst = 0;
  for (int a = 0; a < count; ++a) {
    for (int b = a + 1; b < count; ++b) {
      const Rect ra = entry_rect(rt, node, entries.items[a]);
      const Rect rb = entry_rect(rt, node, entries.items[b]);
      int waste = area(join(ra, rb)) - area(ra) - area(rb);
      if (seed_a < 0 || waste > worst) {
        seed_a = a;
        seed_b = b;
        worst = waste;
      }
    }
  }
  av_notef(rt->t,
           "%s has %d entries, one too many: split it. %s and %s would waste the most area in one box (%d): they start the two groups",
           node->name, count, entry_name(rt, node, entries.items[seed_a]), entry_name(rt, node, entries.items[seed_b]),
           worst);
  AvInts group_a = {0};
  AvInts group_b = {0};
  av_push(&group_a, entries.items[seed_a]);
  av_push(&group_b, entries.items[seed_b]);
  Rect box_a = entry_rect(rt, node, entries.items[seed_a]);
  Rect box_b = entry_rect(rt, node, entries.items[seed_b]);
  AvInts rest = {0};
  for (int k = 0; k < count; ++k) {
    if (k != seed_a && k != seed_b) av_push(&rest, entries.items[k]);
  }
  while (rest.len > 0) {
    // A group that needs every remaining entry to reach the minimum takes them all.
    if (group_a.len + rest.len == rt->minimum) {
      for (int k = 0; k < rest.len; k++) {
        av_push(&group_a, rest.items[k]);
        box_a = join(box_a, entry_rect(rt, node, rest.items[k]));
      }
      break;
    }
    if (group_b.len + rest.len == rt->minimum) {
      for (int k = 0; k < rest.len; k++) {
        av_push(&group_b, rest.items[k]);
        box_b = join(box_b, entry_rect(rt, node, rest.items[k]));
      }
      break;
    }
    // Next, the entry that cares most which group it joins.
    int pick = 0;
    int best_gap = -1;
    for (int k = 0; k < rest.len; ++k) {
      const Rect r = entry_rect(rt, node, rest.items[k]);
      int gap = abs(enlargement(box_a, r) - enlargement(box_b, r));
      if (gap > best_gap) {
        pick = k;
        best_gap = gap;
      }
    }
    int e = rest.items[pick];
    av_remove(&rest, pick);
    const Rect r = entry_rect(rt, node, e);
    int grow_a = enlargement(box_a, r);
    int grow_b = enlargement(box_b, r);
    bool to_a;
    if (grow_a != grow_b) {
      to_a = grow_a < grow_b;  // the group whose box grows less
    } else if (area(box_a) != area(box_b)) {
      to_a = area(box_a) < area(box_b);  // then the smaller box
    } else {
      to_a = group_a.len <= group_b.len;  // then the smaller group
    }
    if (to_a) {
      av_push(&group_a, e);
      box_a = join(box_a, r);
    } else {
      av_push(&group_b, e);
      box_b = join(box_b, r);
    }
  }
  Node *sibling = new_node(rt, node->leaf);
  node->entries = group_a;
  sibling->entries = group_b;
  show(rt, node);
  show(rt, sibling);
  return sibling;
}

// Walk back up: each parent's box grows to cover its children, and takes in the sibling of a split.
static void adjust(RTree *rt, Node *node, Node *sibling) {
  while (node != rt->root) {
    Node *parent = node->parent;
    if (sibling != NULL) {
      av_push(&parent->entries, sibling->number);
    }
    show(rt, parent);
    sibling = parent->entries.len > rt->capacity ? split(rt, parent) : NULL;
    node = parent;
  }
  if (sibling != NULL) {
    // The root split: a new root above the two halves makes the tree one level taller.
    av_note(rt->t, "The root split: a new root holds the two halves, and every leaf is one level deeper");
    Node *root = new_node(rt, false);
    av_push(&root->entries, node->number);
    av_push(&root->entries, sibling->number);
    rt->root = root;
    show(rt, root);
    av_nodes_pointer(rt->tree, "root", root->box);
  }
}

static void insert(RTree *rt, Rect r) {
  clear_marks(rt);
  int i = rt->rects.len;
  av_push(&rt->rects, r);
  av_plane_path(rt->plane, rect_name(i), corners(r), 4, true, NULL);
  av_push(&rt->points, av_plane_add_labelled(rt->plane, (r.v[0] + r.v[2]) / 2.0, (r.v[1] + r.v[3]) / 2.0, rect_name(i),
                                             "dot"));
  av_push(&rt->items, av_nodes_create_label(rt->tree, i, rect_name(i)));
  Node *leaf = choose_leaf(rt, r);
  av_push(&leaf->entries, i);
  show(rt, leaf);
  Node *sibling = leaf->entries.len > rt->capacity ? split(rt, leaf) : NULL;
  adjust(rt, leaf, sibling);
}

static void search_in(RTree *rt, const Node *node, Rect q, AvInts *found) {
  for (int k = 0; k < node->entries.len; k++) {
    int e = node->entries.items[k];
    const Rect r = entry_rect(rt, node, e);
    if (!overlaps(r, q)) {
      mark(rt, entry_box(rt, node, e), "rejected");  // nothing inside this box can meet q
      if (node->leaf) {
        av_plane_mark(rt->plane, rt->points.items[e], "rejected");
      } else {
        av_push(&rt->skipped, rt->nodes.items[e]);
        av_plane_path(rt->plane, rt->nodes.items[e]->name, corners(r), 4, true, "rejected");
      }
    } else if (node->leaf) {
      mark(rt, rt->items.items[e], "path");
      av_plane_mark(rt->plane, rt->points.items[e], "path");
      av_plane_path(rt->plane, rect_name(e), corners(r), 4, true, "path");
      av_push(found, e);
    } else {
      mark(rt, rt->nodes.items[e]->box, "active");
      search_in(rt, rt->nodes.items[e], q, found);
    }
  }
}

// Every rectangle that meets q: only nodes whose box meets q are opened.
static AvInts search(RTree *rt, Rect q) {
  clear_marks(rt);
  av_note(rt->t, "Search: open only the nodes whose box meets the query");
  av_plane_path(rt->plane, "query", corners(q), 4, true, "target");
  AvInts found = {0};
  mark(rt, rt->root->box, "active");
  search_in(rt, rt->root, q, &found);
  rt->found = av_ints_copy(&found);
  av_set(rt->t, "found", av_int(found.len));
  return found;
}

static Rect rect(const AvJson *r) {
  return (Rect){{(int)av_at_int(r, 0), (int)av_at_int(r, 1), (int)av_at_int(r, 2), (int)av_at_int(r, 3)}};
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const int capacity = (int)av_get_int(input, "capacity");
  RTree rt = {t, plane, capacity, capacity / 2, av_nodes(t, "tree", "tree"), {0}, {0}, {0}, {0}, NULL, {0}, {0}, {0}};
  rt.root = new_node(&rt, true);
  av_nodes_pointer(rt.tree, "root", rt.root->box);
  av_legend(t, "frontier", "Node box");
  const AvJson *rectangles = av_get(input, "rectangles");
  for (int k = 0; k < av_len(rectangles); k++) {
    insert(&rt, rect(av_at(rectangles, k)));
  }
  const AvJson *searches = av_get(input, "searches");
  for (int k = 0; k < av_len(searches); k++) {
    search(&rt, rect(av_at(searches, k)));
  }
}

ALGOVIZ_TOPIC("trees/r-tree", run);
