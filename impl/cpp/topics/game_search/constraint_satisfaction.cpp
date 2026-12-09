// Constraint satisfaction: colour a map by backtracking, pruning with forward checking or AC-3.
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The (region, colour) pairs one choice rules out.
using Removed = std::vector<std::pair<int, int>>;

std::vector<std::string> region_names(const TracedGraph& borders) {
  std::vector<std::string> names;
  for (int region = 0; region < borders.size(); region++) {
    names.push_back(borders.label(region));
  }
  return names;
}

std::vector<std::string> colour_numbers(int colours) {
  std::vector<std::string> numbers;
  for (int c = 0; c < colours; c++) {
    numbers.push_back(std::to_string(c + 1));
  }
  return numbers;
}

// Give every region one of the colours so that no two regions that share a border match.
class MapColouring {
 public:
  MapColouring(TracedGraph& borders, int colours, bool mrv, bool ac3, Tracer& t)
      : t_(t),
        borders_(borders),
        colours_(colours),
        mrv_(mrv),
        ac3_(ac3),
        neighbours_(borders.size()),
        colour_(borders.size(), -1),
        allowed_(borders.size(), std::vector<bool>(colours, true)),
        domains_(t.table("domains", region_names(borders), colour_numbers(colours))) {
    for (const Edge& edge : borders.edges()) {
      neighbours_[edge.u].push_back(edge.v);
      neighbours_[edge.v].push_back(edge.u);
    }
    t.set("backtracks", 0);
  }

  // Return the colour of every region, or an empty list if the map cannot be coloured.
  std::vector<int> solve() {
    if (assign()) {
      t_.note("Every region has a colour, and no border has the same colour on both sides");
      return colour_;
    }
    t_.note("Every choice has been tried: " + std::to_string(colours_) + " colours are not enough for this map");
    return {};
  }

 private:
  // Colour one more region and then all the others. Return false if that cannot be done.
  bool assign() {
    const int region = choose();
    if (region == -1) {
      return true;  // every region has its colour
    }
    t_.enter("assign", {{"region", borders_.label(region)}});
    borders_.mark_node(region, "active");
    for (int c = 0; c < colours_; c++) {
      if (!allowed_[region][c]) {
        continue;
      }
      colour_[region] = c;
      domains_.mark(region, c, "done");
      borders_.set_value(region, c + 1);
      borders_.mark_node(region, "done");
      Removed removed;  // the (region, colour) pairs this choice rules out
      if (propagate(region, removed) && assign()) {
        t_.exit();
        return true;
      }
      // Backtrack: give back what the choice ruled out, and rule the choice itself out.
      for (auto it = removed.rbegin(); it != removed.rend(); ++it) {
        allowed_[it->first][it->second] = true;
        domains_.mark(it->first, it->second, "idle");
      }
      colour_[region] = -1;
      domains_.mark(region, c, "rejected");
      borders_.clear_value(region);
      borders_.mark_node(region, "active");
      backtracks_++;
      t_.set("backtracks", backtracks_);
    }
    for (int c = 0; c < colours_; c++) {
      if (allowed_[region][c]) {
        domains_.mark(region, c, "idle");  // the row is exhausted: wipe it before going back up
      }
    }
    borders_.mark_node(region, "idle");
    t_.exit();
    return false;
  }

  // The next region to colour, or -1 if none is left.
  int choose() const {
    int best = -1;
    for (int region = 0; region < static_cast<int>(colour_.size()); region++) {
      if (colour_[region] != -1) {
        continue;
      }
      if (best == -1 || (mrv_ && count(region) < count(best))) {
        best = region;
      }
    }
    return best;
  }

  // How many colours the region can still take.
  int count(int region) const {
    int total = 0;
    for (bool allowed : allowed_[region]) {
      if (allowed) {
        total++;
      }
    }
    return total;
  }

  // Rule out what the region's new colour makes impossible. False if some region is left with no colour.
  bool propagate(int region, Removed& removed) {
    if (ac3_) {
      return arc_consistency(region, removed);
    }
    return forward_check(region, removed);
  }

  // Take the region's colour away from its uncoloured neighbours.
  bool forward_check(int region, Removed& removed) {
    const int c = colour_[region];
    for (int other : neighbours_[region]) {
      if (colour_[other] != -1 || !allowed_[other][c]) {
        continue;
      }
      borders_.inspect(region, other);
      if (!remove(other, c, removed)) {
        return false;
      }
    }
    return true;
  }

  // AC-3: keep taking away colours that a neighbour's only remaining colour rules out.
  bool arc_consistency(int region, Removed& removed) {
    // An arc (x, y) waits to be checked: does every colour of x leave y something to take?
    std::deque<std::pair<int, int>> queue;
    for (int other : neighbours_[region]) {
      if (colour_[other] == -1) {
        queue.emplace_back(other, region);
      }
    }
    while (!queue.empty()) {
      const auto [x, y] = queue.front();
      queue.pop_front();
      const int c = only_colour(y);
      if (c == -1 || !allowed_[x][c]) {
        continue;  // y has a choice, or x cannot be c anyway: the arc is consistent
      }
      borders_.inspect(y, x);
      if (!remove(x, c, removed)) {
        return false;
      }
      if (count(x) == 1) {
        const std::string last = std::to_string(only_colour(x) + 1);
        t_.note(borders_.label(x) + " can only take colour " + last + " now: its other neighbours must check again");
      }
      for (int z : neighbours_[x]) {
        if (z != y && colour_[z] == -1) {
          queue.emplace_back(z, x);  // x has fewer colours now: its other neighbours must look again
        }
      }
    }
    return true;
  }

  // The one colour the region can have, or -1 if it still has a choice.
  int only_colour(int region) const {
    if (colour_[region] != -1) {
      return colour_[region];
    }
    if (count(region) != 1) {
      return -1;
    }
    int c = 0;
    while (!allowed_[region][c]) {
      c++;
    }
    return c;
  }

  // Rule colour c out for a region. Return false if that leaves it with no colour at all.
  bool remove(int region, int c, Removed& removed) {
    allowed_[region][c] = false;
    domains_.mark(region, c, "rejected");
    removed.emplace_back(region, c);
    if (count(region) > 0) {
      return true;
    }
    t_.note(borders_.label(region) + " has no colour left: this choice cannot be completed");
    return false;
  }

  Tracer& t_;
  TracedGraph& borders_;
  int colours_;  // how many colours there are; on screen they are numbered from 1
  bool mrv_;     // choose the region with the fewest colours left, not the first uncoloured one
  bool ac3_;     // after each choice run AC-3, not just forward checking
  std::vector<std::vector<int>> neighbours_;
  std::vector<int> colour_;  // the colour given to each region, or -1
  // allowed_[region][c]: can the region still take colour c, given the regions coloured so far?
  std::vector<std::vector<bool>> allowed_;
  TracedGrid domains_;
  int backtracks_ = 0;  // how many choices have been undone
};

void run(const Json& input, Tracer& t) {
  TracedGraph borders = t.graph("map", input["map"]);
  MapColouring problem(borders, static_cast<int>(input["colours"].as_int()), input["mrv"].as_bool(),
                       input["ac3"].as_bool(), t);
  problem.solve();
}

ALGOVIZ_TOPIC("game-search/constraint-satisfaction", run)

}  // namespace
