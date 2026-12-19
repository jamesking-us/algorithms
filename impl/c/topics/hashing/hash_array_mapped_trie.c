// Hash array mapped trie: a persistent map. A key's hash is used two bits at a time, one pair per
// level of the tree, to choose one of four slots. A node stores only the children it has, in slot order,
// and a four-bit bitmap that says which slots those are: the child for a slot is found by counting the
// filled slots before it. Nodes are never changed. An insert copies the nodes on one path from the root
// and shares everything else, so an older version stays valid for as long as its root is kept.
#include "algoviz/topic.h"

enum {
  BITS = 2,    // hash bits used per level
  FAN = 4,     // slots per node: two bits choose one of four
  LEVELS = 4,  // the 8-bit hash is used up after four levels
};
enum Kind { BRANCH, LEAF, CLASH };  // the kinds of node

typedef AV_VEC(AvNode *) NodeList;

// The 32-bit FNV-1a hash of an ASCII string.
static uint32_t fnv1a(const char *text) {
  uint32_t h = 2166136261u;
  for (const char *ch = text; *ch != '\0'; ch++) {
    h ^= (uint32_t)(unsigned char)*ch;
    h *= 16777619u;
  }
  return h;
}

// The low eight bits of the hash: short, so that a path can be read and full collisions are easy to find.
static int short_hash(const char *key) { return (int)(fnv1a(key) % 256u); }

// The two bits of the hash that choose a slot at this level: the lowest pair at the root.
static int slot_of(int h, int level) { return (h >> (BITS * level)) % FAN; }

// How many bits are 1.
static int popcount(int bits) {
  int count = 0;
  while (bits > 0) {
    count += bits % 2;
    bits /= 2;
  }
  return count;
}

// The bitmap as four digits, slot 0 on the left, in the order the children are drawn.
static const char *bitmap_text(int bitmap) {
  char *text = AV_NEW(char, FAN + 1);
  for (int slot = 0; slot < FAN; slot++) text[slot] = (bitmap >> slot & 1) ? '1' : '0';
  return text;
}

// The slots a hash chooses, level by level.
static const char *slots_text(int h) {
  const char *text = "";
  for (int level = 0; level < LEVELS; level++) {
    text = av_format("%s%s%d", text, level > 0 ? "-" : "", slot_of(h, level));
  }
  return text;
}

// A node's children, untraced.
static NodeList children_of(const AvNode *node) {
  NodeList children = {0};
  for (int k = 0; k < av_node_child_count(node); k++) av_push(&children, av_node_child_at(node, k));
  return children;
}

// A map from short strings to integers, with every saved version still readable.
typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  AvInts kind;  // by node number
  AvInts bitmap;
  AvStrs key;
  NodeList marked;
  NodeList saved;  // the roots of the versions that are kept
  AvNode *root;
} Hamt;

static int kind_of(const Hamt *hamt, const AvNode *node) { return hamt->kind.items[av_node_id(node)]; }
static const char *key_of(const Hamt *hamt, const AvNode *node) { return hamt->key.items[av_node_id(node)]; }

static void mark(Hamt *hamt, AvNode *node, const char *state) {
  av_node_mark(node, state);
  av_push(&hamt->marked, node);
}

static void clear_marks(Hamt *hamt) {
  for (int k = 0; k < hamt->marked.len; k++) av_node_mark(hamt->marked.items[k], "idle");
  hamt->marked.len = 0;
}

static AvNode *enrol(Hamt *hamt, AvNode *node, int kind, int bitmap, const char *key) {
  av_push(&hamt->kind, kind);
  av_push(&hamt->bitmap, bitmap);
  av_push(&hamt->key, key);
  mark(hamt, node, "frontier");
  return node;
}

// A new node with a child for each 1 in the bitmap, in slot order.
static AvNode *branch(Hamt *hamt, int bitmap, AvNode *const *children, int count) {
  AvNode *node = av_nodes_create_label(hamt->nodes, bitmap, bitmap_text(bitmap));
  av_node_set_children(node, children, count);
  return enrol(hamt, node, BRANCH, bitmap, "");
}

static AvNode *leaf(Hamt *hamt, const char *key, int value) {
  AvNode *node = av_nodes_create_label(hamt->nodes, value, key);
  av_node_note(node, av_format("%d", value));
  return enrol(hamt, node, LEAF, 0, key);
}

// A node for keys whose whole hashes are equal: a plain list, searched key by key.
static AvNode *clash(Hamt *hamt, AvNode *const *entries, int count) {
  AvNode *node = av_nodes_create_label(hamt->nodes, 0, "same");
  av_node_set_children(node, entries, count);
  return enrol(hamt, node, CLASH, 0, "");
}

// A subtree for two leaves whose hashes agree on every level above `level`: branch until they part.
static AvNode *split(Hamt *hamt, AvNode *old, AvNode *fresh, int level) {
  if (level == LEVELS) return clash(hamt, ((AvNode *[]){old, fresh}), 2);
  const int a = slot_of(short_hash(key_of(hamt, old)), level);
  const int b = slot_of(short_hash(key_of(hamt, fresh)), level);
  if (a == b) {
    AvNode *below = split(hamt, old, fresh, level + 1);
    return branch(hamt, 1 << a, &below, 1);
  }
  if (a < b) return branch(hamt, (1 << a) | (1 << b), ((AvNode *[]){old, fresh}), 2);
  return branch(hamt, (1 << a) | (1 << b), ((AvNode *[]){fresh, old}), 2);
}

// A copy of the branch `node`, which is at `level`, with the key added or replaced below it.
static AvNode *put(Hamt *hamt, AvNode *node, const char *key, int value, int h, int level) {
  const int bitmap = hamt->bitmap.items[av_node_id(node)];
  const int bit = 1 << slot_of(h, level);
  const int index = popcount(bitmap & (bit - 1));  // the filled slots before this one
  NodeList children = children_of(node);
  if ((bitmap & bit) == 0) {
    AvNode *added = leaf(hamt, key, value);
    av_insert(&children, index, added);
    return branch(hamt, bitmap | bit, children.items, children.len);
  }
  AvNode *child = children.items[index];
  AvNode *replacement = NULL;
  if (kind_of(hamt, child) == BRANCH) {
    replacement = put(hamt, child, key, value, h, level + 1);
  } else if (kind_of(hamt, child) == LEAF) {
    AvNode *added = leaf(hamt, key, value);
    if (strcmp(key_of(hamt, child), key) == 0) {
      replacement = added;
    } else {
      replacement = split(hamt, child, added, level + 1);
    }
  } else {
    NodeList entries = {0};
    for (int k = 0; k < av_node_child_count(child); k++) {
      AvNode *entry = av_node_child_at(child, k);
      if (strcmp(key_of(hamt, entry), key) != 0) av_push(&entries, entry);
    }
    AvNode *added = leaf(hamt, key, value);
    av_push(&entries, added);
    replacement = clash(hamt, entries.items, entries.len);
  }
  children.items[index] = replacement;
  return branch(hamt, bitmap, children.items, children.len);
}

static void reach(const AvNode *node, bool *live) {
  const int id = av_node_id(node);
  if (!live[id]) {
    live[id] = true;
    for (int k = 0; k < av_node_child_count(node); k++) reach(av_node_child_at(node, k), live);
  }
}

static void sweep(Hamt *hamt, AvNode *node, bool *live) {
  const int id = av_node_id(node);
  if (!live[id]) {
    live[id] = true;  // freed: not to be visited again
    av_nodes_free(hamt->nodes, node);
    NodeList children = children_of(node);
    for (int k = 0; k < children.len; k++) sweep(hamt, children.items[k], live);
  }
}

// Free the nodes of a replaced root that no kept version and no newer root can reach.
static void release(Hamt *hamt, AvNode *old) {
  bool *live = AV_NEW(bool, hamt->kind.len);
  reach(hamt->root, live);
  for (int k = 0; k < hamt->saved.len; k++) reach(hamt->saved.items[k], live);
  sweep(hamt, old, live);
}

static Hamt *hamt_new(AvTracer *t) {
  Hamt *hamt = AV_NEW(Hamt, 1);
  hamt->t = t;
  hamt->nodes = av_nodes(t, "trie", "tree");
  hamt->root = branch(hamt, 0, NULL, 0);
  av_nodes_pointer(hamt->nodes, "root", hamt->root);
  return hamt;
}

// Make a new version in which the key maps to the value. The old root is untouched.
static void insert(Hamt *hamt, const char *key, int value) {
  clear_marks(hamt);
  AvNode *old = hamt->root;
  const int first_new = hamt->kind.len;  // nodes numbered from here on are made by this insert
  hamt->root = put(hamt, old, key, value, short_hash(key), 0);
  av_nodes_pointer(hamt->nodes, "root", hamt->root);
  release(hamt, old);
  bool kept = false;
  for (int k = 0; k < hamt->saved.len; k++) {
    if (hamt->saved.items[k] == old) kept = true;
  }
  if (kept) {
    NodeList copies = {0};
    for (int k = 0; k < hamt->marked.len; k++) av_push(&copies, hamt->marked.items[k]);
    for (int k = 0; k < copies.len; k++) {
      NodeList children = children_of(copies.items[k]);
      for (int j = 0; j < children.len; j++) {
        AvNode *child = children.items[j];
        if (av_node_id(child) < first_new) mark(hamt, child, "tree");  // the old version has this subtree too
      }
    }
  }
}

// Keep the current version. Returns its number, counting from 1.
static int save(Hamt *hamt) {
  av_push(&hamt->saved, hamt->root);
  av_nodes_pointer(hamt->nodes, av_format("v%d", hamt->saved.len), hamt->root);
  return hamt->saved.len;
}

// The value of the key in a saved version, or in the current one (version 0), stored in *out. False if it has none.
static bool get(Hamt *hamt, const char *key, int version, int *out) {
  clear_marks(hamt);
  const int h = short_hash(key);
  AvNode *node = version == 0 ? hamt->root : hamt->saved.items[version - 1];
  int level = 0;
  while (kind_of(hamt, node) == BRANCH) {
    av_nodes_pointer(hamt->nodes, "cur", node);
    const int slot = slot_of(h, level);
    const int bitmap = hamt->bitmap.items[av_node_id(node)];
    const int bit = 1 << slot;
    if ((bitmap & bit) == 0) {
      mark(hamt, node, "target");
      av_notef(hamt->t, "Slot %d of bitmap %s is 0: no key whose hash goes this way is stored", slot,
               bitmap_text(bitmap));
      av_nodes_drop(hamt->nodes, "cur");
      return false;
    }
    const int index = popcount(bitmap & (bit - 1));
    av_notef(hamt->t, "Slot %d of bitmap %s is 1, with %d filled before it: follow child %d", slot, bitmap_text(bitmap),
             index, index);
    node = av_node_child_at(node, index);
    level++;
  }
  av_nodes_pointer(hamt->nodes, "cur", node);
  NodeList entries = {0};
  if (kind_of(hamt, node) == LEAF) {
    av_push(&entries, node);
  } else {
    entries = children_of(node);
  }
  bool found = false;
  for (int k = 0; k < entries.len; k++) {
    AvNode *entry = entries.items[k];
    if (!found && strcmp(key_of(hamt, entry), key) == 0) {
      mark(hamt, entry, "path");
      *out = av_node_value(entry);
      found = true;
    }
  }
  if (!found) {
    mark(hamt, node, "target");
    av_notef(hamt->t, "The hash leads here, but the key stored here is not \"%s\"", key);
  }
  av_nodes_drop(hamt->nodes, "cur");
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "New node");
  av_legend(t, "tree", "Shared with the saved version");
  av_legend(t, "path", "Found");
  av_legend(t, "target", "Miss decided here");
  Hamt *hamt = hamt_new(t);
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *kind = av_at_str(operation, 0);
    if (strcmp(kind, "insert") == 0) {
      const char *key = av_at_str(operation, 1);
      const int value = (int)av_at_int(operation, 2);
      av_notef(t, "Insert \"%s\" = %d. Its hash chooses slots %s, one per level", key, value,
               slots_text(short_hash(key)));
      insert(hamt, key, value);
    } else if (strcmp(kind, "save") == 0) {
      const int version = save(hamt);
      av_notef(t, "Keep this version as v%d: from now on its nodes may be shared but never changed or freed", version);
    } else if (strcmp(kind, "get") == 0) {
      const char *key = av_at_str(operation, 1);
      const int version = av_len(operation) > 2 ? (int)av_at_int(operation, 2) : 0;
      const char *where = version > 0 ? av_format("v%d", version) : "the current version";
      av_notef(t, "Look up \"%s\" in %s. Its hash chooses slots %s", key, where, slots_text(short_hash(key)));
      int value;
      const bool found = get(hamt, key, version, &value);
      const char *name = av_format("\"%s\" in %s", key, where);
      if (found) {
        av_set(t, name, av_int(value));
      } else {
        av_set(t, name, av_str("none"));
      }
    }
  }
}

ALGOVIZ_TOPIC("hashing/hash-array-mapped-trie", run);
