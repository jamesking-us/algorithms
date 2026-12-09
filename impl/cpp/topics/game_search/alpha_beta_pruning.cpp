// Alpha-beta pruning: minimax that stops looking at a position once it cannot change the answer.
#include <deque>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kInfinity = 1'000'000;  // beyond any score in a tree

// A position in the game: a leaf with a score, or a choice between moves.
struct Position {
  TracedNode* view;              // the node on screen; it holds the position's value once that is known
  std::vector<Position*> moves;  // the positions one move away, in input order
  int best = -1;                 // the move the player whose turn it is should choose
};

// Owns every position of one game tree. A deque never moves its elements, so pointers to them stay valid.
using Positions = std::deque<Position>;

// Draw the positions described by nested lists `depth` levels deep, under `parent` if there is one.
Position* build(const Json& tree, int depth, bool maximizing, TracedNodes& nodes, Positions& pool,
                Position* parent = nullptr) {
  const bool leaf = depth == 0;
  pool.push_back(Position{nodes.create(leaf ? static_cast<int>(tree.as_int()) : 0), {}, -1});
  Position* position = &pool.back();
  if (parent != nullptr) {
    parent->view->set_child(std::to_string(parent->moves.size()), position->view);
    parent->moves.push_back(position);
  }
  if (!leaf) {
    position->view->note(maximizing ? "max" : "min");
    for (const Json& subtree : tree.as_array()) {
      build(subtree, depth - 1, !maximizing, nodes, pool, position);
    }
  }
  return position;
}

int count_leaves(const Position* position) {
  if (position->moves.empty()) {
    return 1;
  }
  int total = 0;
  for (const Position* move : position->moves) {
    total += count_leaves(move);
  }
  return total;
}

// A bound as text. The infinities stand for "no bound yet".
std::string bound(int value) {
  if (value >= kInfinity) {
    return "+∞";
  }
  if (value <= -kInfinity) {
    return "-∞";
  }
  return std::to_string(value);
}

std::string window(int alpha, int beta) {
  return "α=" + bound(alpha) + " β=" + bound(beta);
}

// Rule out a position and everything below it: none of it will be looked at.
void prune(Position* position) {
  position->view->mark("rejected");
  for (Position* move : position->moves) {
    prune(move);
  }
}

class AlphaBeta {
 public:
  explicit AlphaBeta(Tracer& t) : t_(t) {}

  int leaves() const { return leaves_; }

  // The minimax value of a position, exact whenever it lies strictly between alpha and beta.
  //
  // Alpha is the score Max can already be sure of from the moves tried on the way down, and
  // beta the score Min can be sure of. Outside that window only a bound is returned.
  int value(Position* position, bool maximizing, int alpha, int beta) {
    t_.enter("alphabeta", {{"turn", maximizing ? "max" : "min"}, {"alpha", bound(alpha)}, {"beta", bound(beta)}});
    position->view->mark("active");
    if (position->moves.empty()) {
      const int score = position->view->value();  // the game ends here, or the look-ahead does: the score is given
      leaves_++;
      t_.set("leaves evaluated", leaves_);
      position->view->mark("visited");
      t_.exit();
      return score;
    }

    const int low = alpha;  // the window on arrival
    const int high = beta;
    position->view->note(window(alpha, beta));
    int value = maximizing ? -kInfinity : kInfinity;
    const int count = static_cast<int>(position->moves.size());
    for (int k = 0; k < count; k++) {
      const int reply = this->value(position->moves[k], !maximizing, alpha, beta);
      if (maximizing ? reply > value : reply < value) {
        value = reply;
        position->best = k;
        position->view->set_value(value);
      }
      if (maximizing && value > alpha) {
        alpha = value;
        position->view->note(window(alpha, beta));
      }
      if (!maximizing && value < beta) {
        beta = value;
        position->view->note(window(alpha, beta));
      }
      if (alpha >= beta) {
        if (k + 1 < count) {
          const std::string other = maximizing ? "Min" : "Max";
          t_.note("beta " + bound(beta) + " ≤ alpha " + bound(alpha) + ": " + other +
                  " already has a choice at least as good higher up and will not let play come here. " +
                  "The moves not yet tried are pruned");
          for (int rest = k + 1; rest < count; rest++) {
            prune(position->moves[rest]);
          }
        }
        break;
      }
    }

    // Inside the window the value is exact; at or beyond an edge it is only a bound.
    if (value <= low) {
      position->view->note("≤" + std::to_string(value));
    } else if (value >= high) {
      position->view->note("≥" + std::to_string(value));
    } else {
      position->view->note("");
    }
    position->view->mark("visited");
    t_.exit();
    return value;
  }

 private:
  Tracer& t_;
  int leaves_ = 0;  // how many leaf scores have been looked at
};

// The moves both players choose from the root on, marked as the answer.
std::vector<int> best_line(Position* root) {
  std::vector<int> line;
  Position* position = root;
  position->view->mark("path");
  while (!position->moves.empty()) {
    line.push_back(position->best);
    position = position->moves[position->best];
    position->view->mark("path");
  }
  return line;
}

struct Result {
  int value;              // the minimax value of the root
  std::vector<int> line;  // the best line of play
  int leaves;             // how many leaves had to be looked at
};

// Evaluate a game tree with Max to move at the root.
Result solve(const Json& tree, int depth, Tracer& t) {
  TracedNodes nodes = t.nodes("tree", "tree");
  Positions pool;
  Position* root = build(tree, depth, true, nodes, pool);
  AlphaBeta search(t);
  const int value = search.value(root, true, -kInfinity, kInfinity);
  std::vector<int> line = best_line(root);
  const std::string total = std::to_string(count_leaves(root));
  t.note("Max should play move " + std::to_string(line[0] + 1) + " for a score of " + std::to_string(value) +
         ". Alpha-beta looked at " + std::to_string(search.leaves()) + " of the " + total +
         " leaves; minimax looks at all " + total + " and gives the same answer");
  return {value, line, search.leaves()};
}

void run(const Json& input, Tracer& t) {
  solve(input["tree"], static_cast<int>(input["depth"].as_int()), t);
}

ALGOVIZ_TOPIC("game-search/alpha-beta-pruning", run)

}  // namespace
