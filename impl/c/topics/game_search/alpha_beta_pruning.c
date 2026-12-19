// Alpha-beta pruning: minimax that stops looking at a position once it cannot change the answer.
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

static int count_leaves(const Position *position) {
  if (position->moves.len == 0) {
    return 1;
  }
  int total = 0;
  for (int k = 0; k < position->moves.len; k++) {
    total += count_leaves(position->moves.items[k]);
  }
  return total;
}

// A bound as text. The infinities stand for "no bound yet".
static const char *bound(int value) {
  if (value >= INFINITY_SCORE) {
    return "+∞";
  }
  if (value <= -INFINITY_SCORE) {
    return "-∞";
  }
  return av_format("%d", value);
}

static const char *window(int alpha, int beta) { return av_format("α=%s β=%s", bound(alpha), bound(beta)); }

// Rule out a position and everything below it: none of it will be looked at.
static void prune(Position *position) {
  av_node_mark(position->view, "rejected");
  for (int k = 0; k < position->moves.len; k++) {
    prune(position->moves.items[k]);
  }
}

typedef struct {
  AvTracer *t;
  int leaves;  // how many leaf scores have been looked at
} AlphaBeta;

// The minimax value of a position, exact whenever it lies strictly between alpha and beta.
//
// Alpha is the score Max can already be sure of from the moves tried on the way down, and
// beta the score Min can be sure of. Outside that window only a bound is returned.
static int alpha_beta(AlphaBeta *search, Position *position, bool maximizing, int alpha, int beta) {
  AvTracer *t = search->t;
  av_enter_with(t, "alphabeta", {"turn", av_str(maximizing ? "max" : "min")}, {"alpha", av_str(bound(alpha))},
                {"beta", av_str(bound(beta))});
  av_node_mark(position->view, "active");
  if (position->moves.len == 0) {
    const int score = av_node_value(position->view);  // the game ends here, or the look-ahead does: the score is given
    search->leaves++;
    av_set(t, "leaves evaluated", av_int(search->leaves));
    av_node_mark(position->view, "visited");
    av_exit(t);
    return score;
  }

  const int low = alpha;  // the window on arrival
  const int high = beta;
  av_node_note(position->view, window(alpha, beta));
  int value = maximizing ? -INFINITY_SCORE : INFINITY_SCORE;
  const int count = position->moves.len;
  for (int k = 0; k < count; k++) {
    const int reply = alpha_beta(search, position->moves.items[k], !maximizing, alpha, beta);
    if (maximizing ? reply > value : reply < value) {
      value = reply;
      position->best = k;
      av_node_set_value(position->view, value);
    }
    if (maximizing && value > alpha) {
      alpha = value;
      av_node_note(position->view, window(alpha, beta));
    }
    if (!maximizing && value < beta) {
      beta = value;
      av_node_note(position->view, window(alpha, beta));
    }
    if (alpha >= beta) {
      if (k + 1 < count) {
        const char *other = maximizing ? "Min" : "Max";
        av_notef(t,
                 "beta %s ≤ alpha %s: %s already has a choice at least as good higher up and will not let play come "
                 "here. The moves not yet tried are pruned",
                 bound(beta), bound(alpha), other);
        for (int rest = k + 1; rest < count; rest++) {
          prune(position->moves.items[rest]);
        }
      }
      break;
    }
  }

  // Inside the window the value is exact; at or beyond an edge it is only a bound.
  if (value <= low) {
    av_node_note(position->view, av_format("≤%d", value));
  } else if (value >= high) {
    av_node_note(position->view, av_format("≥%d", value));
  } else {
    av_node_note(position->view, "");
  }
  av_node_mark(position->view, "visited");
  av_exit(t);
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

// Evaluate a game tree with Max to move at the root.
static void solve(const AvJson *tree, int depth, AvTracer *t) {
  AvNodes *nodes = av_nodes(t, "tree", "tree");
  Position *root = build(tree, depth, true, nodes, NULL);
  AlphaBeta search = {t, 0};
  const int value = alpha_beta(&search, root, true, -INFINITY_SCORE, INFINITY_SCORE);
  const AvInts line = best_line(root);
  const int total = count_leaves(root);
  av_notef(t,
           "Max should play move %d for a score of %d. Alpha-beta looked at %d of the %d leaves; minimax looks at all "
           "%d and gives the same answer",
           line.items[0] + 1, value, search.leaves, total, total);
}

static void run(const AvJson *input, AvTracer *t) { solve(av_get(input, "tree"), (int)av_get_int(input, "depth"), t); }

ALGOVIZ_TOPIC("game-search/alpha-beta-pruning", run);
