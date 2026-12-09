// Monte Carlo tree search: choose a move by growing a tree of the moves tried so far, guided by random games.
#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string kPlayers[2] = {"A", "B"};  // A moves first

// A node of the search tree: a pile of stones, and how the games played through it went.
struct Position {
  TracedNode* view;
  int stones;
  int mover;                        // who made the move that led here: 0 for A, 1 for B
  Position* parent;
  std::vector<Position*> children;  // children[k] is the position after taking k + 1 stones
  int visits = 0;                   // the games that passed through this position
  int wins = 0;                     // those of them that `mover` won
};

// Newton's method for a fixed number of steps: only + - * and /, so every language gets the same digits.
double square_root(double x) {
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
class TreeSearch {
 public:
  TreeSearch(int stones, int max_take, double exploration, Prng& prng, Tracer& t)
      : max_take_(max_take), exploration_(exploration), prng_(prng), t_(t), tree_(t.nodes("tree", "tree")) {
    root_ = add(stones, 1, nullptr);  // as if B had just moved: A is to move
    root_->view->note("0/0");
  }

  // Run the four steps `iterations` times. Returns how many stones the most visited first move takes.
  //
  // The first `shown` iterations are recorded in full. After that the walk down the tree and
  // the random game are not recorded, only the new node and the counts that change.
  int search(int iterations, int shown) {
    for (int iteration = 1; iteration <= iterations; iteration++) {
      t_.set("iteration", iteration);
      if (iteration > shown) {
        t_.pause();
      }
      Position* leaf = select();
      t_.resume();  // a node must never be added unseen
      if (leaf->stones > 0) {
        leaf = expand(leaf);
      }
      if (iteration > shown) {
        t_.pause();
      }
      const int winner = playout(leaf);
      t_.resume();
      back_up(leaf, winner);
      if (iteration == shown && iteration < iterations) {
        t_.note("Later iterations repeat these four steps. "
                "From here on only the new node and the counts that change are shown");
      }
    }

    Position* best = root_->children[0];
    for (Position* child : root_->children) {
      if (child->visits > best->visits) {
        best = child;
      }
    }
    const int take = root_->stones - best->stones;
    root_->view->mark("path");
    best->view->mark("path");
    t_.note("The search chooses to take " + std::to_string(take) + ": " + std::to_string(best->visits) + " of the " +
            std::to_string(iterations) + " games started with that move, and A won " + std::to_string(best->wins) +
            " of them");
    return take;
  }

 private:
  Position* add(int stones, int mover, Position* parent) {
    pool_.push_back(Position{tree_.create(stones), stones, mover, parent, {}, 0, 0});
    return &pool_.back();
  }

  // UCB1: how well the move has done so far, plus a bonus that is large while it has been tried little.
  double score(const Position* child) const {
    const double won = static_cast<double>(child->wins) / child->visits;
    const double bonus = square_root(fmath::log(static_cast<double>(child->parent->visits)) / child->visits);
    return won + exploration_ * bonus;
  }

  // Walk down from the root by the best score until a position that still has a move to try, or the end.
  Position* select() {
    Position* position = root_;
    int stones = position->view->value();
    while (stones > 0 && static_cast<int>(position->children.size()) == std::min(max_take_, stones)) {
      const int moves = static_cast<int>(position->children.size());
      Position* best = position->children[0];
      double best_score = 0.0;
      for (int take = 1; take <= moves; take++) {
        Position* child = position->children[take - 1];
        const double child_score = score(child);
        t_.set("score of taking " + std::to_string(take), child_score);
        if (take == 1 || child_score > best_score) {
          best = child;
          best_score = child_score;
        }
      }
      position = best;
      stones = position->view->value();
      for (int take = 1; take <= moves; take++) {
        t_.set("score of taking " + std::to_string(take), nullptr);
      }
    }
    return position;
  }

  // Add the position after the first move not tried yet.
  Position* expand(Position* position) {
    const int take = static_cast<int>(position->children.size()) + 1;
    Position* child = add(position->stones - take, 1 - position->mover, position);
    position->children.push_back(child);
    position->view->set_child(std::to_string(take), child->view);
    return child;
  }

  // Finish the game from a position with random moves. Returns the winner: 0 for A, 1 for B.
  int playout(const Position* position) {
    int stones = position->stones;
    int player = position->mover;
    if (stones == 0) {
      t_.note("The game is over here: " + kPlayers[player] + " took the last stone and wins");
      return player;
    }
    std::string story = "A random game from here (" + std::to_string(stones) + " left):";
    while (stones > 0) {
      player = 1 - player;
      const int take = 1 + prng_.next_int(std::min(max_take_, stones));
      stones -= take;
      story += " " + kPlayers[player] + " takes " + std::to_string(take);
      story += stones > 0 ? "," : " and wins";
    }
    t_.note(story);
    return player;
  }

  // Count the game in every position from the new one back up to the root.
  void back_up(Position* position, int winner) {
    while (position != nullptr) {
      position->visits++;
      if (position->mover == winner) {
        position->wins++;
      }
      position->view->note(std::to_string(position->wins) + "/" + std::to_string(position->visits));
      position = position->parent;
    }
  }

  int max_take_;
  double exploration_;
  Prng& prng_;
  Tracer& t_;
  TracedNodes tree_;
  std::deque<Position> pool_;  // owns every position; a deque never moves its elements
  Position* root_ = nullptr;
};

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  TreeSearch search(static_cast<int>(input["stones"].as_int()), static_cast<int>(input["max_take"].as_int()),
                    input["exploration"].as_double(), prng, t);
  search.search(static_cast<int>(input["iterations"].as_int()), static_cast<int>(input["shown"].as_int()));
}

ALGOVIZ_TOPIC("game-search/monte-carlo-tree-search", run)

}  // namespace
