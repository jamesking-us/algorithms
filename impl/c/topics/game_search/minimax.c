// Minimax: the value of a game tree when one player maximises the score and the other minimises it.
#include "algoviz/topic.h"

enum { INFINITY_SCORE = 1000000 };  // beyond any score in a tree

typedef struct Position Position;
typedef AV_VEC(Position *) Moves;

// A position in the game: a leaf with a score, or a choice between moves.
struct Position {
  AvNode *view;  // the node on screen; it holds the position's value once that is known
  Moves moves;   // the positions one move away, in input order
  int best;      // the move the player whose turn it is should choose
};

// Draw the positions described by nested lists `depth` levels deep, under `parent` if there is one.
// Every position lives until the end of the run, so pointers to them stay valid.
static Position *build(const AvJson *tree, int depth, bool maximizing, AvNodes *nodes, Position *parent) {
  const bool leaf = depth == 0;
  Position *position = AV_NEW(Position, 1);
  *position = (Position){av_nodes_create(nodes, leaf ? (int)av_as_int(tree) : 0), {0}, -1};
  if (parent != NULL) {
    av_node_set_child(parent->view, av_format("%d", parent->moves.len), position->view);
    av_push(&parent->moves, position);
  }
  if (!leaf) {
    av_node_note(position->view, maximizing ? "max" : "min");
    for (int k = 0; k < av_len(tree); k++) {
      build(av_at(tree, k), depth - 1, !maximizing, nodes, position);
    }
  }
  return position;
}

typedef struct {
  AvTracer *t;
  int leaves;  // how many leaf scores have been looked at
} Minimax;

// The score the game ends with from here if both players always choose their best move.
static int minimax_value(Minimax *m, Position *position, bool maximizing) {
  av_enter_with(m->t, "minimax", {"turn", av_str(maximizing ? "max" : "min")});
  av_node_mark(position->view, "active");
  int value;
  if (position->moves.len == 0) {
    value = av_node_value(position->view);  // the game ends here, or the look-ahead does: the score is given
    m->leaves++;
    av_set(m->t, "leaves evaluated", av_int(m->leaves));
  } else {
    value = maximizing ? -INFINITY_SCORE : INFINITY_SCORE;
    for (int k = 0; k < position->moves.len; k++) {
      const int reply = minimax_value(m, position->moves.items[k], !maximizing);
      if (maximizing ? reply > value : reply < value) {
        value = reply;
        position->best = k;
      }
    }
    av_node_set_value(position->view, value);
  }
  av_node_mark(position->view, "visited");
  av_exit(m->t);
  return value;
}

// The moves both players choose from the root on, marked as the answer.
static AvInts best_line(Position *root) {
  AvInts line = {0};
  Position *position = root;
  av_node_mark(position->view, "path");
  while (position->moves.len > 0) {
    av_push(&line, position->best);
    position = position->moves.items[position->best];
    av_node_mark(position->view, "path");
  }
  return line;
}

// Evaluate a game tree with Max to move at the root: its value and the best line of play.
static void solve(const AvJson *tree, int depth, AvTracer *t) {
  AvNodes *nodes = av_nodes(t, "tree", "tree");
  Position *root = build(tree, depth, true, nodes, NULL);
  Minimax minimax = {t, 0};
  const int value = minimax_value(&minimax, root, true);
  const AvInts line = best_line(root);
  av_notef(t, "Max should play move %d: with best play on both sides the game ends at %d", line.items[0] + 1, value);
}

static void run(const AvJson *input, AvTracer *t) { solve(av_get(input, "tree"), (int)av_get_int(input, "depth"), t); }

ALGOVIZ_TOPIC("game-search/minimax", run);
