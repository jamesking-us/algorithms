// Ukkonen's algorithm: build the suffix tree of a text online, one character at a time, in O(n).
#include "algoviz/topic.h"

enum { kRoot = 0 };

typedef AV_VEC(AvNode *) NodeVec;
typedef AV_VEC(int *) ChildVec;
typedef AV_VEC(bool) BoolVec;

// A compressed trie of every suffix of the text. Each link carries a piece of the text, kept
// as two positions: `start`, and `stop` for an internal node or the global end for a leaf.
//
// The active point (node, edge, length) is where the next suffix to be added ends: `length`
// characters down the link out of `node` that begins with the character at position `edge`.
// `remainder` counts the suffixes still waiting to be added.
typedef struct {
  AvText *text;
  const char *s;
  AvTracer *t;
  AvNodes *tree;
  AvInts start;
  AvInts stop;  // the last position of an internal node's link; unused for a leaf
  BoolVec is_leaf;
  AvInts link;  // the suffix link of an internal node
  AvInts parent;
  ChildVec children;  // by first character of the link: 256 entries, -1 for none
  AvStrs drawn;       // the label the link from the parent is drawn with
  NodeVec visual;
  AvStrs names;
  AvInts leaves;      // in the order made
  int end;            // the global end: every leaf's link runs to here
  int internal;       // internal nodes made so far, named A, B, C...
  int active_node;
  int active_edge;
  int active_length;
  int remainder;
} SuffixTree;

static AvNode *visual(const SuffixTree *st, int v) { return st->visual.items[v]; }

static int new_node(SuffixTree *st, int start, int stop, bool leaf, const char *name) {
  int v = st->start.len;
  av_push(&st->start, start);
  av_push(&st->stop, stop);
  av_push(&st->is_leaf, leaf);
  av_push(&st->link, kRoot);
  av_push(&st->parent, -1);
  int *children = AV_NEW(int, 256);
  for (int c = 0; c < 256; c++) children[c] = -1;
  av_push(&st->children, children);
  av_push(&st->drawn, "");
  av_push(&st->names, name);
  av_push(&st->visual, av_nodes_create_label(st->tree, v, name));
  return v;
}

static void init_tree(SuffixTree *st, AvText *text, AvTracer *t) {
  *st = (SuffixTree){.text = text, .s = av_strdup(av_text_str(text)), .t = t, .end = -1, .active_node = kRoot};
  st->tree = av_nodes(t, "suffix tree", "tree");
  new_node(st, -1, -1, false, "R");
}

static void show_active(SuffixTree *st) {
  const char *edge = st->active_length > 0 ? av_format("%c", st->s[st->active_edge]) : "-";
  av_nodes_pointer(st->tree, "active", visual(st, st->active_node));
  av_set(st->t, "active point",
         av_str(av_format("(%s, %s, %d)", st->names.items[st->active_node], edge, st->active_length)));
}

static int last_position(const SuffixTree *st, int v) { return st->is_leaf.items[v] ? st->end : st->stop.items[v]; }

static int edge_length(const SuffixTree *st, int v) { return last_position(st, v) - st->start.items[v] + 1; }

// Make v the child of `above` on the link that begins with v's first character, and draw that link.
static void hang(SuffixTree *st, int above, int v) {
  const char *label = av_format("%.*s", edge_length(st, v), st->s + st->start.items[v]);
  st->children.items[above][(unsigned char)label[0]] = v;
  av_node_set_child(visual(st, above), label, visual(st, v));
  if (st->parent.items[v] == above && st->drawn.items[v][0] != '\0' && strcmp(st->drawn.items[v], label) != 0) {
    av_node_set_child(visual(st, above), st->drawn.items[v], NULL);  // the old drawing of the same link
  }
  st->parent.items[v] = above;
  st->drawn.items[v] = label;
}

static void set_link(SuffixTree *st, int v, int target) {
  st->link.items[v] = target;
  av_node_note(visual(st, v), av_format("→%s", st->names.items[target]));
}

static void show_remainder(SuffixTree *st, int i) {
  av_set(st->t, "remainder", av_int(st->remainder));
  av_text_range(st->text, "remainder", i - st->remainder + 1, i);
}

static int new_leaf(SuffixTree *st, int above, int i) {
  int leaf = new_node(st, i, -1, true, av_format("%d", i - st->remainder + 1));  // named by the suffix it ends
  av_push(&st->leaves, leaf);
  hang(st, above, leaf);
  return leaf;
}

// Put a new internal node on the link to `next`, `active_length` characters down.
static int split(SuffixTree *st, int next) {
  int above = st->active_node;
  const char *old = st->drawn.items[next];
  av_notef(st->t, "Split the link \"%s\" after \"%.*s\"", old, st->active_length, old);
  int start = st->start.items[next];
  int middle = new_node(st, start, start + st->active_length - 1, false, av_format("%c", (char)('A' + st->internal)));
  st->internal++;
  hang(st, above, middle);
  st->start.items[next] += st->active_length;
  hang(st, middle, next);
  av_node_set_child(visual(st, above), old, NULL);
  return middle;
}

// Only the drawing: each leaf's link ends at the global end, so in memory nothing changes.
static void redraw_leaves(SuffixTree *st) {
  for (int k = 0; k < st->leaves.len; k++) {
    int leaf = st->leaves.items[k];
    hang(st, st->parent.items[leaf], leaf);
  }
}

// Phase i: add every suffix that ends with the character at position i.
static void extend(SuffixTree *st, int i) {
  st->end = i;  // rule 1: every leaf grows by one character, and no leaf is visited
  redraw_leaves(st);
  st->remainder++;
  show_remainder(st, i);
  int last_new = -1;  // the internal node made last in this phase, waiting for its suffix link
  while (st->remainder > 0) {
    if (st->active_length == 0) st->active_edge = i;
    char c = av_text_get(st->text, st->active_edge);
    int found = st->children.items[st->active_node][(unsigned char)c];
    if (found < 0) {
      // Rule 2: nothing leaves the active node with this character. Hang a new leaf there.
      new_leaf(st, st->active_node, i);
      if (last_new >= 0) {
        set_link(st, last_new, st->active_node);
        last_new = -1;
      }
    } else {
      int next = found;
      int length = edge_length(st, next);
      if (st->active_length >= length) {
        // The active point lies beyond this link: walk down to the node at its end and try again.
        st->active_edge += length;
        st->active_length -= length;
        st->active_node = next;
        show_active(st);
        continue;
      }
      if (av_text_equal(st->text, st->start.items[next] + st->active_length, st->text, i)) {
        // Rule 3: the suffix is already in the tree. So are all shorter ones: the phase ends.
        if (last_new >= 0) {
          set_link(st, last_new, st->active_node);
          last_new = -1;
        }
        st->active_length++;
        show_active(st);
        av_notef(st->t, "'%c' already follows the active point: rule 3, the phase ends with %d suffix%s still to add",
                 st->s[i], st->remainder, st->remainder > 1 ? "es" : "");
        break;
      }
      // Rule 2 inside a link: split it at the active point and hang a new leaf from the new node.
      int middle = split(st, next);
      new_leaf(st, middle, i);
      if (last_new >= 0) set_link(st, last_new, middle);
      last_new = middle;
    }
    st->remainder--;
    show_remainder(st, i);
    if (st->active_node == kRoot && st->active_length > 0) {
      st->active_length--;  // the next suffix is one character shorter: drop its first character
      st->active_edge = i - st->remainder + 1;
    } else if (st->active_node != kRoot) {
      st->active_node = st->link.items[st->active_node];  // the same place for the next shorter suffix
    }
    show_active(st);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Leaf");
  AvText *text = av_text(t, "text", av_get_str(input, "text"));
  SuffixTree tree;
  init_tree(&tree, text, t);
  av_nodes_pointer(tree.tree, "root", visual(&tree, kRoot));
  show_active(&tree);
  for (int i = 0; i < av_text_size(text); i++) {
    av_text_pointer(text, "i", i);
    av_set(t, "end", av_int(i));
    extend(&tree, i);
  }
  av_text_pointer(text, "i", -1);
  if (tree.remainder > 0) {  // only when the text does not end with a unique character
    av_text_range(text, "remainder", 0, -1);
  }
  for (int k = 0; k < tree.leaves.len; k++) av_node_mark(visual(&tree, tree.leaves.items[k]), "done");
  av_notef(t, "%d leaves, one for each suffix, and the $ keeps every suffix from ending inside another", tree.leaves.len);
}

ALGOVIZ_TOPIC("strings/ukkonen-suffix-tree", run);
