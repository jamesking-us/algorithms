// Minimax: the value of a game tree when one player maximises the score and the other minimises it.
#include <deque>
#include <string>
#include <utility>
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

class Minimax {
 public:
  explicit Minimax(Tracer& t) : t_(t) {}

  // The score the game ends with from here if both players always choose their best move.
  int value(Position* position, bool maximizing) {
    t_.enter("minimax", {{"turn", maximizing ? "max" : "min"}});
    position->view->mark("active");
    int value;
    if (position->moves.empty()) {
      value = position->view->value();  // the game ends here, or the look-ahead does: the score is given
      leaves_++;
      t_.set("leaves evaluated", leaves_);
    } else {
      value = maximizing ? -kInfinity : kInfinity;
      for (int k = 0; k < static_cast<int>(position->moves.size()); k++) {
        const int reply = this->value(position->moves[k], !maximizing);
        if (maximizing ? reply > value : reply < value) {
          value = reply;
          position->best = k;
        }
      }
      position->view->set_value(value);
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

// Evaluate a game tree with Max to move at the root. Returns its value and the best line of play.
std::pair<int, std::vector<int>> solve(const Json& tree, int depth, Tracer& t) {
  TracedNodes nodes = t.nodes("tree", "tree");
  Positions pool;
  Position* root = build(tree, depth, true, nodes, pool);
  const int value = Minimax(t).value(root, true);
  std::vector<int> line = best_line(root);
  t.note("Max should play move " + std::to_string(line[0] + 1) +
         ": with best play on both sides the game ends at " + std::to_string(value));
  return {value, line};
}

void run(const Json& input, Tracer& t) {
  solve(input["tree"], static_cast<int>(input["depth"].as_int()), t);
}

ALGOVIZ_TOPIC("game-search/minimax", run)

}  // namespace
