// Syntax-tree diff: compare two versions of a program as trees, not as lines. First match what did
// not change: going down from the root of the old tree, a subtree that occurs unchanged in the new tree is
// matched whole, found by its hash. Then, going up from the leaves, match each remaining node with the
// node of the same kind that shares the largest part of its children. What the matching leaves over is
// the edit script: an unmatched node is an insert or a delete, a matched node with another name is an
// update, and a matched node in another place is a move.
#include <stdint.h>

#include "algoviz/topic.h"

// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
static uint32_t fnv1a(const char *text) {
  uint32_t h = 2166136261u;
  for (const char *p = text; *p != '\0'; p++) {
    h ^= (unsigned char)*p;
    h *= 16777619u;  // unsigned arithmetic keeps the low 32 bits
  }
  return h;
}

// A syntax tree. Each node has a kind (a call, a name, an assignment), a name that may be empty, and
// children in order. The hash of a node covers its whole subtree.
typedef struct {
  AvInts parent;
  AvStrs kind;
  AvStrs name;
  AvInts *children;
  uint32_t *hash;
  int size;
} Tree;

static Tree *make_tree(const AvJson *spec) {
  Tree *tree = AV_NEW(Tree, 1);
  for (int k = 0; k < av_len(spec); k++) {
    const AvJson *node = av_at(spec, k);
    av_push(&tree->parent, (int)av_as_int(av_at(node, 0)));  // every parent comes before its children
    av_push(&tree->kind, av_as_str(av_at(node, 1)));
    av_push(&tree->name, av_as_str(av_at(node, 2)));
  }
  tree->size = tree->parent.len;
  tree->children = AV_NEW(AvInts, tree->size + 1);
  for (int k = 1; k < tree->size; k++) av_push(&tree->children[tree->parent.items[k]], k);
  tree->hash = AV_NEW(uint32_t, tree->size + 1);
  for (int k = tree->size - 1; k >= 0; k--) {
    const char *text = av_format("%s:%s", tree->kind.items[k], tree->name.items[k]);
    for (int c = 0; c < tree->children[k].len; c++) {
      text = av_format("%s,%u", text, (unsigned)tree->hash[tree->children[k].items[c]]);
    }
    tree->hash[k] = fnv1a(text);
  }
  return tree;
}

// How many children node k has.
static int count_of(const Tree *tree, int k) { return tree->children[k].len; }

static const char *label_of(const Tree *tree, int k) {
  return tree->name.items[k][0] == '\0' ? tree->kind.items[k] : tree->name.items[k];
}

static AvNode **draw(const Tree *tree, AvNodes *nodes) {
  AvNode **picture = AV_NEW(AvNode *, tree->size + 1);
  for (int k = 0; k < tree->size; k++) picture[k] = av_nodes_create_label(nodes, k, label_of(tree, k));
  for (int k = 0; k < tree->size; k++) {
    if (tree->children[k].len == 0) continue;
    AvNode **below = AV_NEW(AvNode *, tree->children[k].len);
    for (int c = 0; c < tree->children[k].len; c++) below[c] = picture[tree->children[k].items[c]];
    av_node_set_children(picture[k], below, tree->children[k].len);
  }
  return picture;
}

// One step of the edit script: what is done, to which old node (or -1) and which new node (or -1).
typedef struct {
  const char *what;
  int a;
  int b;
} Edit;
typedef AV_VEC(Edit) Edits;

typedef struct {
  const Tree *old;
  const Tree *fresh;
  AvNode **old_picture;
  AvNode **new_picture;
  AvGrid *script;
  int *to_new;  // the new node each old node is matched with, or -1
  int *to_old;
  Edits edits;
} Diff;

static void pair(Diff *d, int a, int b, const char *state) {
  d->to_new[a] = b;
  d->to_old[b] = a;
  av_node_mark(d->old_picture[a], state);
  av_node_mark(d->new_picture[b], state);
}

// Two identical subtrees: every node is matched with the node in the same place.
static void pair_subtrees(Diff *d, int a, int b) {
  pair(d, a, b, "done");
  for (int i = 0; i < count_of(d->old, a); i++) {
    pair_subtrees(d, d->old->children[a].items[i], d->fresh->children[b].items[i]);
  }
}

// Is nothing in the subtree of new node b matched yet?
static bool untouched(const Diff *d, int b) {
  if (d->to_old[b] >= 0) return false;
  for (int c = 0; c < d->fresh->children[b].len; c++) {
    if (!untouched(d, d->fresh->children[b].items[c])) return false;
  }
  return true;
}

// Match the subtree of old node a whole if the new tree holds the same subtree, and look inside it if
// not. A single leaf says too little to be matched this way, unless it is the root.
static void top_down(Diff *d, int a) {
  if (count_of(d->old, a) > 0 || d->old->parent.items[a] < 0) {
    for (int b = 0; b < d->fresh->size; b++) {
      if (d->fresh->hash[b] == d->old->hash[a] && untouched(d, b)) {
        pair_subtrees(d, a, b);
        return;
      }
    }
  }
  for (int c = 0; c < d->old->children[a].len; c++) top_down(d, d->old->children[a].items[c]);
}

// How many children of old node a have a counterpart among the children of new node b: the child they
// are matched with, or an identical leaf that is still free.
static int common(const Diff *d, int a, int b) {
  bool *taken = AV_NEW(bool, count_of(d->fresh, b) + 1);
  int count = 0;
  for (int c = 0; c < d->old->children[a].len; c++) {
    const int child = d->old->children[a].items[c];
    if (d->to_new[child] >= 0) {
      if (d->fresh->parent.items[d->to_new[child]] == b) count++;
      continue;
    }
    for (int j = 0; j < count_of(d->fresh, b); j++) {
      const int other = d->fresh->children[b].items[j];
      if (!taken[j] && d->to_old[other] < 0 && d->fresh->hash[other] == d->old->hash[child]) {
        taken[j] = true;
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
static void adopt(Diff *d, int a, int b) {
  static const bool passes[] = {true, false};
  for (int e = 0; e < 2; e++) {
    const bool exact = passes[e];
    for (int c = 0; c < d->old->children[a].len; c++) {
      const int child = d->old->children[a].items[c];
      if (d->to_new[child] >= 0) continue;
      for (int o = 0; o < d->fresh->children[b].len; o++) {
        const int other = d->fresh->children[b].items[o];
        if (d->to_old[other] >= 0 || strcmp(d->fresh->kind.items[other], d->old->kind.items[child]) != 0) continue;
        if (exact && d->fresh->hash[other] != d->old->hash[child]) continue;
        pair(d, child, other, "visited");
        adopt(d, child, other);
        break;
      }
    }
  }
}

// After its children, match old node a with the free new node of the same kind that shares the largest
// part of its children, if that is at least half.
static void bottom_up(Diff *d, int a) {
  for (int c = 0; c < d->old->children[a].len; c++) bottom_up(d, d->old->children[a].items[c]);
  if (d->to_new[a] >= 0 || count_of(d->old, a) == 0) return;
  const int mine = count_of(d->old, a);
  int best = -1;
  int best_common = 0;
  for (int b = 0; b < d->fresh->size; b++) {
    if (d->to_old[b] >= 0 || strcmp(d->fresh->kind.items[b], d->old->kind.items[a]) != 0) continue;
    const int shared = common(d, a, b);
    const int theirs = count_of(d->fresh, b);
    // the share is 2 * shared / (mine + theirs); compare two shares without dividing
    if (4 * shared >= mine + theirs &&
        (best < 0 || shared * (mine + count_of(d->fresh, best)) > best_common * (mine + theirs))) {
      best = b;
      best_common = shared;
    }
  }
  if (best >= 0) {
    pair(d, a, best, "visited");
    adopt(d, a, best);
  }
}

// Which children of new node b can stay where they are: of those that were children of old node a, a
// longest run that is still in its old order. The others have to be moved.
static bool *stay(const Diff *d, int a, int b) {
  const AvInts *kids = &d->fresh->children[b];
  const int count = kids->len;
  int *was = AV_NEW(int, count + 1);  // the place each child had among the children of a, or -1
  for (int j = 0; j < count; j++) {
    was[j] = -1;
    const int partner = d->to_old[kids->items[j]];
    if (a >= 0 && partner >= 0 && d->old->parent.items[partner] == a) {
      was[j] = av_ints_index(&d->old->children[a], partner);
    }
  }
  int *longest = AV_NEW(int, count + 1);  // the longest rising run that ends at child j
  int *before = AV_NEW(int, count + 1);
  for (int j = 0; j < count; j++) before[j] = -1;
  int end = -1;
  for (int j = 0; j < count; j++) {
    if (was[j] < 0) continue;
    longest[j] = 1;
    for (int i = 0; i < j; i++) {
      if (was[i] >= 0 && was[i] < was[j] && longest[i] + 1 > longest[j]) {
        longest[j] = longest[i] + 1;
        before[j] = i;
      }
    }
    if (end < 0 || longest[j] > longest[end]) end = j;
  }
  bool *keep = AV_NEW(bool, count + 1);
  while (end >= 0) {
    keep[end] = true;
    end = before[end];
  }
  return keep;
}

static void edit(Diff *d, const char *what, int a, int b, const char *text, const char *state) {
  Edit one = {what, a, b};
  av_push(&d->edits, one);
  if (a >= 0) av_node_mark(d->old_picture[a], state);
  if (b >= 0) av_node_mark(d->new_picture[b], state);
  const int row = av_grid_add_row(d->script, text);
  av_grid_set(d->script, row, 0, d->edits.len);
}

// Write the edits that produce new node b and everything below it.
static void describe(Diff *d, int b, bool stays) {
  const int a = d->to_old[b];
  if (a < 0) {
    edit(d, "insert", -1, b, av_format("insert %s", label_of(d->fresh, b)), "target");
  } else {
    if (strcmp(d->old->name.items[a], d->fresh->name.items[b]) != 0) {
      edit(d, "update", a, b, av_format("update %s to %s", label_of(d->old, a), label_of(d->fresh, b)), "path");
    }
    if (!stays) edit(d, "move", a, b, av_format("move %s", label_of(d->fresh, b)), "frontier");
  }
  const bool *keep = stay(d, a, b);
  for (int j = 0; j < count_of(d->fresh, b); j++) describe(d, d->fresh->children[b].items[j], keep[j]);
}

// Delete what is left of the old tree: the nodes nothing was matched with, children first.
static void remove_rest(Diff *d, int a) {
  for (int c = 0; c < d->old->children[a].len; c++) remove_rest(d, d->old->children[a].items[c]);
  if (d->to_new[a] < 0) edit(d, "delete", a, -1, av_format("delete %s", label_of(d->old, a)), "target");
}

static Edits diff_run(Diff *d) {
  top_down(d, 0);
  bottom_up(d, 0);
  describe(d, 0, d->to_old[0] == 0);
  remove_rest(d, 0);
  return d->edits;
}

static AvStrs lines_of(const AvJson *list) {
  AvStrs lines = {0};
  for (int k = 0; k < av_len(list); k++) av_push(&lines, av_as_str(av_at(list, k)));
  return lines;
}

// The length of a longest common subsequence of two lists of lines: what a line diff keeps.
static int common_lines(const AvStrs *a, const AvStrs *b) {
  const int m = b->len + 1;
  int *longest = AV_NEW(int, (a->len + 1) * m);
  for (int i = a->len; i-- > 0;) {
    for (int j = b->len; j-- > 0;) {
      if (strcmp(a->items[i], b->items[j]) == 0) {
        longest[i * m + j] = longest[(i + 1) * m + j + 1] + 1;
      } else {
        const int down = longest[(i + 1) * m + j];
        const int across = longest[i * m + j + 1];
        longest[i * m + j] = down > across ? down : across;
      }
    }
  }
  return longest[0];
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Matched: an identical subtree");
  av_legend(t, "visited", "Matched: same kind, enough children in common");
  av_legend(t, "path", "Update: same node, new name");
  av_legend(t, "frontier", "Move: same node, new place");
  av_legend(t, "target", "Inserted or deleted");
  const Tree *old = make_tree(av_get(input, "old"));
  const Tree *fresh = make_tree(av_get(input, "new"));
  AvNodes *old_nodes = av_nodes(t, "old tree", "tree");
  AvNode **old_picture = draw(old, old_nodes);
  AvNodes *new_nodes = av_nodes(t, "new tree", "tree");
  AvNode **new_picture = draw(fresh, new_nodes);
  static const char *const no_rows[] = {""};
  static const char *const script_columns[] = {"step"};
  AvGrid *script = av_table(t, "edit script", no_rows, 0, script_columns, 1);
  Diff *d = AV_NEW(Diff, 1);
  d->old = old;
  d->fresh = fresh;
  d->old_picture = old_picture;
  d->new_picture = new_picture;
  d->script = script;
  d->to_new = AV_NEW(int, old->size + 1);
  for (int k = 0; k < old->size; k++) d->to_new[k] = -1;
  d->to_old = AV_NEW(int, fresh->size + 1);
  for (int k = 0; k < fresh->size; k++) d->to_old[k] = -1;
  const Edits edits = diff_run(d);
  const AvStrs old_lines = lines_of(av_get(input, "old_lines"));
  const AvStrs new_lines = lines_of(av_get(input, "new_lines"));
  const int kept = common_lines(&old_lines, &new_lines);
  const int removed = old_lines.len - kept;
  const int added = new_lines.len - kept;
  const int count = edits.len;
  av_set(t, "tree diff: edits", av_int(count));
  av_set(t, "line diff: lines removed", av_int(removed));
  av_set(t, "line diff: lines added", av_int(added));
  bool only_whole = true;
  for (int k = 0; k < edits.len; k++) {
    if (strcmp(edits.items[k].what, "insert") != 0 && strcmp(edits.items[k].what, "delete") != 0) only_whole = false;
  }
  if (edits.len == 0) {
    av_note(t, "The trees are the same: nothing to do");
  } else if (only_whole && count == old->size + fresh->size) {
    av_note(t, av_format("Nothing could be matched: the tree diff deletes all %d old nodes and inserts all %d new "
                         "ones, and says no more than the line diff does",
                         old->size, fresh->size));
  } else {
    av_note(t, av_format("The tree diff is %d edit%s. A line diff of the same change removes %d line%s and adds %d",
                         count, count != 1 ? "s" : "", removed, removed != 1 ? "s" : "", added));
  }
}

ALGOVIZ_TOPIC("developer-tools/syntax-tree-diff", run);
