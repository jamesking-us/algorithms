// An ordered set: a set that keeps its keys in order, so it can answer "what is the nearest key?".
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// A set of integers kept in a binary search tree.
//
// A hash set can only say whether a key is present. This one can also find the smallest
// and largest keys, the nearest key on either side of a value, and every key in a range.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvNode *root;
  int count;
  NodeList shown;  // nodes marked by the last range query
  bool best_shown;
} OrderedSet;

// Take down what the previous query left on screen.
static void tidy(OrderedSet *set) {
  if (set->best_shown) {
    av_nodes_drop(set->nodes, "best");
    set->best_shown = false;
  }
  for (int k = 0; k < set->shown.len; k++) {
    av_node_mark(set->shown.items[k], "idle");
  }
  set->shown.len = 0;
}

// Add a key. Returns false if it was already there.
static bool add(OrderedSet *set, int key) {
  tidy(set);
  if (set->root == NULL) {
    set->root = av_nodes_create(set->nodes, key);
    av_nodes_pointer(set->nodes, "root", set->root);
    set->count++;
    return true;
  }
  AvNode *cur = set->root;
  while (true) {
    av_nodes_pointer(set->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (key == here) {
      av_nodes_drop(set->nodes, "cur");
      return false;
    }
    if (key < here) {
      if (av_node_left(cur) == NULL) {
        av_node_set_left(cur, av_nodes_create(set->nodes, key));
        break;
      }
      cur = av_node_left(cur);
    } else {
      if (av_node_right(cur) == NULL) {
        av_node_set_right(cur, av_nodes_create(set->nodes, key));
        break;
      }
      cur = av_node_right(cur);
    }
  }
  av_nodes_drop(set->nodes, "cur");
  set->count++;
  return true;
}

static bool contains(OrderedSet *set, int key) {
  tidy(set);
  AvNode *cur = set->root;
  bool found = false;
  while (cur != NULL && !found) {
    av_nodes_pointer(set->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (key == here) {
      found = true;
    } else if (key < here) {
      cur = av_node_left(cur);
    } else {
      cur = av_node_right(cur);
    }
  }
  if (set->root != NULL) {
    av_nodes_drop(set->nodes, "cur");
  }
  return found;
}

// The smallest key, stored in *out: keep going left. False if the set is empty.
static bool first(OrderedSet *set, int *out) {
  tidy(set);
  if (set->root == NULL) {
    return false;
  }
  AvNode *cur = set->root;
  av_nodes_pointer(set->nodes, "cur", cur);
  while (av_node_left(cur) != NULL) {
    cur = av_node_left(cur);
    av_nodes_pointer(set->nodes, "cur", cur);
  }
  int key = av_node_value(cur);
  av_nodes_drop(set->nodes, "cur");
  *out = key;
  return true;
}

// The largest key, stored in *out: keep going right. False if the set is empty.
static bool last(OrderedSet *set, int *out) {
  tidy(set);
  if (set->root == NULL) {
    return false;
  }
  AvNode *cur = set->root;
  av_nodes_pointer(set->nodes, "cur", cur);
  while (av_node_right(cur) != NULL) {
    cur = av_node_right(cur);
    av_nodes_pointer(set->nodes, "cur", cur);
  }
  int key = av_node_value(cur);
  av_nodes_drop(set->nodes, "cur");
  *out = key;
  return true;
}

// The largest key that is x or smaller, stored in *out; false if every key is larger.
static bool floor_key(OrderedSet *set, int x, int *out) {
  tidy(set);
  AvNode *best = NULL;
  AvNode *cur = set->root;
  while (cur != NULL) {
    av_nodes_pointer(set->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (here > x) {
      cur = av_node_left(cur);  // too large, and so is everything to its right
    } else {
      // Small enough. Anything better is larger than this key, so it is to the right.
      best = cur;
      av_nodes_pointer(set->nodes, "best", best);
      set->best_shown = true;
      if (here == x) {
        break;
      }
      cur = av_node_right(cur);
    }
  }
  if (set->root != NULL) {
    av_nodes_drop(set->nodes, "cur");
  }
  if (best == NULL) {
    return false;
  }
  *out = av_node_peek(best);
  return true;
}

// The smallest key that is x or larger, stored in *out; false if every key is smaller.
static bool ceiling_key(OrderedSet *set, int x, int *out) {
  tidy(set);
  AvNode *best = NULL;
  AvNode *cur = set->root;
  while (cur != NULL) {
    av_nodes_pointer(set->nodes, "cur", cur);
    int here = av_node_value(cur);
    if (here < x) {
      cur = av_node_right(cur);  // too small, and so is everything to its left
    } else {
      // Large enough. Anything better is smaller than this key, so it is to the left.
      best = cur;
      av_nodes_pointer(set->nodes, "best", best);
      set->best_shown = true;
      if (here == x) {
        break;
      }
      cur = av_node_left(cur);
    }
  }
  if (set->root != NULL) {
    av_nodes_drop(set->nodes, "cur");
  }
  if (best == NULL) {
    return false;
  }
  *out = av_node_peek(best);
  return true;
}

static void collect(OrderedSet *set, AvNode *node, int low, int high, AvList *out) {
  if (node == NULL) {
    return;
  }
  av_enter_with(set->t, "collect", {"node", av_int(av_node_peek(node))});
  int here = av_node_value(node);
  if (low < here) {
    collect(set, av_node_left(node), low, high, out);  // the left subtree may hold keys in the range
  }
  if (low <= here && here <= high) {
    av_list_append(out, here);
    av_node_mark(node, "path");
    av_push(&set->shown, node);
  }
  if (here < high) {
    collect(set, av_node_right(node), low, high, out);  // and so may the right
  }
  av_exit(set->t);
}

// Append every key from low to high, in increasing order, to the output.
static void range(OrderedSet *set, int low, int high, AvList *out) {
  tidy(set);
  collect(set, set->root, low, high, out);
}

static void run(const AvJson *input, AvTracer *t) {
  OrderedSet keys = {t, av_nodes(t, "tree", "tree"), NULL, 0, {0}, false};
  AvList *result = NULL;
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int key;
    if (strcmp(name, "add") == 0) {
      add(&keys, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "contains") == 0) {
      contains(&keys, (int)av_at_int(operation, 1));
    } else if (strcmp(name, "first") == 0) {
      if (first(&keys, &key)) {
        av_notef(t, "The smallest key is %d", key);
      } else {
        av_note(t, "The set is empty");
      }
    } else if (strcmp(name, "last") == 0) {
      if (last(&keys, &key)) {
        av_notef(t, "The largest key is %d", key);
      } else {
        av_note(t, "The set is empty");
      }
    } else if (strcmp(name, "floor") == 0) {
      int x = (int)av_at_int(operation, 1);
      if (floor_key(&keys, x, &key)) {
        av_notef(t, "The largest key that is %d or smaller is %d", x, key);
      } else {
        av_notef(t, "No key is %d or smaller", x);
      }
    } else if (strcmp(name, "ceiling") == 0) {
      int x = (int)av_at_int(operation, 1);
      if (ceiling_key(&keys, x, &key)) {
        av_notef(t, "The smallest key that is %d or larger is %d", x, key);
      } else {
        av_notef(t, "No key is %d or larger", x);
      }
    } else if (strcmp(name, "range") == 0) {
      if (result == NULL) {
        result = av_list(t, "result", NULL);
      }
      int low = (int)av_at_int(operation, 1);
      int high = (int)av_at_int(operation, 2);
      range(&keys, low, high, result);
    }
  }
}

ALGOVIZ_TOPIC("hashing/ordered-set", run);
