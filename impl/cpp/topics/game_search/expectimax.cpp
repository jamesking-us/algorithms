// Expectimax: the value of a game tree in which some moves are made by chance, not by an opponent.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double kInfinity = 1'000'000.0;  // beyond any score in a tree

// The positions of a game tree, numbered in the order they are drawn: each parent before its children.
//
// `levels` says who moves at each depth: "max", "min" or "chance". Below the last level are the
// leaves, which hold the scores the game can end with.
class GameTree {
 public:
  GameTree(const Json& tree, std::vector<std::string> levels) : levels_(std::move(levels)) { add(tree, 0); }

  std::vector<std::string> kind;        // who moves at each position; "leaf" where the game ends
  std::vector<int> score;               // the score at each leaf (0 elsewhere)
  std::vector<std::vector<int>> moves;  // the positions one move away, in input order

  // The tree in the standard graph shape. Leaves are labelled with their scores, the others with who moves.
  Json drawing() const {
    Json::Array nodes;
    Json::Array edges;
    for (int position = 0; position < static_cast<int>(kind.size()); position++) {
      const double x = 0.05 + 0.9 * (x_[position] + 0.5) / leaves_;
      const std::string label = kind[position] == "leaf" ? std::to_string(score[position]) : kind[position];
      nodes.push_back(Json(Json::Object{{"label", label}, {"x", x}, {"y", y_[position]}}));
      for (const int move : moves[position]) {
        edges.push_back(Json(Json::Array{position, move}));
      }
    }
    return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
  }

 private:
  int add(const Json& tree, int depth) {
    const int position = static_cast<int>(kind.size());
    const int last = static_cast<int>(levels_.size());
    kind.push_back(depth == last ? "leaf" : levels_[depth]);
    score.push_back(depth == last ? static_cast<int>(tree.as_int()) : 0);
    moves.emplace_back();
    x_.push_back(0.0);
    y_.push_back(0.08 + 0.84 * depth / last);
    if (depth == last) {
      x_[position] = leaves_;  // leaves side by side; rescaled once all are counted
      leaves_++;
      return position;
    }
    for (const Json& subtree : tree.as_array()) {
      const int move = add(subtree, depth + 1);
      moves[position].push_back(move);
    }
    // A parent sits midway over its first and last child.
    x_[position] = (x_[moves[position].front()] + x_[moves[position].back()]) / 2.0;
    return position;
  }

  std::vector<std::string> levels_;
  std::vector<double> x_;  // where each position is drawn
  std::vector<double> y_;
  int leaves_ = 0;
};

// A value rounded to two decimals, without trailing zeros: 5.5, 4.33, 6.
std::string shown(double value) {
  const int hundredths = value < 0 ? static_cast<int>(-value * 100.0 + 0.5) : static_cast<int>(value * 100.0 + 0.5);
  const std::string sign = value < 0 && hundredths > 0 ? "-" : "";
  const int whole = hundredths / 100;
  const int rest = hundredths % 100;
  if (rest == 0) {
    return sign + std::to_string(whole);
  }
  if (rest % 10 == 0) {
    return sign + std::to_string(whole) + "." + std::to_string(rest / 10);
  }
  return sign + std::to_string(whole) + "." + std::to_string(rest / 10) + std::to_string(rest % 10);
}

class Expectimax {
 public:
  Expectimax(const GameTree& game, TracedGraph& graph, TracedGrid& table)
      : best(game.kind.size(), -1), game_(game), graph_(graph), table_(table) {}

  std::vector<int> best;  // the move chosen at each max or min position

  // The score expected from here when Max and Min choose their best moves and chance moves are fair dice.
  double value(int position) {
    graph_.mark_node(position, "active");
    const std::string& kind = game_.kind[position];
    double value;
    if (kind == "leaf") {
      value = game_.score[position];
    } else if (kind == "chance") {
      double total = 0.0;
      for (const int outcome : graph_.neighbors(position)) {
        total += this->value(outcome);
      }
      // Every outcome is equally likely, so the expected score is the average.
      value = total / static_cast<double>(game_.moves[position].size());
    } else {
      value = kind == "max" ? -kInfinity : kInfinity;
      int k = 0;
      for (const int move : graph_.neighbors(position)) {
        const double reply = this->value(move);
        if (position == 0) {
          table_.set_real(k, 0, reply);
        }
        if (kind == "max" ? reply > value : reply < value) {
          value = reply;
          best[position] = k;
        }
        k++;
      }
    }
    if (kind != "leaf") {
      graph_.set_value(position, value);
    }
    graph_.mark_node(position, "visited");
    return value;
  }

 private:
  const GameTree& game_;
  TracedGraph& graph_;
  TracedGrid& table_;  // the value of each move at the root, filled in as it is found
};

// Minimax on the same tree: every chance move is assumed to go as badly for Max as it can.
double worst_case(const GameTree& game, int position) {
  const std::string& kind = game.kind[position];
  if (kind == "leaf") {
    return game.score[position];
  }
  double value = kind != "max" ? kInfinity : -kInfinity;
  for (const int move : game.moves[position]) {
    const double reply = worst_case(game, move);
    if (kind == "max" ? reply > value : reply < value) {
      value = reply;
    }
  }
  return value;
}

std::string chance_label(int outcomes) { return "1/" + std::to_string(outcomes); }

// Evaluate the tree with Max to move at the root, by expectimax and, for comparison, by minimax.
void solve(const Json& tree, const std::vector<std::string>& levels, Tracer& t) {
  const GameTree game(tree, levels);
  TracedGraph graph = t.graph("tree", game.drawing());
  for (int position = 0; position < static_cast<int>(game.kind.size()); position++) {
    if (game.kind[position] == "chance") {
      for (const int outcome : game.moves[position]) {
        graph.label_edge(position, outcome, chance_label(static_cast<int>(game.moves[position].size())));
      }
    }
  }
  const std::vector<int>& root_moves = game.moves[0];
  std::vector<std::string> labels;
  for (int k = 0; k < static_cast<int>(root_moves.size()); k++) {
    labels.push_back("move " + std::to_string(k + 1));
  }
  TracedGrid table = t.table("root moves", labels, {"expectimax", "minimax"});

  Expectimax search(game, graph, table);
  const double expected = search.value(0);
  const int choice = search.best[0];

  // The same tree under minimax: the chance outcomes are treated as an opponent's choices.
  int cautious = 0;
  double sure = -kInfinity;
  for (int k = 0; k < static_cast<int>(root_moves.size()); k++) {
    const double guaranteed = worst_case(game, root_moves[k]);
    table.set_real(k, 1, guaranteed);
    if (guaranteed > sure) {
      sure = guaranteed;
      cautious = k;
    }
  }

  table.mark(choice, 0, "path");
  table.mark(cautious, 1, "path");
  graph.mark_node(0, "path");
  graph.mark_edge(0, root_moves[choice], "path");
  graph.mark_node(root_moves[choice], "path");
  if (choice == cautious) {
    t.note("Both agree on move " + std::to_string(choice + 1) + ": it has the best average, " + shown(expected) +
           ", and the best guaranteed score, " + shown(sure));
  } else {
    t.note("Expectimax plays move " + std::to_string(choice + 1) + " for an average of " + shown(expected) +
           ". Minimax, which expects the worst from every roll, would play move " + std::to_string(cautious + 1) +
           " for a sure " + shown(sure));
  }
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> levels;
  for (const Json& level : input["levels"].as_array()) {
    levels.push_back(level.as_string());
  }
  solve(input["tree"], levels, t);
}

ALGOVIZ_TOPIC("game-search/expectimax", run)

}  // namespace
