// Negamax with iterative deepening: alpha-beta search written once for both players, run deeper and deeper.
#include "algoviz/topic.h"

enum { INFINITY_SCORE = 1000000 };  // beyond any score in a tree

typedef struct Position Position;

// A position in the game. `score` is from Max's point of view: the final score where the game
// ends, and elsewhere an estimate, used when the search has to stop there.
struct Position {
  AvNode *view;  // the node on screen; it holds the position's value for the player to move
  int score;
  bool max_to_move;
  AV_VEC(Position *) moves;  // the positions one move away, in input order
  AvInts order;              // the order in which to try the moves: the best of the last pass first
  int best;                  // the move found best by the last search of this position
  bool touched;              // whether the last pass changed the node on screen
};

// Draw a position and everything below it. A node shows its value once searched, and 0 until then.
// Every position lives until the end of the run, so pointers to them stay valid.
static Position *build(const AvJson *spec, bool max_to_move, AvNodes *nodes, Position *parent) {
  const AvJson *moves = av_get(spec, "moves");
  const bool leaf = av_len(moves) == 0;
  const int score = (int)av_get_int(spec, "score");
  Position *position = AV_NEW(Position, 1);
  *position = (Position){av_nodes_create(nodes, leaf ? score : 0), score, max_to_move, {0}, {0}, -1, false};
  if (parent != NULL) {
    av_node_set_child(parent->view, av_format("%d", parent->moves.len), position->view);
    av_push(&parent->moves, position);
  }
  av_node_note(position->view, max_to_move ? "Max" : "Min");
  for (int k = 0; k < av_len(moves); k++) {
    build(av_at(moves, k), !max_to_move, nodes, position);
    av_push(&position->order, k);
  }
  return position;
}

static const char *bound(int value) {
  if (value >= INFINITY_SCORE) {
    return "+∞";
  }
  if (value <= -INFINITY_SCORE) {
    return "-∞";
  }
  return av_format("%d", value);
}

// Rule out a position and everything below it in this pass.
static void prune(Position *position) {
  av_node_mark(position->view, "rejected");
  position->touched = true;
  for (int k = 0; k < position->moves.len; k++) {
    prune(position->moves.items[k]);
  }
}

typedef struct {
  AvTracer *t;
  int searched;  // positions looked at, over all passes
} Negamax;

// The value of a position for the player to move, looking `depth` moves ahead.
//
// Both players maximise their own value, and one player's gain is the other's loss, so a
// move is worth to the mover the negative of what the position after it is worth to the
// opponent. As in alpha-beta, the result is exact when it lies strictly between alpha and beta.
static int negamax_value(Negamax *n, Position *position, int depth, int alpha, int beta) {
  av_enter_with(n->t, "negamax", {"depth", av_int(depth)}, {"alpha", av_str(bound(alpha))},
                {"beta", av_str(bound(beta))});
  av_node_mark(position->view, "active");
  position->touched = true;
  n->searched++;
  const int sign = position->max_to_move ? 1 : -1;
  if (position->moves.len == 0 || depth == 0) {
    const int value = sign * position->score;  // the game is over, or the look-ahead is: use the score or the estimate
    av_node_set_value(position->view, value);
    av_node_mark(position->view, position->moves.len == 0 ? "visited" : "frontier");
    av_exit(n->t);
    return value;
  }

  int value = -INFINITY_SCORE;
  const int count = position->order.len;
  for (int tried = 0; tried < count; tried++) {
    const int k = position->order.items[tried];
    const int reply = -negamax_value(n, position->moves.items[k], depth - 1, -beta, -alpha);
    if (reply > value) {
      value = reply;
      position->best = k;
      av_node_set_value(position->view, value);
    }
    alpha = alpha < value ? value : alpha;
    if (alpha >= beta) {
      if (tried + 1 < count) {
        av_note(n->t, av_format("%s ≥ beta %s: the opponent will not allow this. The other moves are pruned",
                                bound(value), bound(beta)));
        for (int rest = tried + 1; rest < count; rest++) {
          prune(position->moves.items[position->order.items[rest]]);
        }
      }
      break;
    }
  }
  // Next time, try the best move first and the others in the order they had.
  AvInts order = {0};
  av_push(&order, position->best);
  for (int i = 0; i < position->order.len; i++) {
    const int k = position->order.items[i];
    if (k != position->best) {
      av_push(&order, k);
    }
  }
  position->order = order;
  av_node_mark(position->view, "visited");
  av_exit(n->t);
  return value;
}

// Clear what the last pass left on screen.
static void reset(Position *position) {
  if (position->touched) {
    av_node_mark(position->view, "idle");
    if (position->moves.len > 0) {
      av_node_set_value(position->view, 0);
    } else {
      av_node_set_value(position->view, position->score);
    }
    position->touched = false;
  }
  for (int k = 0; k < position->moves.len; k++) {
    reset(position->moves.items[k]);
  }
}

// Forget what earlier passes learned about the order of moves.
static void unordered(Position *position) {
  position->order.len = 0;
  for (int k = 0; k < position->moves.len; k++) {
    av_push(&position->order, k);
  }
  for (int k = 0; k < position->moves.len; k++) {
    unordered(position->moves.items[k]);
  }
}

// The moves both players choose from the root on, as far as the last pass looked, marked as the answer.
static AvInts best_line(Position *root, int depth) {
  AvInts line = {0};
  Position *position = root;
  av_node_mark(position->view, "path");
  while (position->moves.len > 0 && line.len < depth) {
    av_push(&line, position->best);
    position = position->moves.items[position->best];
    av_node_mark(position->view, "path");
  }
  return line;
}

typedef struct {
  int value;  // the value of the root for Max
  int cost;   // the positions the last pass looked at
} Outcome;

// Search to depth 1, then 2, and so on to `max_depth`. Each pass tries first the moves the last one found best.
static Outcome iterative_deepening(Position *root, int max_depth, AvGrid *passes, AvTracer *t) {
  Negamax search = {t, 0};
  int value = 0;
  int cost = 0;
  for (int depth = 1; depth <= max_depth; depth++) {
    if (depth > 1) {
      reset(root);
      av_note(t, "Search again, one move deeper. Every position tries the best move of the last pass first");
    }
    av_set(t, "depth limit", av_int(depth));
    const int before = search.searched;
    value = negamax_value(&search, root, depth, -INFINITY_SCORE, INFINITY_SCORE);
    cost = search.searched - before;
    av_grid_set(passes, depth - 1, 0, value);
    av_grid_set(passes, depth - 1, 1, root->best + 1);
    av_grid_set(passes, depth - 1, 2, cost);
  }
  return (Outcome){value, cost};
}

// Search a game tree with Max to move at the root.
static void solve(const AvJson *tree, int max_depth, AvTracer *t) {
  AvNodes *nodes = av_nodes(t, "tree", "tree");
  Position *root = build(tree, true, nodes, NULL);
  const char **labels = AV_NEW(const char *, max_depth);
  for (int d = 1; d <= max_depth; d++) {
    labels[d - 1] = av_format("depth %d", d);
  }
  static const char *const columns[] = {"value", "move", "positions"};
  AvGrid *passes = av_table(t, "passes", labels, max_depth, columns, 3);
  const Outcome outcome = iterative_deepening(root, max_depth, passes, t);
  const AvInts line = best_line(root, max_depth);

  // The deepest pass once more, with every move list in input order, not recorded: what the ordering saved.
  av_pause(t);
  unordered(root);
  Negamax plain = {t, 0};
  negamax_value(&plain, root, max_depth, -INFINITY_SCORE, INFINITY_SCORE);
  av_resume(t);
  av_note(t, av_format("Max plays move %d for %d", line.items[0] + 1, outcome.value));
  if (outcome.cost <= plain.searched) {
    av_note(t, av_format("With the best moves of the earlier passes first, the depth %d pass looked at %d positions; "
                         "with the moves in input order it would have looked at %d",
                         max_depth, outcome.cost, plain.searched));
  } else {
    av_note(t, av_format("The depth %d pass looked at %d positions, more than the %d it would have needed with the "
                         "moves in input order: the shallower passes put a bad move first",
                         max_depth, outcome.cost, plain.searched));
  }
}

static void run(const AvJson *input, AvTracer *t) { solve(av_get(input, "tree"), (int)av_get_int(input, "depth"), t); }

ALGOVIZ_TOPIC("game-search/negamax", run);
