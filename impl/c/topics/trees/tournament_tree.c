// A tournament tree (winner tree): merge k sorted runs by playing matches up a binary tree, and after each output replay only the matches on one path.
#include "algoviz/topic.h"

enum { NOBODY = -1 };  // a node whose runs are all used up

static const char *run_name(int r) { return av_format("run %c", (char)('A' + r)); }

// A winner tree over k sorted runs, stored as a binary heap is.
//
// Leaf r holds the head of run r: the smallest value of the run not yet output. Every inner
// node holds the winner of the match between its two children, the smaller value, so the root
// holds the smallest head of all. The number of leaves is k rounded up to a power of two;
// the extra leaves hold runs that are empty from the start.
typedef struct {
  AvTracer *t;
  int k;
  int leaves;
  AvArray **runs;
  int *cursor;  // the position of each run's head
  AvArray *tree;
  int *who;  // which run each node's value came from
  int total;
  AvArray *output;
  AvInts marked;  // tree nodes the last replay marked
} TournamentTree;

static int leaves_for(int k) {
  int leaves = 1;
  while (leaves < k) leaves *= 2;
  return leaves;
}

static TournamentTree tournament_tree_new(AvTracer *t, const AvJson *runs) {
  TournamentTree tree = {t, av_len(runs), 0, NULL, NULL, NULL, NULL, 0, NULL, {0}};
  tree.leaves = leaves_for(tree.k);
  tree.runs = AV_NEW(AvArray *, tree.k);
  for (int r = 0; r < tree.k; ++r) {
    tree.runs[r] = av_array_json(t, run_name(r), av_at(runs, r));
  }
  tree.cursor = AV_NEW(int, tree.k);
  tree.tree = av_heap_array(t, "tree", AV_NEW(int, 2 * tree.leaves - 1), 2 * tree.leaves - 1);
  av_array_range(tree.tree, "heap", 0, 2 * tree.leaves - 2);
  tree.who = AV_NEW(int, 2 * tree.leaves - 1);
  for (int node = 0; node < 2 * tree.leaves - 1; node++) tree.who[node] = NOBODY;
  for (int r = 0; r < tree.k; ++r) tree.total += av_len(av_at(runs, r));
  tree.output = av_array(t, "output", AV_NEW(int, tree.total), tree.total);
  av_array_extent(tree.output, 0, tree.total);
  return tree;
}

static int who(const TournamentTree *tree, int node) { return tree->who[node]; }

// Leaf r takes the head of run r, or is out of the game if the run is used up.
static void load_leaf(TournamentTree *tree, int r) {
  int leaf = tree->leaves - 1 + r;
  if (r < tree->k && tree->cursor[r] < av_array_size(tree->runs[r])) {
    AvArray *run = tree->runs[r];
    av_array_pointer(run, "head", tree->cursor[r]);
    int head = av_array_get(run, tree->cursor[r]);
    av_array_set(tree->tree, leaf, head);
    tree->who[leaf] = r;
  } else {
    if (r < tree->k) {
      av_array_pointer(tree->runs[r], "head", -1);
    }
    tree->who[leaf] = NOBODY;
    av_array_set(tree->tree, leaf, 0);
    av_array_mark(tree->tree, leaf, "rejected");
  }
}

// The match at an inner node: the smaller of its children's values goes up; on a tie the left one.
static void play(TournamentTree *tree, int node) {
  int left = 2 * node + 1;
  int right = 2 * node + 2;
  if (who(tree, left) == NOBODY && who(tree, right) == NOBODY) {
    tree->who[node] = NOBODY;
    av_array_set(tree->tree, node, 0);
    av_array_mark(tree->tree, node, "rejected");
    return;
  }
  int winner;
  if (who(tree, right) == NOBODY) {
    winner = left;  // a walkover: the right side has no runs left
  } else if (who(tree, left) == NOBODY) {
    winner = right;
  } else if (av_array_less(tree->tree, right, left)) {
    winner = right;
  } else {
    winner = left;
  }
  tree->who[node] = who(tree, winner);
  int value = av_array_get(tree->tree, winner);
  av_array_set(tree->tree, node, value);
}

static void mark(TournamentTree *tree, int node) {
  av_array_mark(tree->tree, node, "active");
  av_push(&tree->marked, node);
}

// Unmark the path the last replay walked, except nodes that are out of the game.
static void clear_marks(TournamentTree *tree) {
  for (int k = 0; k < tree->marked.len; k++) {
    int node = tree->marked.items[k];
    if (who(tree, node) != NOBODY) {
      av_array_mark(tree->tree, node, "idle");
    }
  }
  tree->marked.len = 0;
}

// Put each run's head in its leaf, then play every match from the bottom level up.
static void build(TournamentTree *tree) {
  av_note(tree->t, "Each leaf takes the head of its run");
  for (int r = 0; r < tree->leaves; ++r) {
    load_leaf(tree, r);
  }
  av_note(tree->t, "Play every match, from the last inner node back to the root: the smaller value wins");
  for (int node = tree->leaves - 2; node >= 0; --node) {
    play(tree, node);
  }
}

// Output the root's value, take the next value from its run, and replay the matches on that leaf's path.
static AvInts merge(TournamentTree *tree) {
  AvInts merged = {0};
  while (tree->who[0] != NOBODY) {
    int winner = tree->who[0];
    int value = av_array_get(tree->tree, 0);
    av_array_set(tree->output, merged.len, value);
    av_push(&merged, value);
    av_array_mark(tree->runs[winner], tree->cursor[winner], "done");
    ++tree->cursor[winner];
    clear_marks(tree);
    av_set(tree->t, "winner", av_str(run_name(winner)));
    int leaf = tree->leaves - 1 + winner;
    load_leaf(tree, winner);
    int node = leaf;
    while (node > 0) {  // only the matches on the path from this leaf can change
      node = (node - 1) / 2;
      mark(tree, node);
      play(tree, node);
    }
  }
  clear_marks(tree);
  av_note(tree->t, "Every run is used up: the merge is complete");
  return merged;
}

static void run(const AvJson *input, AvTracer *t) {
  TournamentTree tree = tournament_tree_new(t, av_get(input, "runs"));
  build(&tree);
  merge(&tree);
}

ALGOVIZ_TOPIC("trees/tournament-tree", run);
