// A van Emde Boas tree: a set of integers below u split into sqrt(u) clusters of sqrt(u), plus a summary of which clusters are in use, so insert and successor take O(log log u).
#include "algoviz/topic.h"

typedef AV_VEC(AvNode *) NodeList;

// One van Emde Boas structure over the universe 0..u-1, u = 2, 4, 16, 256, ...
//
// Its box shows its minimum and maximum (one number if they are equal, none if it is empty).
// The minimum is kept only here; every other value x is also in cluster high(x), as low(x).
// The summary is a structure over 0..sqrt(u)-1 holding the numbers of the clusters in use.
// Clusters and the summary are made the first time something goes into them.
typedef struct Veb Veb;
struct Veb {
  int u;
  int root_u;
  AvNode *box;
  Veb *summary;
  Veb **clusters;  // root_u of them when u > 2, each NULL until used
};

static Veb *veb_new(AvNodes *nodes, int universe) {
  Veb *v = AV_NEW(Veb, 1);
  v->u = universe;
  v->root_u = 2;
  v->box = av_nodes_create_keys(nodes, NULL, 0);
  while (v->root_u * v->root_u < v->u) v->root_u *= v->root_u;  // sqrt(u): u is 2 to the power of a power of two
  av_node_note(v->box, av_format("u=%d", v->u));
  if (v->u > 2) v->clusters = AV_NEW(Veb *, v->root_u);
  return v;
}

static bool veb_empty(const Veb *v) { return av_node_key_count(v->box) == 0; }
static int veb_minimum(Veb *v) { return av_node_key(v->box, 0); }
static int veb_maximum(Veb *v) { return av_node_key(v->box, av_node_key_count(v->box) - 1); }
static void set_min_max(Veb *v, int lo, int hi) {
  if (lo == hi) {
    av_node_set_keys(v->box, &lo, 1);
  } else {
    av_node_set_keys(v->box, ((int[]){lo, hi}), 2);
  }
}

static int high(const Veb *v, int x) { return x / v->root_u; }  // which cluster x belongs to
static int low(const Veb *v, int x) { return x % v->root_u; }   // where x is within its cluster
static int veb_index(const Veb *v, int high, int low) { return high * v->root_u + low; }

typedef struct {
  AvTracer *t;
  AvNodes *nodes;
  Veb *root;
  NodeList marked;  // boxes the last operation visited
} VanEmdeBoasTree;

static void visit(VanEmdeBoasTree *tree, Veb *v) {
  for (int k = 0; k < tree->marked.len; k++) {
    if (tree->marked.items[k] == v->box) return;
  }
  av_node_mark(v->box, "active");
  av_push(&tree->marked, v->box);
}

static void clear_marks(VanEmdeBoasTree *tree) {
  for (int k = 0; k < tree->marked.len; k++) {
    av_node_mark(tree->marked.items[k], "idle");
  }
  tree->marked.len = 0;
}

// Cluster h of v, made now if it has never been used.
static Veb *cluster_of(VanEmdeBoasTree *tree, Veb *v, int h) {
  if (v->clusters[h] == NULL) {
    v->clusters[h] = veb_new(tree->nodes, v->root_u);
    av_node_set_child(v->box, av_format("c%d", h), v->clusters[h]->box);
  }
  return v->clusters[h];
}

static Veb *summary_of(VanEmdeBoasTree *tree, Veb *v) {
  if (v->summary == NULL) {
    v->summary = veb_new(tree->nodes, v->root_u);
    av_node_set_child(v->box, "summary", v->summary->box);
  }
  return v->summary;
}

static void insert_into(VanEmdeBoasTree *tree, Veb *v, int x) {
  visit(tree, v);
  if (veb_empty(v)) {
    set_min_max(v, x, x);  // an empty structure takes x as its minimum and maximum, and nothing below changes
    return;
  }
  int lo = veb_minimum(v);
  int hi = veb_maximum(v);
  if (x == lo || x == hi) return;  // already in the set
  if (x < lo) {
    av_notef(tree->t, "%d is the new minimum here; the old minimum, %d, goes down instead", x, lo);
    set_min_max(v, x, hi);
    x = lo;
  }
  if (v->u > 2) {
    int h = high(v, x);
    Veb *cluster = cluster_of(tree, v, h);
    if (veb_empty(cluster)) {
      // The only recursive call that does real work: the cluster's own insert is O(1).
      av_notef(tree->t, "%d goes to cluster %d as %d. The cluster is empty: record %d in the summary", x, h, low(v, x),
               h);
      insert_into(tree, summary_of(tree, v), h);
      visit(tree, cluster);
      set_min_max(cluster, low(v, x), low(v, x));
    } else {
      av_notef(tree->t, "%d goes to cluster %d as %d", x, h, low(v, x));
      insert_into(tree, cluster, low(v, x));
    }
  }
  if (x > hi) {
    int lowest = veb_minimum(v);
    set_min_max(v, lowest, x);
  }
}

// The smallest value in v larger than x into *out; false if there is none.
static bool successor_in(VanEmdeBoasTree *tree, Veb *v, int x, int *out) {
  visit(tree, v);
  if (veb_empty(v)) return false;
  if (v->u == 2) {
    if (x == 0 && veb_maximum(v) == 1) {
      *out = 1;
      return true;
    }
    return false;
  }
  int lo = veb_minimum(v);
  if (x < lo) {
    av_notef(tree->t, "%d is below the minimum here: the answer is the minimum, %d", x, lo);
    *out = lo;
    return true;
  }
  int h = high(v, x);
  int l = low(v, x);
  Veb *cluster = v->clusters[h];
  if (cluster != NULL && !veb_empty(cluster)) {
    visit(tree, cluster);
    if (l < veb_maximum(cluster)) {
      // The answer is in x's own cluster: one recursive call, and the summary is not needed.
      av_notef(tree->t, "%d is %d in cluster %d, below the cluster's maximum: look inside the cluster", x, l, h);
      int offset = 0;
      successor_in(tree, cluster, l, &offset);
      *out = veb_index(v, h, offset);
      return true;
    }
  }
  // Otherwise it is the minimum of the next cluster in use, which the summary knows.
  av_notef(tree->t, "Nothing after %d in cluster %d: ask the summary for the next cluster in use", x, h);
  if (v->summary == NULL) return false;
  int next_cluster;
  if (!successor_in(tree, v->summary, h, &next_cluster)) return false;
  Veb *next = v->clusters[next_cluster];
  visit(tree, next);
  av_notef(tree->t, "The answer is the minimum of cluster %d", next_cluster);
  int offset = veb_minimum(next);
  *out = veb_index(v, next_cluster, offset);
  return true;
}

static void insert(VanEmdeBoasTree *tree, int x) {
  clear_marks(tree);
  av_notef(tree->t, "Insert %d", x);
  insert_into(tree, tree->root, x);
}

// The smallest value in the set that is larger than x into *out; false if there is none.
static bool successor(VanEmdeBoasTree *tree, int x, int *out) {
  clear_marks(tree);
  av_notef(tree->t, "Successor of %d", x);
  bool found = successor_in(tree, tree->root, x, out);
  if (found) {
    av_set(tree->t, "successor", av_int(*out));
  } else {
    av_set(tree->t, "successor", av_str("none"));
  }
  return found;
}

static void apply(VanEmdeBoasTree *tree, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  int found;
  if (strcmp(name, "insert") == 0) {
    insert(tree, (int)av_at_int(operation, 1));
  } else if (strcmp(name, "successor") == 0) {
    successor(tree, (int)av_at_int(operation, 1), &found);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  VanEmdeBoasTree tree = {t, av_nodes(t, "tree", "tree"), NULL, {0}};
  tree.root = veb_new(tree.nodes, (int)av_get_int(input, "universe"));
  av_nodes_pointer(tree.nodes, "root", tree.root->box);
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&tree, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("trees/van-emde-boas-tree", run);
