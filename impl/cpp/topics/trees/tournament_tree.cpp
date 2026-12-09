// A tournament tree (winner tree): merge k sorted runs by playing matches up a binary tree, and after each output replay only the matches on one path.
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kNobody = -1;  // a node whose runs are all used up

std::string run_name(int r) { return std::string("run ") + static_cast<char>('A' + r); }

// A winner tree over k sorted runs, stored as a binary heap is.
//
// Leaf r holds the head of run r: the smallest value of the run not yet output. Every inner
// node holds the winner of the match between its two children, the smaller value, so the root
// holds the smallest head of all. The number of leaves is k rounded up to a power of two;
// the extra leaves hold runs that are empty from the start.
class TournamentTree {
 public:
  TournamentTree(Tracer& t, const std::vector<std::vector<int>>& runs)
      : t_(t), k_(static_cast<int>(runs.size())), leaves_(leaves_for(k_)) {
    for (int r = 0; r < k_; ++r) {
      runs_.push_back(t.array(run_name(r), runs[r]));
    }
    cursor_.assign(static_cast<std::size_t>(k_), 0);
    tree_.emplace(t.array("tree", std::vector<int>(static_cast<std::size_t>(2 * leaves_ - 1), 0), "heap"));
    tree_->range("heap", 0, 2 * leaves_ - 2);
    who_.assign(static_cast<std::size_t>(2 * leaves_ - 1), kNobody);
    for (const std::vector<int>& run : runs) total_ += static_cast<int>(run.size());
    output_.emplace(t.array("output", std::vector<int>(static_cast<std::size_t>(total_), 0)));
    output_->extent(0, total_);
  }

  // Put each run's head in its leaf, then play every match from the bottom level up.
  void build() {
    t_.note("Each leaf takes the head of its run");
    for (int r = 0; r < leaves_; ++r) {
      load_leaf(r);
    }
    t_.note("Play every match, from the last inner node back to the root: the smaller value wins");
    for (int node = leaves_ - 2; node >= 0; --node) {
      play(node);
    }
  }

  // Output the root's value, take the next value from its run, and replay the matches on that leaf's path.
  std::vector<int> merge() {
    std::vector<int> merged;
    while (who_[0] != kNobody) {
      int winner = who_[0];
      int value = tree_->get(0);
      output_->set(static_cast<int>(merged.size()), value);
      merged.push_back(value);
      runs_[winner].mark(cursor_[winner], "done");
      ++cursor_[winner];
      clear_marks();
      t_.set("winner", run_name(winner));
      int leaf = leaves_ - 1 + winner;
      load_leaf(winner);
      int node = leaf;
      while (node > 0) {  // only the matches on the path from this leaf can change
        node = (node - 1) / 2;
        mark(node);
        play(node);
      }
    }
    clear_marks();
    t_.note("Every run is used up: the merge is complete");
    return merged;
  }

 private:
  static int leaves_for(int k) {
    int leaves = 1;
    while (leaves < k) leaves *= 2;
    return leaves;
  }

  // Leaf r takes the head of run r, or is out of the game if the run is used up.
  void load_leaf(int r) {
    int leaf = leaves_ - 1 + r;
    if (r < k_ && cursor_[r] < runs_[r].size()) {
      TracedArray& run = runs_[r];
      run.pointer("head", cursor_[r]);
      int head = run.get(cursor_[r]);
      tree_->set(leaf, head);
      who_[leaf] = r;
    } else {
      if (r < k_) {
        runs_[r].pointer("head", -1);
      }
      who_[leaf] = kNobody;
      tree_->set(leaf, 0);
      tree_->mark(leaf, "rejected");
    }
  }

  // The match at an inner node: the smaller of its children's values goes up; on a tie the left one.
  void play(int node) {
    int left = 2 * node + 1;
    int right = 2 * node + 2;
    if (who(left) == kNobody && who(right) == kNobody) {
      who_[node] = kNobody;
      tree_->set(node, 0);
      tree_->mark(node, "rejected");
      return;
    }
    int winner;
    if (who(right) == kNobody) {
      winner = left;  // a walkover: the right side has no runs left
    } else if (who(left) == kNobody) {
      winner = right;
    } else if (tree_->less(right, left)) {
      winner = right;
    } else {
      winner = left;
    }
    who_[node] = who(winner);
    int value = tree_->get(winner);
    tree_->set(node, value);
  }

  int who(int node) const { return who_[node]; }

  void mark(int node) {
    tree_->mark(node, "active");
    marked_.push_back(node);
  }

  // Unmark the path the last replay walked, except nodes that are out of the game.
  void clear_marks() {
    for (int node : marked_) {
      if (who(node) != kNobody) {
        tree_->mark(node, "idle");
      }
    }
    marked_.clear();
  }

  Tracer& t_;
  int k_;
  int leaves_;
  std::vector<TracedArray> runs_;
  std::vector<int> cursor_;  // the position of each run's head
  std::optional<TracedArray> tree_;
  std::vector<int> who_;  // which run each node's value came from
  int total_ = 0;
  std::optional<TracedArray> output_;
  std::vector<int> marked_;  // tree nodes the last replay marked
};

void run(const Json& input, Tracer& t) {
  std::vector<std::vector<int>> runs;
  for (const Json& run : input["runs"].as_array()) {
    runs.push_back(run.as_int_vector());
  }
  TournamentTree tree(t, runs);
  tree.build();
  tree.merge();
}

ALGOVIZ_TOPIC("trees/tournament-tree", run)

}  // namespace
