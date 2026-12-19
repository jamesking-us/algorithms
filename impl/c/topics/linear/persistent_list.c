// A persistent linked list: an update never changes a node. It copies the nodes from the head
// down to the change and shares everything after it, so every earlier version stays intact.
#include "algoviz/topic.h"

static const char *const rest_link = "rest";  // the link from a node to the rest of its list

typedef AV_VEC(AvNode *) NodeList;

// How many nodes come before position `index`, and so must be copied.
static const char *copying(int index) {
  if (index == 0) {
    return "no node before it, so nothing to copy";
  }
  if (index == 1) {
    return "copy the node before it";
  }
  return av_format("copy the %d nodes before it", index);
}

// Every version of a list of integers. A version is nothing but the node it starts at.
//
// Nodes are never changed once they are linked into a version. Setting, inserting or removing
// at position i copies the i nodes before it and links the last copy to nodes that are
// already there, which the new version then shares with the old one.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  NodeList heads;
  NodeList marked;  // nodes the last operation marked
} PersistentList;

// The first and last copies made, and the old node at the position where copying stopped.
typedef struct {
  AvNode *first;
  AvNode *last;
  AvNode *old;
} Prefix;

static AvNode *head(const PersistentList *lists, int version) { return lists->heads.items[version]; }

// The number of versions.
static int count(const PersistentList *lists) { return lists->heads.len; }

// The number of nodes in a version, untraced.
static int length(const PersistentList *lists, int version) {
  int length = 0;
  for (AvNode *node = head(lists, version); node != NULL; node = av_node_child(node, rest_link)) {
    length++;
  }
  return length;
}

static void mark(PersistentList *lists, AvNode *node, const char *state) {
  av_node_mark(node, state);
  av_push(&lists->marked, node);
}

static void clear_marks(PersistentList *lists) {
  for (int k = 0; k < lists->marked.len; k++) {
    av_node_mark(lists->marked.items[k], "idle");
  }
  lists->marked.len = 0;
}

static int add_version(PersistentList *lists, AvNode *first) {
  int number = count(lists);
  av_push(&lists->heads, first);
  if (first != NULL) {
    // Name the versions that start at this node beside it.
    const char *names = "";
    for (int v = 0; v < lists->heads.len; v++) {
      if (lists->heads.items[v] != NULL && av_node_id(lists->heads.items[v]) == av_node_id(first)) {
        names = av_format("%s%s%d", names, names[0] == '\0' ? "v" : " v", v);
      }
    }
    av_node_note(first, names);
  }
  const char *shown = "";
  for (AvNode *node = head(lists, number); node != NULL; node = av_node_child(node, rest_link)) {
    shown = av_format("%s%s%d", shown, shown[0] == '\0' ? "" : " ", av_node_peek(node));
  }
  av_set(lists->t, av_format("v%d", number), av_str(shown[0] == '\0' ? "empty" : shown));
  return number;
}

static PersistentList persistent_list(AvTracer *t, const int *values, int n) {
  PersistentList lists = {t, av_nodes(t, "versions", "tree"), {0}, {0}};
  av_legend(t, "frontier", "New copy");
  av_legend(t, "tree", "Shared");
  AvNode *first = NULL;
  for (int k = n - 1; k >= 0; k--) {  // build from the back
    AvNode *node = av_nodes_create(lists.nodes, values[k]);
    if (first != NULL) {
      av_node_set_child(node, rest_link, first);
    }
    first = node;
  }
  add_version(&lists, first);
  return lists;
}

// Copy the first `index` nodes of a version, linked in the same order.
static Prefix copy_prefix(PersistentList *lists, int version, int index) {
  clear_marks(lists);
  AvNode *first = NULL;
  AvNode *last = NULL;
  AvNode *old = head(lists, version);
  av_nodes_pointer(lists->nodes, "old", old);
  for (int k = 0; k < index; k++) {
    int value = av_node_value(old);
    AvNode *copy = av_nodes_create(lists->nodes, value);
    mark(lists, copy, "frontier");
    if (last == NULL) {
      first = copy;
    } else {
      av_node_set_child(last, rest_link, copy);
    }
    last = copy;
    old = av_node_child(old, rest_link);
    av_nodes_pointer(lists->nodes, "old", old);
  }
  return (Prefix){first, last, old};
}

// Link the copied nodes to `rest`, which the new version shares. Returns its first node.
static AvNode *join(PersistentList *lists, AvNode *first, AvNode *last, AvNode *rest) {
  av_nodes_drop(lists->nodes, "old");
  if (rest != NULL) {
    mark(lists, rest, "tree");
  }
  if (last == NULL) {
    return rest;
  }
  if (rest != NULL) {
    av_node_set_child(last, rest_link, rest);
  }
  return first;
}

// A new version with position `index` holding `value`. Returns its number, or -1.
static int set(PersistentList *lists, int version, int index, int value) {
  if (index >= length(lists, version)) {
    av_notef(lists->t, "v%d has no position %d", version, index);
    return -1;
  }
  av_notef(lists->t, "Set position %d of v%d to %d: %s", index, version, value, copying(index));
  Prefix prefix = copy_prefix(lists, version, index);
  AvNode *fresh = av_nodes_create(lists->nodes, value);
  mark(lists, fresh, "frontier");
  if (prefix.last == NULL) {
    prefix.first = fresh;
  } else {
    av_node_set_child(prefix.last, rest_link, fresh);
  }
  return add_version(lists, join(lists, prefix.first, fresh, av_node_child(prefix.old, rest_link)));
}

// A new version with `value` inserted before position `index`. Returns its number, or -1.
static int insert(PersistentList *lists, int version, int index, int value) {
  if (index > length(lists, version)) {
    av_notef(lists->t, "v%d has no position %d", version, index);
    return -1;
  }
  av_notef(lists->t, "Insert %d at position %d of v%d: %s", value, index, version, copying(index));
  Prefix prefix = copy_prefix(lists, version, index);
  AvNode *fresh = av_nodes_create(lists->nodes, value);
  mark(lists, fresh, "frontier");
  if (prefix.last == NULL) {
    prefix.first = fresh;
  } else {
    av_node_set_child(prefix.last, rest_link, fresh);
  }
  return add_version(lists, join(lists, prefix.first, fresh, prefix.old));
}

// A new version without position `index`. Returns its number, or -1.
static int remove_at(PersistentList *lists, int version, int index) {
  if (index >= length(lists, version)) {
    av_notef(lists->t, "v%d has no position %d", version, index);
    return -1;
  }
  av_notef(lists->t, "Remove position %d of v%d: %s", index, version, copying(index));
  Prefix prefix = copy_prefix(lists, version, index);
  return add_version(lists, join(lists, prefix.first, prefix.last, av_node_child(prefix.old, rest_link)));
}

// The value at position `index` of a version, stored in *out: a walk from that version's first node.
static bool get(PersistentList *lists, int version, int index, int *out) {
  clear_marks(lists);
  AvNode *node = head(lists, version);
  av_nodes_pointer(lists->nodes, "cur", node);
  for (int k = 0; k < index; k++) {
    if (node == NULL) {
      break;
    }
    node = av_node_child(node, rest_link);
    av_nodes_pointer(lists->nodes, "cur", node);
  }
  if (node == NULL) {
    av_nodes_drop(lists->nodes, "cur");
    av_notef(lists->t, "v%d has no position %d", version, index);
    return false;
  }
  int value = av_node_value(node);
  mark(lists, node, "path");
  av_nodes_drop(lists->nodes, "cur");
  av_notef(lists->t, "Position %d of v%d holds %d", index, version, value);
  *out = value;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  PersistentList lists = persistent_list(t, av_as_ints(values), av_len(values));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    int version = (int)av_at_int(operation, 1);
    int value;
    if (version >= count(&lists)) {
      av_notef(t, "There is no v%d", version);
    } else if (strcmp(name, "set") == 0) {
      set(&lists, version, (int)av_at_int(operation, 2), (int)av_at_int(operation, 3));
    } else if (strcmp(name, "insert") == 0) {
      insert(&lists, version, (int)av_at_int(operation, 2), (int)av_at_int(operation, 3));
    } else if (strcmp(name, "remove") == 0) {
      remove_at(&lists, version, (int)av_at_int(operation, 2));
    } else if (strcmp(name, "push_front") == 0) {
      insert(&lists, version, 0, (int)av_at_int(operation, 2));
    } else if (strcmp(name, "pop_front") == 0) {
      remove_at(&lists, version, 0);
    } else if (strcmp(name, "get") == 0) {
      get(&lists, version, (int)av_at_int(operation, 2), &value);
    }
  }
}

ALGOVIZ_TOPIC("linear/persistent-list", run);
