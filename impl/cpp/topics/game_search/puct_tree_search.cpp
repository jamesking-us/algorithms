// Tree search with a policy prior (PUCT): Monte Carlo tree search in which every move comes with a prior
// probability, and the rule that picks which move to look at next weighs that prior against what the search
// has found so far. The priors here are given in the input; in a real system a policy network supplies them.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Newton's method, written out so that every language computes the same digits: start above the root and
// step down until the steps stop getting smaller.
double square_root(double x) {
  if (x <= 0.0) {
    return 0.0;
  }
  double root = x > 1.0 ? x : 1.0;
  while (true) {
    const double closer = 0.5 * (root + x / root);
    if (closer >= root) {
      return root;
    }
    root = closer;
  }
}

// A number between 0 and 1 to two decimal places.
std::string two_places(double value) {
  const int hundredths = static_cast<int>(value * 100.0 + 0.5);
  return std::to_string(hundredths / 100) + "." + std::to_string(hundredths / 10 % 10) +
         std::to_string(hundredths % 10);
}

// A puzzle as a tree of moves. Node 0 is the start. Every other node is the position after one more move
// and carries the prior probability of that move; a node with no moves is a finished line and carries its
// score, between 0 and 1.
struct Puzzle {
  std::vector<int> parent;
  std::vector<std::string> name;
  std::vector<double> prior;
  std::vector<double> score;
  std::vector<std::vector<int>> moves;

  explicit Puzzle(const Json& nodes) {
    for (const Json& node : nodes.as_array()) {
      parent.push_back(static_cast<int>(node["parent"].as_int()));
      name.push_back(node["move"].as_string());
      prior.push_back(node["prior"].as_double());
      score.push_back(node["score"].as_double());
    }
    moves.resize(parent.size());
    for (int node = 1; node < static_cast<int>(parent.size()); node++) {
      moves[parent[node]].push_back(node);
    }
  }

  // The best score reachable from a node and the moves that reach it, by trying every line.
  std::pair<double, std::vector<int>> best_line(int node) const {
    if (moves[node].empty()) {
      return {score[node], {}};
    }
    double best_score = -1.0;
    std::vector<int> best;
    for (int move : moves[node]) {
      auto [reached, line] = best_line(move);
      if (reached > best_score) {
        best_score = reached;
        best.assign(1, move);
        best.insert(best.end(), line.begin(), line.end());
      }
    }
    return {best_score, best};
  }
};

// The search tree: for every position reached so far, how often it was visited and what the simulations
// through it scored in total.
class PuctSearch {
 public:
  PuctSearch(const Puzzle& puzzle, double exploration, Prng& prng, Tracer& t)
      : puzzle_(puzzle),
        exploration_(exploration),
        prng_(prng),
        t_(t),
        visits_(puzzle.parent.size(), 0),
        total_(puzzle.parent.size(), 0.0),
        expanded_(puzzle.parent.size(), false),
        changed_(puzzle.parent.size(), false),
        tree_(t.nodes("tree", "tree")),
        view_(puzzle.parent.size(), nullptr) {
    view_[0] = tree_.create(0, "start");
  }

  int visits(int node) const { return visits_[node]; }
  TracedNode* view(int node) const { return view_[node]; }

  // The average score of the simulations through a node; 0 for a node not visited yet.
  double mean(int node) const { return visits_[node] > 0 ? total_[node] / visits_[node] : 0.0; }

  // What the search knows about a move plus what it is still owed: the mean so far, and a bonus that is
  // proportional to the prior and shrinks each time the move is visited.
  double puct(int node) const {
    const int parent = puzzle_.parent[node];
    const double bonus =
        puzzle_.prior[node] * square_root(static_cast<double>(visits_[parent])) / (1 + visits_[node]);
    return mean(node) + exploration_ * bonus;
  }

  // Run the simulations and return the first move visited most. The first `shown` are recorded in full;
  // after that only new nodes are, and the counts are brought up to date every `report_every`.
  int search(int simulations, int shown, int report_every) {
    for (int simulation = 1; simulation <= simulations; simulation++) {
      const bool reported = simulation <= shown || simulation % report_every == 0 || simulation == simulations;
      if (reported) {
        t_.set("simulation", simulation);
      }
      if (simulation > shown) {
        t_.pause();
      }
      const std::vector<int> path = select();
      const int leaf = path.back();
      t_.resume();  // a node must never be added unseen
      if (!puzzle_.moves[leaf].empty() && !expanded_[leaf]) {
        expand(leaf);
      }
      if (simulation > shown) {
        t_.pause();
      }
      const double value = playout(leaf);
      t_.resume();
      back_up(path, value);
      if (simulation <= shown) {
        for (int node : path) {
          if (node != 0) {
            view_[node]->mark("idle");
          }
        }
      }
      if (reported) {
        write_notes();
      }
      if (simulation == shown && simulation < simulations) {
        t_.note("Later simulations repeat these steps. From here on only new nodes are shown as they appear, and "
                "the counts are brought up to date every " +
                std::to_string(report_every) + " simulations");
      }
    }
    const std::vector<int>& moves = puzzle_.moves[0];
    int chosen = moves[0];
    for (int move : moves) {
      if (visits_[move] > visits_[chosen]) {
        chosen = move;
      }
    }
    return chosen;
  }

 private:
  // Walk down from the start by the highest PUCT score until a position not expanded yet, or a finished
  // line. Returns the positions passed through.
  std::vector<int> select() {
    int node = 0;
    std::vector<int> path = {0};
    while (expanded_[node] && !puzzle_.moves[node].empty()) {
      const std::vector<int>& moves = puzzle_.moves[node];
      int best = moves[0];
      double best_score = 0.0;
      for (int move : moves) {
        const double score = puct(move);
        t_.set("PUCT of " + puzzle_.name[move], static_cast<int>(score * 100.0 + 0.5) / 100.0);
        if (move == moves[0] || score > best_score) {
          best = move;
          best_score = score;
        }
      }
      for (int move : moves) {
        t_.set("PUCT of " + puzzle_.name[move], Json());
      }
      node = best;
      view_[node]->mark("active");
      path.push_back(node);
    }
    return path;
  }

  // Add a child for every move from the position, each labelled with its prior.
  void expand(int node) {
    const std::vector<int>& moves = puzzle_.moves[node];
    for (int k = 0; k < static_cast<int>(moves.size()); k++) {
      const int move = moves[k];
      const std::string label =
          puzzle_.name[move] + " " + std::to_string(static_cast<int>(puzzle_.prior[move] * 100.0 + 0.5)) + "%";
      view_[move] = tree_.create(0, label);
      view_[node]->set_child(std::to_string(k), view_[move]);
    }
    expanded_[node] = true;
  }

  // Finish the line from a position with random moves and return its score.
  double playout(int node) {
    if (puzzle_.moves[node].empty()) {
      t_.note(puzzle_.name[node] + " is a finished line: it scores " + two_places(puzzle_.score[node]));
      return puzzle_.score[node];
    }
    std::string story = "A random playout from " + puzzle_.name[node] + ":";
    while (!puzzle_.moves[node].empty()) {
      const std::vector<int>& moves = puzzle_.moves[node];
      node = moves[prng_.next_int(static_cast<int>(moves.size()))];
      story += " " + puzzle_.name[node];
    }
    t_.note(story + ", which scores " + two_places(puzzle_.score[node]));
    return puzzle_.score[node];
  }

  // Count the simulation, and add its score, in every position on the way down.
  void back_up(const std::vector<int>& path, double value) {
    for (int node : path) {
      visits_[node]++;
      total_[node] += value;
      changed_[node] = true;
    }
  }

  // Write visits and mean score beside every node that has been visited since the last time.
  // A finished line scores the same every time, so only its visits are written.
  void write_notes() {
    for (int node = 0; node < static_cast<int>(visits_.size()); node++) {
      if (changed_[node]) {
        changed_[node] = false;
        if (!puzzle_.moves[node].empty()) {
          view_[node]->note(std::to_string(visits_[node]) + "x " + two_places(mean(node)));
        } else {
          view_[node]->note(std::to_string(visits_[node]) + "x");
        }
      }
    }
  }

  const Puzzle& puzzle_;
  double exploration_;
  Prng& prng_;
  Tracer& t_;
  std::vector<int> visits_;
  std::vector<double> total_;
  std::vector<bool> expanded_;
  std::vector<bool> changed_;  // visited since its note was last written
  TracedNodes tree_;
  std::vector<TracedNode*> view_;
};

void run(const Json& input, Tracer& t) {
  t.legend("active", "The path of this simulation");
  t.legend("path", "Chosen move");
  t.legend("target", "Best line");
  const Puzzle puzzle(input["nodes"]);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  PuctSearch search(puzzle, input["exploration"].as_double(), prng, t);
  const int simulations = static_cast<int>(input["simulations"].as_int());
  const int chosen =
      search.search(simulations, static_cast<int>(input["shown"].as_int()), static_cast<int>(input["report_every"].as_int()));
  search.view(chosen)->mark("path");
  const auto [best_score, line] = puzzle.best_line(0);
  std::string names;
  for (int node : line) {
    if (search.view(node) != nullptr && node != chosen) {
      search.view(node)->mark("target");
    }
    names += (names.empty() ? "" : " ") + puzzle.name[node];
  }
  const std::string verdict =
      line[0] == chosen ? "The search found its first move" : "The search chose a different first move";
  t.note("The search chooses " + puzzle.name[chosen] + ", visited " + std::to_string(search.visits(chosen)) +
         " times in " + std::to_string(simulations) + " simulations. Trying every line shows the best is " + names +
         ", which scores " + two_places(best_score) + ". " + verdict);
}

ALGOVIZ_TOPIC("game-search/puct-tree-search", run)

}  // namespace
