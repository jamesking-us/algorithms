// Merkle tree sync: two machines each hold a copy of the same set of files and want to find the files
// that differ without sending them all. Each side summarises its copy as a tree of hashes: a leaf is the
// hash of one file, and every node above is the hash of its two children. Compare the roots; where two
// hashes are equal everything below is equal and is skipped, and where they differ the comparison moves
// down to the children, until it reaches the files that differ.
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

// Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
static int fold16(uint32_t h) { return (int)((h >> 16) ^ (h % 65536)); }

// A 16-bit hash as four hexadecimal digits.
static const char *hex4(int h) {
  const char *digits = "0123456789abcdef";
  char out[5];
  int n = 0;
  for (int shift = 12; shift >= 0; shift -= 4) {
    out[n++] = digits[(h >> shift) % 16];
  }
  out[n] = '\0';
  return av_strdup(out);
}

// A hash tree over the slots of a fixed list of file names. The shape depends only on the number of
// names, so two machines that agree on the names build trees whose nodes correspond one to one. Nodes
// are numbered in the order they are finished: children before their parent, the root last.
typedef struct {
  AvInts hash;
  AvInts left;  // the children of a node, or -1 for a leaf
  AvInts right;
  AvInts file;  // the first file under a node: for a leaf, its own
  int root;
} HashTree;

static int add_node(HashTree *tree, int h, int left, int right, int file) {
  av_push(&tree->hash, h);
  av_push(&tree->left, left);
  av_push(&tree->right, right);
  av_push(&tree->file, file);
  return tree->hash.len - 1;
}

// Build the subtree over `count` files starting at file `first`. Return its top node.
static int build(HashTree *tree, const char *const *names, const char *const *contents, int first, int count) {
  if (count == 1) {
    // A leaf hashes the name with the content; a file that is absent has empty content.
    return add_node(tree, fold16(fnv1a(av_format("%s=%s", names[first], contents[first]))), -1, -1, first);
  }
  const int half = (count + 1) / 2;
  const int left = build(tree, names, contents, first, half);
  const int right = build(tree, names, contents, first + half, count - half);
  return add_node(tree, fold16(fnv1a(av_format("%s%s", hex4(tree->hash.items[left]), hex4(tree->hash.items[right])))),
                  left, right, first);
}

static HashTree new_tree(const char *const *names, const char *const *contents, int n) {
  HashTree tree = {{0}, {0}, {0}, {0}, -1};
  tree.root = build(&tree, names, contents, 0, n);
  return tree;
}

// Draw a tree: one traced node per tree node, showing its hash, with the file name under a leaf.
static AvNode **draw(const HashTree *tree, const char *const *names, AvNodes *nodes) {
  AvNode **picture = AV_NEW(AvNode *, tree->hash.len);
  for (int k = 0; k < tree->hash.len; k++) {
    AvNode *node = av_nodes_create_label(nodes, tree->hash.items[k], hex4(tree->hash.items[k]));
    if (tree->left.items[k] < 0) {
      av_node_note(node, names[tree->file.items[k]]);
    } else {
      av_node_set_left(node, picture[tree->left.items[k]]);
      av_node_set_right(node, picture[tree->right.items[k]]);
    }
    picture[k] = node;
  }
  return picture;
}

typedef struct {
  const HashTree *ours;
  const HashTree *theirs;
  AvNode **picture;
  AvTracer *t;
  int compared;     // how many hashes have been asked for and compared
  AvInts differing;  // the files found to differ
} Sync;

// Compare one node of our tree with the same node of theirs, and go down only if they differ.
static void compare(Sync *s, int node) {
  const int mine = av_node_value(s->picture[node]);
  const int yours = s->theirs->hash.items[node];  // in a real sync this is one request to the other machine
  s->compared++;
  av_set(s->t, "their hash", av_str(hex4(yours)));
  av_set(s->t, "hashes compared", av_int(s->compared));
  if (mine == yours) {
    av_node_mark(s->picture[node], "done");  // everything below is the same: skip it
  } else if (s->ours->left.items[node] < 0) {
    av_node_mark(s->picture[node], "target");
    av_push(&s->differing, s->ours->file.items[node]);
  } else {
    av_node_mark(s->picture[node], "path");
    compare(s, s->ours->left.items[node]);
    compare(s, s->ours->right.items[node]);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Same hash: skip everything below");
  av_legend(t, "path", "Hashes differ: look below");
  av_legend(t, "target", "This file differs");
  const int n = av_len(av_get(input, "names"));
  const char **names = av_as_strs(av_get(input, "names"));
  const char **our_files = av_as_strs(av_get(input, "ours"));
  const char **their_files = av_as_strs(av_get(input, "theirs"));
  const HashTree ours = new_tree(names, our_files, n);
  const HashTree theirs = new_tree(names, their_files, n);
  AvNodes *nodes = av_nodes(t, "our tree", "tree");
  AvNode **picture = draw(&ours, names, nodes);
  Sync sync = {&ours, &theirs, picture, t, 0, {0}};
  compare(&sync, ours.root);
  if (sync.differing.len == 0) {
    av_notef(t, "The roots are equal, so all %d files are: one comparison instead of %d", n, n);
    return;
  }
  const char *found = "";
  for (int k = 0; k < sync.differing.len; k++) {
    const int file = sync.differing.items[k];
    if (our_files[file][0] == '\0') {
      av_notef(t, "File %s exists only on their side: fetch it", names[file]);
    } else if (their_files[file][0] == '\0') {
      av_notef(t, "File %s exists only on our side: send it", names[file]);
    }
    found = av_format("%s%s%s", found, found[0] == '\0' ? "" : ", ", names[file]);
  }
  av_notef(t, "%d hashes compared to find %d of %d files that differ (%s). Comparing the hash of every file takes %d",
           sync.compared, sync.differing.len, n, found, n);
}

ALGOVIZ_TOPIC("developer-tools/merkle-tree-sync", run);
