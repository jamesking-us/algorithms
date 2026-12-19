// Monte Carlo tree search: choose a move by growing a tree of the moves tried so far, guided by random games.
#include "algoviz/topic.h"

static const char *const PLAYERS[2] = {"A", "B"};  // A moves first

typedef struct Position Position;

// A node of the search tree: a pile of stones, and how the games played through it went.
struct Position {
  AvNode *view;
  int stones;
  int mover;  // who made the move that led here: 0 for A, 1 for B
  Position *parent;
  AV_VEC(Position *) children;  // children.items[k] is the position after taking k + 1 stones
  int visits;                   // the games that passed through this position
  int wins;                     // those of them that `mover` won
};

// Newton's method for a fixed number of steps: only + - * and /, so every language gets the same digits.
static double square_root(double x) {
  if (x <= 0.0) {
    return 0.0;
  }
  double root = x > 1.0 ? x : 1.0;
  for (int step = 0; step < 24; step++) {
    root = 0.5 * (root + x / root);
  }
  return root;
}

// Search for the best first move in Nim: take 1 to `max_take` stones, whoever takes the last one wins.
typedef struct {
  int max_take;
  double exploration;
  AvPrng *prng;
  AvTracer *t;
  AvNodes *tree;
  Position *root;
} TreeSearch;

// Every position lives until the end of the run, so pointers to them stay valid.
static Position *add(TreeSearch *s, int stones, int mover, Position *parent) {
  Position *position = AV_NEW(Position, 1);
  *position = (Position){av_nodes_create(s->tree, stones), stones, mover, parent, {0}, 0, 0};
  return position;
}

static TreeSearch tree_search_new(int stones, int max_take, double exploration, AvPrng *prng, AvTracer *t) {
  TreeSearch s = {max_take, exploration, prng, t, av_nodes(t, "tree", "tree"), NULL};
  s.root = add(&s, stones, 1, NULL);  // as if B had just moved: A is to move
  av_node_note(s.root->view, "0/0");
  return s;
}

// UCB1: how well the move has done so far, plus a bonus that is large while it has been tried little.
static double score(const TreeSearch *s, const Position *child) {
  const double won = (double)child->wins / child->visits;
  const double bonus = square_root(av_log((double)child->parent->visits) / child->visits);
  return won + s->exploration * bonus;
}

// Walk down from the root by the best score until a position that still has a move to try, or the end.
static Position *select_leaf(TreeSearch *s) {
  Position *position = s->root;
  int stones = av_node_value(position->view);
  while (stones > 0 && position->children.len == (stones < s->max_take ? stones : s->max_take)) {
    const int moves = position->children.len;
    Position *best = position->children.items[0];
    double best_score = 0.0;
    for (int take = 1; take <= moves; take++) {
      Position *child = position->children.items[take - 1];
      const double child_score = score(s, child);
      av_set(s->t, av_format("score of taking %d", take), av_real(child_score));
      if (take == 1 || child_score > best_score) {
        best = child;
        best_score = child_score;
      }
    }
    position = best;
    stones = av_node_value(position->view);
    for (int take = 1; take <= moves; take++) {
      av_set(s->t, av_format("score of taking %d", take), av_null());
    }
  }
  return position;
}

// Add the position after the first move not tried yet.
static Position *expand(TreeSearch *s, Position *position) {
  const int take = position->children.len + 1;
  Position *child = add(s, position->stones - take, 1 - position->mover, position);
  av_push(&position->children, child);
  av_node_set_child(position->view, av_format("%d", take), child->view);
  return child;
}

// Finish the game from a position with random moves. Returns the winner: 0 for A, 1 for B.
static int playout(TreeSearch *s, const Position *position) {
  int stones = position->stones;
  int player = position->mover;
  if (stones == 0) {
    av_note(s->t, av_format("The game is over here: %s took the last stone and wins", PLAYERS[player]));
    return player;
  }
  const char *story = av_format("A random game from here (%d left):", stones);
  while (stones > 0) {
    player = 1 - player;
    const int take = 1 + av_prng_next_int(s->prng, stones < s->max_take ? stones : s->max_take);
    stones -= take;
    story = av_format("%s %s takes %d", story, PLAYERS[player], take);
    story = av_format("%s%s", story, stones > 0 ? "," : " and wins");
  }
  av_note(s->t, story);
  return player;
}

// Count the game in every position from the new one back up to the root.
static void back_up(Position *position, int winner) {
  while (position != NULL) {
    position->visits++;
    if (position->mover == winner) {
      position->wins++;
    }
    av_node_note(position->view, av_format("%d/%d", position->wins, position->visits));
    position = position->parent;
  }
}

// Run the four steps `iterations` times. Returns how many stones the most visited first move takes.
//
// The first `shown` iterations are recorded in full. After that the walk down the tree and
// the random game are not recorded, only the new node and the counts that change.
static int search(TreeSearch *s, int iterations, int shown) {
  for (int iteration = 1; iteration <= iterations; iteration++) {
    av_set(s->t, "iteration", av_int(iteration));
    if (iteration > shown) {
      av_pause(s->t);
    }
    Position *leaf = select_leaf(s);
    av_resume(s->t);  // a node must never be added unseen
    if (leaf->stones > 0) {
      leaf = expand(s, leaf);
    }
    if (iteration > shown) {
      av_pause(s->t);
    }
    const int winner = playout(s, leaf);
    av_resume(s->t);
    back_up(leaf, winner);
    if (iteration == shown && iteration < iterations) {
      av_note(s->t,
              "Later iterations repeat these four steps. "
              "From here on only the new node and the counts that change are shown");
    }
  }

  Position *best = s->root->children.items[0];
  for (int k = 0; k < s->root->children.len; k++) {
    Position *child = s->root->children.items[k];
    if (child->visits > best->visits) {
      best = child;
    }
  }
  const int take = s->root->stones - best->stones;
  av_node_mark(s->root->view, "path");
  av_node_mark(best->view, "path");
  av_note(s->t, av_format("The search chooses to take %d: %d of the %d games started with that move, and A won %d "
                          "of them",
                          take, best->visits, iterations, best->wins));
  return take;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  TreeSearch s = tree_search_new((int)av_get_int(input, "stones"), (int)av_get_int(input, "max_take"),
                                 av_get_real(input, "exploration"), &prng, t);
  search(&s, (int)av_get_int(input, "iterations"), (int)av_get_int(input, "shown"));
}

ALGOVIZ_TOPIC("game-search/monte-carlo-tree-search", run);
