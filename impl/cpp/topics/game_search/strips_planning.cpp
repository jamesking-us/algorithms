// STRIPS planning in the blocks world. A state is the set of facts that are true, such as
// on(A,B) or clear(C). An action applies when its preconditions are all true, and then deletes
// some facts and adds others. A breadth-first search forward from the start state finds a shortest
// sequence of actions after which every goal fact is true.
#include <algorithm>
#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kGoal = 0;  // rows of the facts table
constexpr int kState = 1;
const char* const kTrue = "✓";

// A set of facts as the bits of an integer.
int mask(const std::vector<int>& facts) {
  int bits = 0;
  for (int f : facts) bits |= 1 << f;
  return bits;
}

struct Action {
  Action(std::string name, std::vector<int> pre, std::vector<int> add, std::vector<int> del)
      : name(std::move(name)), pre(std::move(pre)), add(std::move(add)), del(std::move(del)) {
    pre_mask = mask(this->pre);
    add_mask = mask(this->add);
    delete_mask = mask(this->del);
  }
  std::string name;
  std::vector<int> pre, add, del;
  int pre_mask, add_mask, delete_mask;
};

// The facts and actions of the blocks world for the given blocks, and a hand that holds one block.
class BlocksWorld {
 public:
  explicit BlocksWorld(std::vector<std::string> blocks) : blocks_(std::move(blocks)) {
    for (const auto& x : blocks_) {
      for (const auto& y : blocks_) {
        if (x != y) facts_.push_back("on(" + x + "," + y + ")");
      }
    }
    for (const char* kind : {"ontable", "clear", "holding"}) {
      for (const auto& x : blocks_) facts_.push_back(std::string(kind) + "(" + x + ")");
    }
    facts_.push_back("handempty");
    const int hand = fact("handempty");
    for (const auto& x : blocks_) {
      actions_.emplace_back("pickup(" + x + ")", std::vector{fact("clear(" + x + ")"), fact("ontable(" + x + ")"), hand},
                            std::vector{fact("holding(" + x + ")")},
                            std::vector{fact("ontable(" + x + ")"), fact("clear(" + x + ")"), hand});
    }
    for (const auto& x : blocks_) {
      actions_.emplace_back("putdown(" + x + ")", std::vector{fact("holding(" + x + ")")},
                            std::vector{fact("ontable(" + x + ")"), fact("clear(" + x + ")"), hand},
                            std::vector{fact("holding(" + x + ")")});
    }
    for (const auto& x : blocks_) {
      for (const auto& y : blocks_) {
        if (x == y) continue;
        actions_.emplace_back("stack(" + x + "," + y + ")", std::vector{fact("holding(" + x + ")"), fact("clear(" + y + ")")},
                              std::vector{fact("on(" + x + "," + y + ")"), fact("clear(" + x + ")"), hand},
                              std::vector{fact("holding(" + x + ")"), fact("clear(" + y + ")")});
      }
    }
    for (const auto& x : blocks_) {
      for (const auto& y : blocks_) {
        if (x == y) continue;
        actions_.emplace_back("unstack(" + x + "," + y + ")",
                              std::vector{fact("on(" + x + "," + y + ")"), fact("clear(" + x + ")"), hand},
                              std::vector{fact("holding(" + x + ")"), fact("clear(" + y + ")")},
                              std::vector{fact("on(" + x + "," + y + ")"), fact("clear(" + x + ")"), hand});
      }
    }
  }

  const std::vector<std::string>& facts() const { return facts_; }
  const std::vector<Action>& actions() const { return actions_; }

  int fact(const std::string& name) const {
    return static_cast<int>(std::find(facts_.begin(), facts_.end(), name) - facts_.begin());
  }

  // Is the named fact true in `state`?
  bool holds(int state, const std::string& name) const { return ((state >> fact(name)) & 1) != 0; }

  // The state of towers listed bottom to top, with the hand empty.
  int from_towers(const Json& towers) const {
    std::vector<int> facts{fact("handempty")};
    for (const Json& tower : towers.as_array()) {
      const std::size_t height = tower.size();
      facts.push_back(fact("ontable(" + tower[0].as_string() + ")"));
      for (std::size_t k = 1; k < height; k++) {
        facts.push_back(fact("on(" + tower[k].as_string() + "," + tower[k - 1].as_string() + ")"));
      }
      facts.push_back(fact("clear(" + tower[height - 1].as_string() + ")"));
    }
    return mask(facts);
  }

  // A state as its towers, bottom to top, and the block in the hand in brackets: "AC (B)".
  std::string describe(int state) const {
    std::vector<std::string> towers;
    for (const auto& x : blocks_) {
      if (!holds(state, "ontable(" + x + ")")) continue;
      std::string tower = x;
      std::string top = x;
      while (true) {
        std::string above;
        for (const auto& y : blocks_) {
          if (y != top && holds(state, "on(" + y + "," + top + ")")) {
            above = y;
            break;
          }
        }
        if (above.empty()) break;
        top = above;
        tower += top;
      }
      towers.push_back(tower);
    }
    for (const auto& x : blocks_) {
      if (holds(state, "holding(" + x + ")")) towers.push_back("(" + x + ")");
    }
    std::string text;
    for (std::size_t k = 0; k < towers.size(); k++) text += (k == 0 ? "" : " ") + towers[k];
    return text;
  }

 private:
  std::vector<std::string> blocks_;
  std::vector<std::string> facts_;
  std::vector<Action> actions_;
};

class Planner {
 public:
  Planner(const BlocksWorld& world, Tracer& t)
      : world_(&world), t_(&t), table_(t.table("facts", {"goal", "state"}, world.facts())), tree_(t.nodes("search", "tree")) {}

  // Breadth-first search from `start` to a state containing every fact of `goal`.
  std::vector<const Action*> search(int start, int goal) {
    const int count = static_cast<int>(world_->facts().size());
    for (int f = 0; f < count; f++) {
      if ((goal >> f) & 1) table_.set_text(kGoal, f, kTrue);
    }
    TracedNode* root = tree_.create(0, world_->describe(start));
    tree_.pointer("start", root);
    std::map<int, TracedNode*> views{{start, root}};
    std::map<int, std::pair<int, const Action*>> came_from;
    std::deque<int> frontier{start};
    root->mark("frontier");
    int expanded = 0;
    while (!frontier.empty()) {
      int state = frontier.front();
      frontier.pop_front();
      TracedNode* view = views[state];
      view->mark("active");
      show(state);
      expanded++;
      t_->set("expanded", expanded);
      if ((state & goal) == goal) return plan(start, state, came_from, views);
      for (const Action& action : world_->actions()) {
        if ((state & action.pre_mask) != action.pre_mask) continue;  // a precondition is false
        int after = (state & ~action.delete_mask) | action.add_mask;
        if (views.count(after) > 0) continue;  // reached already, by a plan no longer than this one
        TracedNode* child = tree_.create(static_cast<int>(views.size()), world_->describe(after));
        view->set_child(action.name, child);
        child->mark("frontier");
        views[after] = child;
        came_from[after] = {state, &action};
        frontier.push_back(after);
      }
      view->mark("visited");
    }
    t_->note("Every reachable state has been expanded and none satisfies the goal: there is no plan");
    return {};
  }

 private:
  // Make the state row show `state`, changing only the facts that differ.
  void show(int state) {
    const int count = static_cast<int>(world_->facts().size());
    for (int f = 0; f < count; f++) {
      int now = (state >> f) & 1;
      int before = (shown_ >> f) & 1;
      if (now && !before) {
        table_.set_text(kState, f, kTrue);
      } else if (before && !now) {
        table_.clear(kState, f);
      }
    }
    shown_ = state;
  }

  // Follow the search tree back from the goal state, then carry the plan out from the start.
  std::vector<const Action*> plan(int start, int end, std::map<int, std::pair<int, const Action*>>& came_from,
                                  std::map<int, TracedNode*>& views) {
    std::vector<const Action*> actions;
    int state = end;
    while (state != start) {
      views[state]->mark("path");
      auto [before, action] = came_from[state];
      actions.push_back(action);
      state = before;
    }
    views[start]->mark("path");
    std::reverse(actions.begin(), actions.end());
    t_->note(world_->describe(end) + " satisfies the goal: a plan of " + std::to_string(actions.size()) +
             " actions. Now carry it out");
    show(start);
    state = start;
    for (const Action* action : actions) {
      t_->set("action", action->name);
      for (int f : action->pre) (void)table_.get(kState, f);  // every precondition holds
      for (int f : action->del) table_.clear(kState, f);
      for (int f : action->add) table_.set_text(kState, f, kTrue);
      state = (state & ~action->delete_mask) | action->add_mask;
    }
    shown_ = state;
    t_->set("action", nullptr);
    return actions;
  }

  const BlocksWorld* world_;
  Tracer* t_;
  TracedGrid table_;
  TracedNodes tree_;
  int shown_ = 0;  // the state the table's state row shows
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "In the queue");
  t.legend("visited", "Expanded");
  t.legend("active", "Expanding");
  t.legend("path", "Plan");
  std::vector<std::string> blocks;
  for (const Json& block : input["blocks"].as_array()) blocks.push_back(block.as_string());
  BlocksWorld world(blocks);
  std::vector<int> goal_facts;
  for (const Json& name : input["goal"].as_array()) goal_facts.push_back(world.fact(name.as_string()));
  Planner planner(world, t);
  planner.search(world.from_towers(input["start"]), mask(goal_facts));
}

ALGOVIZ_TOPIC("game-search/strips-planning", run)

}  // namespace
