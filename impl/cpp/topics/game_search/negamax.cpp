// Negamax with iterative deepening: alpha-beta search written once for both players, run deeper and deeper.
#include <algorithm>
#include <deque>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kInfinity = 1'000'000;  // beyond any score in a tree

// A position in the game. `score` is from Max's point of view: the final score where the game
// ends, and elsewhere an estimate, used when the search has to stop there.
struct Position {
  TracedNode* view;              // the node on screen; it holds the position's value for the player to move
  int score;
  bool max_to_move;
  std::vector<Position*> moves;  // the positions one move away, in input order
  std::vector<int> order;        // the order in which to try the moves: the best of the last pass first
  int best = -1;                 // the move found best by the last search of this position
  bool touched = false;          // whether the last pass changed the node on screen
};

// Owns every position of one game tree. A deque never moves its elements, so pointers to them stay valid.
using Positions = std::deque<Position>;

// Draw a position and everything below it. A node shows its value once searched, and 0 until then.
Position* build(const Json& spec, bool max_to_move, TracedNodes& nodes, Positions& pool, Position* parent = nullptr) {
  const bool leaf = spec["moves"].size() == 0;
  const int score = static_cast<int>(spec["score"].as_int());
  pool.push_back(Position{nodes.create(leaf ? score : 0), score, max_to_move, {}, {}, -1, false});
  Position* position = &pool.back();
  if (parent != nullptr) {
    parent->view->set_child(std::to_string(parent->moves.size()), position->view);
    parent->moves.push_back(position);
  }
  position->view->note(max_to_move ? "Max" : "Min");
  int k = 0;
  for (const Json& move : spec["moves"].as_array()) {
    build(move, !max_to_move, nodes, pool, position);
    position->order.push_back(k);
    k++;
  }
  return position;
}

std::string bound(int value) {
  if (value >= kInfinity) {
    return "+∞";
  }
  if (value <= -kInfinity) {
    return "-∞";
  }
  return std::to_string(value);
}

// Rule out a position and everything below it in this pass.
void prune(Position* position) {
  position->view->mark("rejected");
  position->touched = true;
  for (Position* move : position->moves) {
    prune(move);
  }
}

class Negamax {
 public:
  explicit Negamax(Tracer& t) : t_(t) {}

  int searched = 0;  // positions looked at, over all passes

  // The value of a position for the player to move, looking `depth` moves ahead.
  //
  // Both players maximise their own value, and one player's gain is the other's loss, so a
  // move is worth to the mover the negative of what the position after it is worth to the
  // opponent. As in alpha-beta, the result is exact when it lies strictly between alpha and beta.
  int value(Position* position, int depth, int alpha, int beta) {
    t_.enter("negamax", {{"depth", depth}, {"alpha", bound(alpha)}, {"beta", bound(beta)}});
    position->view->mark("active");
    position->touched = true;
    searched++;
    const int sign = position->max_to_move ? 1 : -1;
    if (position->moves.empty() || depth == 0) {
      const int value = sign * position->score;  // the game is over, or the look-ahead is: use the score or the estimate
      position->view->set_value(value);
      position->view->mark(position->moves.empty() ? "visited" : "frontier");
      t_.exit();
      return value;
    }

    int value = -kInfinity;
    const int count = static_cast<int>(position->order.size());
    for (int tried = 0; tried < count; tried++) {
      const int k = position->order[tried];
      const int reply = -this->value(position->moves[k], depth - 1, -beta, -alpha);
      if (reply > value) {
        value = reply;
        position->best = k;
        position->view->set_value(value);
      }
      alpha = std::max(alpha, value);
      if (alpha >= beta) {
        if (tried + 1 < count) {
          t_.note(bound(value) + " ≥ beta " + bound(beta) +
                  ": the opponent will not allow this. The other moves are pruned");
          for (int rest = tried + 1; rest < count; rest++) {
            prune(position->moves[position->order[rest]]);
          }
        }
        break;
      }
    }
    // Next time, try the best move first and the others in the order they had.
    std::vector<int> order = {position->best};
    for (const int k : position->order) {
      if (k != position->best) {
        order.push_back(k);
      }
    }
    position->order = order;
    position->view->mark("visited");
    t_.exit();
    return value;
  }

 private:
  Tracer& t_;
};

// Clear what the last pass left on screen.
void reset(Position* position) {
  if (position->touched) {
    position->view->mark("idle");
    if (!position->moves.empty()) {
      position->view->set_value(0);
    } else {
      position->view->set_value(position->score);
    }
    position->touched = false;
  }
  for (Position* move : position->moves) {
    reset(move);
  }
}

// Forget what earlier passes learned about the order of moves.
void unordered(Position* position) {
  position->order.clear();
  for (int k = 0; k < static_cast<int>(position->moves.size()); k++) {
    position->order.push_back(k);
  }
  for (Position* move : position->moves) {
    unordered(move);
  }
}

// The moves both players choose from the root on, as far as the last pass looked, marked as the answer.
std::vector<int> best_line(Position* root, int depth) {
  std::vector<int> line;
  Position* position = root;
  position->view->mark("path");
  while (!position->moves.empty() && static_cast<int>(line.size()) < depth) {
    line.push_back(position->best);
    position = position->moves[position->best];
    position->view->mark("path");
  }
  return line;
}

struct Outcome {
  int value;  // the value of the root for Max
  int cost;   // the positions the last pass looked at
};

// Search to depth 1, then 2, and so on to `max_depth`. Each pass tries first the moves the last one found best.
Outcome iterative_deepening(Position* root, int max_depth, TracedGrid& passes, Tracer& t) {
  Negamax search(t);
  int value = 0;
  int cost = 0;
  for (int depth = 1; depth <= max_depth; depth++) {
    if (depth > 1) {
      reset(root);
      t.note("Search again, one move deeper. Every position tries the best move of the last pass first");
    }
    t.set("depth limit", depth);
    const int before = search.searched;
    value = search.value(root, depth, -kInfinity, kInfinity);
    cost = search.searched - before;
    passes.set(depth - 1, 0, value);
    passes.set(depth - 1, 1, root->best + 1);
    passes.set(depth - 1, 2, cost);
  }
  return {value, cost};
}

// Search a game tree with Max to move at the root.
void solve(const Json& tree, int max_depth, Tracer& t) {
  TracedNodes nodes = t.nodes("tree", "tree");
  Positions pool;
  Position* root = build(tree, true, nodes, pool);
  std::vector<std::string> labels;
  for (int d = 1; d <= max_depth; d++) {
    labels.push_back("depth " + std::to_string(d));
  }
  TracedGrid passes = t.table("passes", labels, {"value", "move", "positions"});
  const Outcome outcome = iterative_deepening(root, max_depth, passes, t);
  const std::vector<int> line = best_line(root, max_depth);

  // The deepest pass once more, with every move list in input order, not recorded: what the ordering saved.
  t.pause();
  unordered(root);
  Negamax plain(t);
  plain.value(root, max_depth, -kInfinity, kInfinity);
  t.resume();
  t.note("Max plays move " + std::to_string(line[0] + 1) + " for " + std::to_string(outcome.value));
  if (outcome.cost <= plain.searched) {
    t.note("With the best moves of the earlier passes first, the depth " + std::to_string(max_depth) +
           " pass looked at " + std::to_string(outcome.cost) +
           " positions; with the moves in input order it would have looked at " + std::to_string(plain.searched));
  } else {
    t.note("The depth " + std::to_string(max_depth) + " pass looked at " + std::to_string(outcome.cost) +
           " positions, more than the " + std::to_string(plain.searched) +
           " it would have needed with the moves in input order: the shallower passes put a bad move first");
  }
}

void run(const Json& input, Tracer& t) { solve(input["tree"], static_cast<int>(input["depth"].as_int()), t); }

ALGOVIZ_TOPIC("game-search/negamax", run)

}  // namespace
