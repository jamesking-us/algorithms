// Hierarchical task network planning in a small travel domain. The planner is given a task, not a
// goal: travel(home, office). A compound task is decomposed by the first of its methods whose
// precondition holds into subtasks, and those in turn, until only primitive actions remain; each action
// is applied to the state when its preconditions hold. If a later task cannot be done, the planner
// backtracks to the latest choice and tries that task's next method. For contrast, a breadth-first
// search over the same primitive actions, with no methods to guide it, looks for any sequence that
// reaches the destination.
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int AT = 0, CASH = 1, TICKET = 2;  // the columns of the state table
const std::vector<std::string> METHODS = {"by taxi", "on foot", "by train"};  // tried in this order

// A task: travel, walk, taxi or train between two places, or buy a ticket at a station (b unused).
struct Task {
  std::string kind;
  int a;
  int b;
};

// Where the traveller is, their cash, and whether they hold a ticket.
struct State {
  int at;
  int cash;
  bool ticket;
};

class Domain {
 public:
  Domain(std::vector<std::string> places, const std::vector<std::string>& stations,
         std::vector<std::vector<int>> distance, int walk_limit, int taxi_base, int ticket_price)
      : places(std::move(places)),
        distance_(std::move(distance)),
        walk_limit_(walk_limit),
        taxi_base_(taxi_base),
        ticket_price_(ticket_price) {
    for (const std::string& s : stations) stations_.push_back(index_of(s));
  }

  int index_of(const std::string& place) const {
    for (int k = 0; k < static_cast<int>(places.size()); k++) {
      if (places[static_cast<std::size_t>(k)] == place) return k;
    }
    return -1;
  }

  const std::vector<int>& stations() const { return stations_; }

  int dist(int a, int b) const { return distance_[static_cast<std::size_t>(a)][static_cast<std::size_t>(b)]; }

  int fare(int a, int b) const { return taxi_base_ + dist(a, b); }

  int nearest_station(int place) const {
    int best = stations_[0];
    for (int s : stations_) {
      if (dist(place, s) < dist(place, best)) best = s;
    }
    return best;
  }

  bool is_station(int place) const {
    for (int s : stations_) {
      if (s == place) return true;
    }
    return false;
  }

  // The state after a primitive action, or nothing if a precondition is false.
  std::optional<State> apply(const Task& action, const State& state) const {
    if (action.kind == "walk") {
      if (state.at != action.a || dist(action.a, action.b) > walk_limit_) return std::nullopt;
      return State{action.b, state.cash, state.ticket};
    }
    if (action.kind == "taxi") {
      if (state.at != action.a || state.cash < fare(action.a, action.b)) return std::nullopt;
      return State{action.b, state.cash - fare(action.a, action.b), state.ticket};
    }
    if (action.kind == "buy") {
      if (state.at != action.a || state.ticket || state.cash < ticket_price_) return std::nullopt;
      return State{state.at, state.cash - ticket_price_, true};
    }
    if (state.at != action.a || !state.ticket || !is_station(action.a) || !is_station(action.b)) {
      return std::nullopt;
    }
    return State{action.b, state.cash, false};
  }

  std::string name(const Task& task) const {
    if (task.kind == "buy") return "buy(" + places[static_cast<std::size_t>(task.a)] + ")";
    return task.kind + "(" + places[static_cast<std::size_t>(task.a)] + "," + places[static_cast<std::size_t>(task.b)] +
           ")";
  }

  // The subtasks method m gives travel(x, y), or nothing if its precondition is false.
  std::optional<std::vector<Task>> method(int m, const Task& task, const State& state) const {
    int x = task.a, y = task.b;
    if (m == 0) {  // by taxi, if the fare can be paid
      if (state.cash < fare(x, y)) return std::nullopt;
      return std::vector<Task>{{"taxi", x, y}};
    }
    if (m == 1) {  // on foot, if it is close enough
      if (dist(x, y) > walk_limit_) return std::nullopt;
      return std::vector<Task>{{"walk", x, y}};
    }
    int sx = nearest_station(x), sy = nearest_station(y);  // by train, between different stations
    if (sx == sy) return std::nullopt;
    std::vector<Task> subtasks;
    if (x != sx) subtasks.push_back({"travel", x, sx});
    subtasks.push_back({"buy", sx, -1});
    subtasks.push_back({"train", sx, sy});
    if (sy != y) subtasks.push_back({"travel", sy, y});
    return subtasks;
  }

  std::vector<std::string> places;

 private:
  std::vector<int> stations_;
  std::vector<std::vector<int>> distance_;
  int walk_limit_;
  int taxi_base_;
  int ticket_price_;
};

// A task in the decomposition tree: its node on screen and the entries built below it.
struct Entry {
  TracedNode* node;
  std::vector<Entry*> children;
};

using Agenda = std::vector<std::pair<Task, Entry*>>;

class Planner {
 public:
  Planner(const Domain& domain, Tracer& t)
      : domain_(domain),
        t_(t),
        tree(t.nodes("decomposition", "tree")),
        state_table_(t.table("state", {"now"}, {"at", "cash", "ticket"})),
        plan_(t.symbol_stack("plan")) {}

  Entry* make_entry(TracedNode* node) {
    entries_.push_back(std::make_unique<Entry>(Entry{node, {}}));
    return entries_.back().get();
  }

  // Plan the tasks on the agenda in order, from `state`. Return the actions, or nothing.
  std::optional<std::vector<Task>> seek(const State& state, const Agenda& agenda) {
    if (agenda.empty()) return std::vector<Task>{};
    const Task& task = agenda[0].first;
    Entry* entry = agenda[0].second;
    Agenda rest(agenda.begin() + 1, agenda.end());
    TracedNode* node = entry->node;
    show(state);
    count();
    if (task.kind != "travel") {
      node->mark("active");
      std::optional<State> after = domain_.apply(task, state);
      if (!after) {
        node->mark("rejected");
        t_.note(domain_.name(task) + " cannot be done: a precondition is false");
        return std::nullopt;
      }
      plan_.push(domain_.name(task));
      node->mark("done");
      std::optional<std::vector<Task>> plan = seek(*after, rest);
      if (!plan) {
        plan_.pop();
        show(state);
        return std::nullopt;
      }
      plan->insert(plan->begin(), task);
      return plan;
    }
    discard(entry);
    node->mark("active");
    for (int m = 0; m < static_cast<int>(METHODS.size()); m++) {
      std::optional<std::vector<Task>> subtasks = domain_.method(m, task, state);
      Entry* method = add(entry, "m" + std::to_string(m + 1), m + 1, METHODS[static_cast<std::size_t>(m)]);
      if (!subtasks) {
        method->node->mark("rejected");
        continue;
      }
      method->node->mark("frontier");
      Agenda children;
      for (int k = 0; k < static_cast<int>(subtasks->size()); k++) {
        const Task& subtask = (*subtasks)[static_cast<std::size_t>(k)];
        children.emplace_back(subtask, add(method, "s" + std::to_string(k + 1), k + 1, domain_.name(subtask)));
      }
      children.insert(children.end(), rest.begin(), rest.end());
      std::optional<std::vector<Task>> plan = seek(state, children);
      if (plan) {
        method->node->mark("done");
        node->mark("done");
        return plan;
      }
      reject(method);
      show(state);
      t_.note(domain_.name(task) + " " + METHODS[static_cast<std::size_t>(m)] +
              " leads to a dead end: back up and try the next method");
    }
    node->mark("rejected");
    if (entry != root) {
      t_.note("No method of " + domain_.name(task) + " works from here: it fails, and so does the choice above it");
    }
    return std::nullopt;
  }

  int decompositions = 0;
  Entry* root = nullptr;

 private:
  // Make the state table show `state`, changing only the cells that differ.
  void show(const State& state) {
    if (!shown_ || shown_->at != state.at) {
      state_table_.set_text(0, AT, domain_.places[static_cast<std::size_t>(state.at)]);
    }
    if (!shown_ || shown_->cash != state.cash) state_table_.set(0, CASH, state.cash);
    if (!shown_ || shown_->ticket != state.ticket) state_table_.set_text(0, TICKET, state.ticket ? "yes" : "no");
    shown_ = state;
  }

  void count() {
    decompositions++;
    t_.set("tasks expanded", decompositions);
  }

  // Mark an entry and everything below it as abandoned.
  void reject(Entry* entry) {
    entry->node->mark("rejected");
    for (Entry* child : entry->children) reject(child);
  }

  // Remove what an earlier, abandoned attempt built below a task that is tried again.
  void discard(Entry* entry) {
    for (Entry* child : entry->children) {
      discard(child);
      tree.free(child->node);
    }
    entry->children.clear();
  }

  Entry* add(Entry* parent, const std::string& field, int value, const std::string& label) {
    Entry* child = make_entry(tree.create(value, label));
    parent->node->set_child(field, child->node);
    parent->children.push_back(child);
    return child;
  }

  const Domain& domain_;
  Tracer& t_;

 public:
  TracedNodes tree;

 private:
  TracedGrid state_table_;
  TracedSymbolStack plan_;
  std::optional<State> shown_;
  std::vector<std::unique_ptr<Entry>> entries_;
};

// Breadth-first search over the primitive actions alone. Return the number of states expanded and the
// length of the shortest plan (-1 if there is none).
std::pair<int, int> flat_search(const Domain& domain, const State& start, int goal) {
  int n = static_cast<int>(domain.places.size());
  std::vector<Task> actions;
  for (int a = 0; a < n; a++) {
    for (int b = 0; b < n; b++) {
      if (a != b) {
        actions.push_back({"walk", a, b});
        actions.push_back({"taxi", a, b});
      }
    }
  }
  for (int s : domain.stations()) {
    actions.push_back({"buy", s, -1});
    for (int s2 : domain.stations()) {
      if (s != s2) actions.push_back({"train", s, s2});
    }
  }
  using Key = std::tuple<int, int, bool>;
  std::map<Key, int> depth = {{Key{start.at, start.cash, start.ticket}, 0}};
  std::deque<State> frontier = {start};
  int expanded = 0;
  while (!frontier.empty()) {
    State state = frontier.front();
    frontier.pop_front();
    expanded++;
    int here = depth[Key{state.at, state.cash, state.ticket}];
    if (state.at == goal) return {expanded, here};
    for (const Task& action : actions) {
      std::optional<State> after = domain.apply(action, state);
      if (!after) continue;
      Key key{after->at, after->cash, after->ticket};
      if (depth.count(key) == 0) {
        depth[key] = here + 1;
        frontier.push_back(*after);
      }
    }
  }
  return {expanded, -1};
}

// Plan travel(start, goal) with the methods, then compare with a flat search.
std::optional<std::vector<Task>> htn_plan(const Domain& domain, int start, int goal, int cash, Tracer& t) {
  Planner planner(domain, t);
  Task task{"travel", start, goal};
  Entry* root = planner.make_entry(planner.tree.create(0, domain.name(task)));
  planner.root = root;
  State state{start, cash, false};
  std::optional<std::vector<Task>> plan = planner.seek(state, {{task, root}});
  if (!plan) {
    t.note("Every method has been tried: there is no way to do " + domain.name(task) + " with " +
           std::to_string(cash) + " in cash");
  } else {
    t.note("A plan of " + std::to_string(plan->size()) + " actions, found by expanding " +
           std::to_string(planner.decompositions) + " tasks");
  }
  auto [expanded, length] = flat_search(domain, state, goal);
  t.set("flat search expanded", expanded);
  if (length < 0) {
    t.note("A breadth-first search over the primitive actions expands all " + std::to_string(expanded) +
           " reachable states and also finds no plan");
  } else {
    t.note("A breadth-first search over the primitive actions, with no methods, expands " + std::to_string(expanded) +
           " states to find a plan of " + std::to_string(length) + " actions");
  }
  return plan;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Expanding");
  t.legend("frontier", "Method chosen");
  t.legend("done", "Done");
  t.legend("rejected", "Failed");
  std::vector<std::string> places;
  for (const Json& p : input["places"].as_array()) places.push_back(p.as_string());
  std::vector<std::string> stations;
  for (const Json& s : input["stations"].as_array()) stations.push_back(s.as_string());
  std::vector<std::vector<int>> distance;
  for (const Json& row : input["distance"].as_array()) distance.push_back(row.as_int_vector());
  Domain domain(places, stations, distance, static_cast<int>(input["walk_limit"].as_int()),
                static_cast<int>(input["taxi_base"].as_int()), static_cast<int>(input["ticket_price"].as_int()));
  htn_plan(domain, domain.index_of(input["start"].as_string()), domain.index_of(input["goal"].as_string()),
           static_cast<int>(input["cash"].as_int()), t);
}

ALGOVIZ_TOPIC("game-search/htn-planning", run)

}  // namespace
