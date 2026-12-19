// Abstract interpretation with intervals: run a program on ranges of values instead of values, joining
// ranges where paths meet and widening at loop headers so that the run ends, then narrow once, and use
// the ranges to prove that an array index stays in bounds.
#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kInf = 1'000'000'000;  // a bound this large stands for infinity

// A state holds lo and hi for each variable in turn.
using State = std::vector<int>;

// A bound as text.
std::string bound(int value) {
  if (value >= kInf) {
    return "∞";
  }
  if (value <= -kInf) {
    return "-∞";
  }
  return std::to_string(value);
}

std::string interval(int lo, int hi) { return "[" + bound(lo) + ", " + bound(hi) + "]"; }

int clamp(std::int64_t value) {
  return static_cast<int>(std::max<std::int64_t>(-kInf, std::min<std::int64_t>(kInf, value)));
}

// The smallest state that covers both.
State join(const State& a, const State& b) {
  State out;
  for (std::size_t k = 0; k < a.size(); k += 2) {
    out.push_back(std::min(a[k], b[k]));
    out.push_back(std::max(a[k + 1], b[k + 1]));
  }
  return out;
}

// A bound that has moved since last time is not followed step by step: it jumps to infinity.
State widen(const State& old, const State& now) {
  State out;
  for (std::size_t k = 0; k < old.size(); k += 2) {
    out.push_back(now[k] >= old[k] ? old[k] : -kInf);
    out.push_back(now[k + 1] <= old[k + 1] ? old[k + 1] : kInf);
  }
  return out;
}

// Take back what widening gave away: an infinite bound is replaced by the recomputed one.
State narrow(const State& old, const State& now) {
  State out;
  for (std::size_t k = 0; k < old.size(); k += 2) {
    out.push_back(old[k] == -kInf ? now[k] : old[k]);
    out.push_back(old[k + 1] == kInf ? now[k + 1] : old[k + 1]);
  }
  return out;
}

// An assignment `target = tokens`, where the tokens are one operand or `operand + operand` or
// `operand - operand`, or an access a[target] to the array when there are no tokens.
struct Statement {
  bool access;
  std::string target;
  std::vector<std::string> tokens;
};

// A condition `variable comparison constant` on an edge. An edge that is always taken has none.
struct Guard {
  bool present;
  std::string variable;
  std::string comparison;
  int constant;
};

// A control-flow graph whose block 0 is the entry, the statements of each block and a guard on each
// edge. The state on entry to a block is missing while no path is known to reach it.
class IntervalAnalysis {
 public:
  IntervalAnalysis(TracedGraph& graph, const Json& input, Tracer& t)
      : graph_(graph),
        t_(t),
        n_(graph.size()),
        length_(static_cast<int>(input["length"].as_int())),
        widening_(input["widening"].as_bool()),
        max_visits_(static_cast<int>(input["max_visits"].as_int())),
        table_(make_table(graph, input, t)),
        into_(graph.size()) {}

  bool widening() const { return widening_; }
  int visits() const { return visits_; }

  // Push states along the edges until none changes. Returns false if that took more than the allowed
  // number of block visits, in which case the states are not yet safe to use.
  bool analyse() {
    State top;  // nothing is known about any variable on entry
    for (std::size_t v = 0; v < variables_.size(); v++) {
      top.push_back(-kInf);
      top.push_back(kInf);
    }
    into_[0] = top;
    show_entry(0);
    TracedQueue worklist = t_.queue("worklist", "cfg");
    std::vector<bool> queued(n_, false);
    worklist.push(0);
    queued[0] = true;
    while (!worklist.empty()) {
      if (visits_ == max_visits_) {
        return false;
      }
      const int b = worklist.pop();
      queued[b] = false;
      visits_++;
      t_.set("block visits", visits_);
      graph_.mark_node(b, "active");
      const State out = transfer(b, *into_[b], true);
      for (std::size_t k = 0; k < edges_.size(); k++) {
        if (edges_[k].first != b) {
          continue;
        }
        const int s = edges_[k].second;
        const std::optional<State> arriving = refine(out, guards_[k]);
        if (!arriving) {
          continue;  // the guard cannot hold: nothing flows along this edge
        }
        State merged = into_[s] ? join(*into_[s], *arriving) : *arriving;
        if (widening_ && widen_at_[s] && into_[s]) {
          const State widened = widen(*into_[s], merged);
          if (widened != merged) {
            t_.note(describe(*into_[s], merged) + " at the loop header " + graph_.label(s) +
                    ": widening sends the moving bound to infinity instead of following it");
          }
          merged = widened;
        }
        if (!into_[s] || merged != *into_[s]) {
          into_[s] = merged;
          show_entry(s);
          if (!queued[s]) {
            queued[s] = true;
            worklist.push(s);
          }
        }
      }
      graph_.mark_node(b, "visited");
    }
    return true;
  }

  // Recompute the entry state of every block once from its predecessors, in block order, and let the
  // result replace infinite bounds. Returns how many blocks improved.
  int narrowing_pass() {
    int improved = 0;
    for (int b = 1; b < n_; b++) {
      if (!into_[b]) {
        continue;
      }
      std::optional<State> recomputed;
      for (std::size_t k = 0; k < edges_.size(); k++) {
        const int p = edges_[k].first;
        if (edges_[k].second == b && into_[p]) {
          const std::optional<State> arriving = refine(transfer(p, *into_[p], false), guards_[k]);
          if (arriving) {
            recomputed = recomputed ? join(*recomputed, *arriving) : *arriving;
          }
        }
      }
      if (!recomputed) {
        continue;
      }
      const State narrowed = narrow(*into_[b], *recomputed);
      if (narrowed != *into_[b]) {
        improved++;
        graph_.mark_node(b, "active");
        into_[b] = narrowed;
        show_entry(b);
        graph_.mark_node(b, "visited");
      }
    }
    for (int b = 0; b < n_; b++) {
      if (into_[b]) {
        transfer(b, *into_[b], true);
      }
    }
    return improved;
  }

  // Decide every array access: "safe" if the whole range of the index is inside the array, "alarm" if
  // some of it is outside, "unreached" if no path gets to the access.
  std::vector<std::string> check() {
    std::vector<std::string> verdicts;
    for (int b = 0; b < n_; b++) {
      std::optional<State> state = into_[b];
      for (std::size_t k = 0; k < blocks_[b].size(); k++) {
        const Statement& statement = blocks_[b][k];
        const int row = entry_row_[b] + 1 + static_cast<int>(k);
        if (!state) {
          if (statement.access) {
            verdicts.push_back("unreached");
          }
          continue;
        }
        const int v = index_of(statement.target);
        if (!statement.access) {
          const std::pair<int, int> range = evaluate(statement.tokens, *state);
          (*state)[2 * v] = range.first;
          (*state)[2 * v + 1] = range.second;
          continue;
        }
        const int lo = (*state)[2 * v];
        const int hi = (*state)[2 * v + 1];
        const bool safe = lo >= 0 && hi <= length_ - 1;
        verdicts.push_back(safe ? "safe" : "alarm");
        table_.mark(row, 2 * v, safe ? "done" : "target");
        table_.mark(row, 2 * v + 1, safe ? "done" : "target");
        if (!safe) {
          t_.note("a[" + statement.target + "] in " + graph_.label(b) + ": " + statement.target +
                  " may be anywhere in " + interval(lo, hi) + ", and the array has elements 0 to " +
                  std::to_string(length_ - 1));
        }
      }
    }
    return verdicts;
  }

 private:
  // Read the program, write the guards on the edges, and make the table of ranges: a row for the entry
  // of every block and for every statement, and two columns for every variable.
  TracedGrid make_table(TracedGraph& graph, const Json& input, Tracer& t) {
    for (const Json& block : input["blocks"].as_array()) {
      blocks_.emplace_back();
      for (const Json& item : block.as_array()) {
        Statement statement;
        statement.access = !item.contains("def");
        statement.target = item[statement.access ? "index" : "def"].as_string();
        remember(statement.target);
        if (!statement.access) {
          for (const Json& token : item["expr"].as_array()) {
            statement.tokens.push_back(token.as_string());
            if (token.as_string()[0] >= 'a' && token.as_string()[0] <= 'z') {
              remember(token.as_string());
            }
          }
        }
        blocks_.back().push_back(statement);
      }
    }
    for (const Json& item : input["guards"].as_array()) {
      Guard guard{item.size() > 0, "", "", 0};
      if (guard.present) {
        guard.variable = item[0].as_string();
        guard.comparison = item[1].as_string();
        guard.constant = static_cast<int>(item[2].as_int());
        remember(guard.variable);
      }
      guards_.push_back(guard);
    }
    widen_at_.assign(n_, false);  // the blocks an edge leads back to: every loop passes through one
    for (const Edge& edge : graph.edges()) {
      const Guard& guard = guards_[edges_.size()];
      edges_.emplace_back(edge.u, edge.v);
      if (edge.u >= edge.v) {
        widen_at_[edge.v] = true;
      }
      if (guard.present) {
        graph.label_edge(edge.u, edge.v,
                         guard.variable + " " + guard.comparison + " " + std::to_string(guard.constant));
      }
    }
    std::vector<std::string> labels;
    for (int b = 0; b < n_; b++) {
      entry_row_.push_back(static_cast<int>(labels.size()));
      labels.push_back(graph.label(b) + " entry");
      for (const Statement& statement : blocks_[b]) {
        if (statement.access) {
          labels.push_back("a[" + statement.target + "] = 0");
        } else {
          std::string text;
          for (const std::string& token : statement.tokens) {
            text += (text.empty() ? "" : " ") + token;
          }
          labels.push_back(statement.target + " = " + text);
        }
      }
    }
    std::vector<std::string> columns;
    for (const std::string& name : variables_) {
      columns.push_back(name + " min");
      columns.push_back(name + " max");
    }
    shown_.assign(labels.size(), std::vector<std::optional<int>>(columns.size()));
    return t.table("ranges", labels, columns);
  }

  void remember(const std::string& name) {
    if (std::find(variables_.begin(), variables_.end(), name) == variables_.end()) {
      variables_.push_back(name);
    }
  }

  int index_of(const std::string& name) const {
    return static_cast<int>(std::find(variables_.begin(), variables_.end(), name) - variables_.begin());
  }

  // Write the range of variable v into a row of the table, if it is not there already.
  void show(int row, int v, const State& state) {
    for (int c = 2 * v; c <= 2 * v + 1; c++) {
      if (shown_[row][c] != state[c]) {
        shown_[row][c] = state[c];
        if (-kInf < state[c] && state[c] < kInf) {
          table_.set(row, c, state[c]);
        } else {
          table_.set_text(row, c, bound(state[c]));
        }
      }
    }
  }

  void show_entry(int b) {
    for (int v = 0; v < static_cast<int>(variables_.size()); v++) {
      show(entry_row_[b], v, *into_[b]);
    }
  }

  // The range of a variable, or the single value of a constant.
  std::pair<int, int> operand(const std::string& token, const State& state) const {
    const int v = index_of(token);
    if (v < static_cast<int>(variables_.size())) {
      return {state[2 * v], state[2 * v + 1]};
    }
    return {std::stoi(token), std::stoi(token)};
  }

  // The range of `operand`, `operand + operand` or `operand - operand`.
  std::pair<int, int> evaluate(const std::vector<std::string>& tokens, const State& state) const {
    const std::pair<int, int> first = operand(tokens[0], state);
    if (tokens.size() == 1) {
      return first;
    }
    std::pair<int, int> other = operand(tokens[2], state);
    if (tokens[1] == "-") {
      other = {-other.second, -other.first};
    } else if (tokens[1] != "+") {
      throw std::invalid_argument("unknown operator " + tokens[1]);
    }
    const int lo = first.first == -kInf || other.first == -kInf
                       ? -kInf
                       : clamp(static_cast<std::int64_t>(first.first) + other.first);
    const int hi = first.second == kInf || other.second == kInf
                       ? kInf
                       : clamp(static_cast<std::int64_t>(first.second) + other.second);
    return {lo, hi};
  }

  // The state at the end of block b, given the state at its start.
  State transfer(int b, State state, bool visible) {
    for (std::size_t k = 0; k < blocks_[b].size(); k++) {
      const Statement& statement = blocks_[b][k];
      const int v = index_of(statement.target);
      if (!statement.access) {
        const std::pair<int, int> range = evaluate(statement.tokens, state);
        state[2 * v] = range.first;
        state[2 * v + 1] = range.second;
      }
      if (visible) {
        show(entry_row_[b] + 1 + static_cast<int>(k), v, state);
      }
    }
    return state;
  }

  // The part of a state in which a guard holds, or nothing if it holds nowhere in it.
  std::optional<State> refine(const State& state, const Guard& guard) const {
    if (!guard.present) {
      return state;
    }
    const int v = index_of(guard.variable);
    int lo = state[2 * v];
    int hi = state[2 * v + 1];
    if (guard.comparison == "<") {
      hi = std::min(hi, guard.constant - 1);
    } else if (guard.comparison == "<=") {
      hi = std::min(hi, guard.constant);
    } else if (guard.comparison == ">") {
      lo = std::max(lo, guard.constant + 1);
    } else if (guard.comparison == ">=") {
      lo = std::max(lo, guard.constant);
    } else {
      throw std::invalid_argument("unknown comparison " + guard.comparison);
    }
    if (lo > hi) {
      return std::nullopt;
    }
    State out = state;
    out[2 * v] = lo;
    out[2 * v + 1] = hi;
    return out;
  }

  // The first variable whose range differs between two states, in words.
  std::string describe(const State& old, const State& now) const {
    for (std::size_t v = 0; v < variables_.size(); v++) {
      if (old[2 * v] != now[2 * v] || old[2 * v + 1] != now[2 * v + 1]) {
        return variables_[v] + " grew from " + interval(old[2 * v], old[2 * v + 1]) + " to " +
               interval(now[2 * v], now[2 * v + 1]);
      }
    }
    return "nothing changed";
  }

  TracedGraph& graph_;
  Tracer& t_;
  int n_;
  int length_;
  bool widening_;
  int max_visits_;
  std::vector<std::vector<Statement>> blocks_;
  std::vector<Guard> guards_;
  std::vector<std::pair<int, int>> edges_;
  std::vector<std::string> variables_;
  std::vector<bool> widen_at_;
  std::vector<int> entry_row_;
  std::vector<std::vector<std::optional<int>>> shown_;
  TracedGrid table_;
  std::vector<std::optional<State>> into_;
  int visits_ = 0;
};

int count(const std::vector<std::string>& verdicts, const std::string& wanted) {
  return static_cast<int>(std::count(verdicts.begin(), verdicts.end(), wanted));
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Index proved in bounds");
  t.legend("target", "Index may be out of bounds");
  t.set("array length", input["length"]);
  TracedGraph graph = t.graph("cfg", input["cfg"]);
  IntervalAnalysis analysis(graph, input, t);
  if (!analysis.analyse()) {
    t.note("Gave up after " + std::to_string(analysis.visits()) +
           " block visits with the ranges still growing: nothing is proved. Without widening the analysis "
           "needs as many rounds as the loop itself");
    return;
  }
  if (!analysis.widening()) {
    const std::vector<std::string> verdicts = analysis.check();
    t.note("The ranges stopped changing after " + std::to_string(analysis.visits()) +
           " block visits, with no widening and so nothing to narrow. Accesses proved in bounds: " +
           std::to_string(count(verdicts, "safe")) + " of " + std::to_string(verdicts.size()));
    return;
  }
  const std::vector<std::string> first = analysis.check();
  if (count(first, "alarm") > 0) {
    t.note("Widening may have thrown away more than it had to: one narrowing pass, then the check again");
  } else {
    t.note("Every access is proved already. One narrowing pass tightens the infinite bounds all the same");
  }
  analysis.narrowing_pass();
  const std::vector<std::string> verdicts = analysis.check();
  t.note("After " + std::to_string(analysis.visits()) + " block visits and one narrowing pass: " +
         std::to_string(count(verdicts, "safe")) + " of " + std::to_string(verdicts.size()) +
         " accesses proved in bounds, " + std::to_string(count(verdicts, "alarm")) + " reported");
}

ALGOVIZ_TOPIC("developer-tools/abstract-interpretation", run)

}  // namespace
