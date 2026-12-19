// Register allocation: work out where each temporary of a piece of straight-line code is live, then
// fit the temporaries into k registers twice, by linear scan over live intervals and by colouring the
// interference graph.
#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The mark that stands for each register.
const std::vector<std::string> kRegisterStates = {"path", "tree", "pivot"};

// Temporaries start with a small letter. `return` is a keyword, and a name that ends with a bracket,
// such as `f(`, is a function.
bool is_variable(const std::string& token) {
  return token[0] >= 'a' && token[0] <= 'z' && token.back() != '(' && token != "return";
}

// Tokens as source text: spaces between them, except inside the brackets of a call.
std::string join(const std::vector<std::string>& tokens) {
  std::string text;
  for (std::size_t k = 0; k < tokens.size(); k++) {
    if (k > 0 && tokens[k - 1].back() != '(' && tokens[k] != ")" && tokens[k] != ",") {
      text += " ";
    }
    text += tokens[k];
  }
  return text;
}

bool has(int set, int v) { return (set >> v & 1) != 0; }

// Straight-line code over temporaries, and k registers to keep them in.
//
// Every temporary is written before it is read. A temporary ends up in a register, or in -1 if it is
// spilled to memory.
class Allocator {
 public:
  Allocator(const Json& code, int registers, Tracer& t)
      : t_(t), k_(registers), live_(read(code, registers, t)), result_(t.table("registers", {"linear scan", "colouring"}, names_)) {
    lines_ = static_cast<int>(target_.size());
    count_ = static_cast<int>(names_.size());
    live_out_.assign(lines_, 0);
    start_.assign(count_, -1);
    end_.assign(count_, -1);
  }

  // Walk the code backwards. A temporary is live after a statement if a later statement reads it
  // before any statement writes it again.
  void liveness() {
    int live = 0;
    for (int line = lines_ - 1; line >= 0; line--) {
      live_out_[line] = live;
      for (int v = 0; v < count_; v++) {
        if (has(live, v)) {
          live_.mark(line, v, "done");
        }
      }
      if (target_[line] != -1) {
        live &= ~(1 << target_[line]);
        live_.set_text(line, target_[line], "def");
      }
      for (int v : uses_[line]) {
        live |= 1 << v;
        live_.set_text(line, v, v == target_[line] ? "both" : "use");
      }
    }
  }

  // Each temporary's interval: from the first statement that mentions it to the last. Linear scan
  // keeps no more than this, so it cannot see a gap in which the value is not needed. Returns the
  // number of cells that lie in such a gap.
  int intervals() {
    for (int line = 0; line < lines_; line++) {
      std::vector<int> mentioned = uses_[line];
      mentioned.push_back(target_[line]);
      for (int v : mentioned) {
        if (v != -1) {
          if (start_[v] == -1) {
            start_[v] = line;
          }
          end_[v] = line;
        }
      }
    }
    int holes = 0;
    for (int v = 0; v < count_; v++) {
      for (int line = start_[v]; line < end_[v]; line++) {
        if (!has(live_out_[line], v)) {
          live_.mark(line, v, "visited");
          holes++;
        }
      }
    }
    return holes;
  }

  // Take the intervals in order of their start. `active` holds the intervals that occupy a register
  // now, in order of their end. An interval that starts when every register is taken forces a spill:
  // of itself or of the active interval that ends last, whichever ends later.
  std::vector<int> linear_scan() {
    std::vector<int> order;
    for (int v = 0; v < count_; v++) {
      order.push_back(v);
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return start_[a] < start_[b]; });
    std::vector<int> reg(count_, -1);
    std::vector<bool> free(k_, true);
    std::vector<int> active;
    for (int v : order) {
      while (!active.empty() && end_[active.front()] <= start_[v]) {
        free[reg[active.front()]] = true;  // its last use is here or earlier: the register is free
        active.erase(active.begin());
      }
      if (static_cast<int>(active.size()) == k_) {
        const int last = active.back();
        if (end_[last] > end_[v]) {
          t_.note("No register is free for " + names_[v] + ": " + names_[last] +
                  " is needed for longer, so it is spilled and " + names_[v] + " takes its register");
          reg[v] = reg[last];
          reg[last] = -1;
          show(0, last, -1);
          active.pop_back();
        } else {
          t_.note("No register is free for " + names_[v] + ", and no active interval ends later than it does: " +
                  names_[v] + " is spilled");
        }
      } else {
        reg[v] = static_cast<int>(std::find(free.begin(), free.end(), true) - free.begin());
      }
      if (reg[v] != -1) {
        free[reg[v]] = false;
        std::size_t place = 0;
        while (place < active.size() && end_[active[place]] <= end_[v]) {
          place++;
        }
        active.insert(active.begin() + static_cast<std::ptrdiff_t>(place), v);
      }
      show(0, v, reg[v]);
      std::string held;
      for (int u : active) {
        held += (held.empty() ? "" : " ") + names_[u];
      }
      t_.set("active", held);
    }
    t_.set("active", nullptr);
    return reg;
  }

  // The interference graph: two temporaries are joined when one is assigned while the other is live,
  // so they cannot share a register.
  Json interference() const {
    std::vector<std::pair<int, int>> pairs;
    for (int line = 0; line < lines_; line++) {
      const int d = target_[line];
      for (int v = 0; v < count_; v++) {
        if (d != -1 && v != d && has(live_out_[line], v)) {
          const std::pair<int, int> edge{std::min(d, v), std::max(d, v)};
          if (std::find(pairs.begin(), pairs.end(), edge) == pairs.end()) {
            pairs.push_back(edge);
          }
        }
      }
    }
    Json::Array nodes;
    for (const std::string& name : names_) {
      nodes.push_back(Json(Json::Object{{"label", name}}));
    }
    Json::Array edges;
    for (const auto& [u, v] : pairs) {
      edges.push_back(Json(Json::Array{u, v}));
    }
    return Json(Json::Object{{"directed", false}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
  }

  // Simplify: keep removing a temporary with fewer than k neighbours left, since whatever its
  // neighbours get, a register will remain for it. If none is left, remove the one with the most
  // neighbours and hope. Select: put them back in reverse order, each in the lowest register that none
  // of its neighbours has; one that finds none is spilled.
  std::vector<int> colour(TracedGraph& graph) {
    std::vector<std::vector<int>> neighbours(count_);
    for (const Edge& edge : graph.edges()) {
      neighbours[edge.u].push_back(edge.v);
      neighbours[edge.v].push_back(edge.u);
    }
    std::vector<int> degree(count_);
    for (int v = 0; v < count_; v++) {
      degree[v] = static_cast<int>(neighbours[v].size());
      graph.set_value(v, degree[v]);
    }
    std::vector<bool> removed(count_, false);
    TracedStack stack = t_.stack("stack", "interference");
    for (int round = 0; round < count_; round++) {
      int pick = -1;
      for (int v = 0; v < count_; v++) {
        if (!removed[v] && degree[v] < k_) {
          pick = v;
          break;
        }
      }
      if (pick == -1) {
        for (int v = 0; v < count_; v++) {
          if (!removed[v] && (pick == -1 || degree[v] > degree[pick])) {
            pick = v;
          }
        }
        graph.mark_node(pick, "frontier");
        t_.note("Every temporary left has as many neighbours as there are registers, or more: " + names_[pick] +
                " has the most, so it is removed in the hope that a register is left for it");
      }
      removed[pick] = true;
      stack.push(pick);
      graph.mark_node(pick, "rejected");
      for (int u : neighbours[pick]) {
        if (!removed[u]) {
          degree[u]--;
          graph.set_value(u, degree[u]);
        }
      }
    }
    std::vector<int> reg(count_, -1);
    while (!stack.empty()) {
      const int v = stack.pop();
      std::vector<bool> taken(k_, false);
      for (int u : graph.neighbors(v)) {
        if (!removed[u] && reg[u] != -1) {
          taken[reg[u]] = true;
        }
      }
      removed[v] = false;
      const auto spare = std::find(taken.begin(), taken.end(), false);
      if (spare != taken.end()) {
        reg[v] = static_cast<int>(spare - taken.begin());
        graph.mark_node(v, kRegisterStates[reg[v]]);
      } else {
        graph.mark_node(v, "target");
        t_.note("No register is left for " + names_[v] + ": its neighbours hold every one, so it is spilled");
      }
      show(1, v, reg[v]);
    }
    return reg;
  }

 private:
  // Read the statements, number the temporaries in order of first assignment, and make the table that
  // shows where each is live: one row for every statement, one column for every temporary.
  TracedGrid read(const Json& code, int registers, Tracer& t) {
    if (registers < 1 || registers > static_cast<int>(kRegisterStates.size())) {
      throw std::invalid_argument("the number of registers must be from 1 to " +
                                  std::to_string(kRegisterStates.size()));
    }
    std::vector<std::string> labels;
    int number = 0;
    for (const Json& statement : code.as_array()) {
      std::vector<int> reads;
      std::vector<std::string> tokens;
      for (const Json& item : statement["expr"].as_array()) {
        const std::string& token = item.as_string();
        tokens.push_back(token);
        if (is_variable(token)) {
          const int v = index_of(token);
          if (v == static_cast<int>(names_.size())) {
            throw std::invalid_argument(token + " is read before it is written");
          }
          if (std::find(reads.begin(), reads.end(), v) == reads.end()) {
            reads.push_back(v);
          }
        }
      }
      uses_.push_back(reads);
      const std::string name = statement.contains("def") ? statement["def"].as_string() : "";
      if (!name.empty() && index_of(name) == static_cast<int>(names_.size())) {
        names_.push_back(name);
      }
      target_.push_back(name.empty() ? -1 : index_of(name));
      number++;
      labels.push_back(std::to_string(number) + ": " + (name.empty() ? "" : name + " = ") + join(tokens));
    }
    return t.table("live", labels, names_);
  }

  int index_of(const std::string& name) const {
    return static_cast<int>(std::find(names_.begin(), names_.end(), name) - names_.begin());
  }

  // Write where a temporary lives into the table of results.
  void show(int row, int v, int reg) {
    if (reg == -1) {
      result_.set_text(row, v, "mem");
      result_.mark(row, v, "target");
    } else {
      result_.set_text(row, v, "r" + std::to_string(reg + 1));
      result_.mark(row, v, kRegisterStates[reg]);
    }
  }

  Tracer& t_;
  int k_;
  std::vector<std::string> names_;
  std::vector<int> target_;             // the temporary each statement assigns, or -1
  std::vector<std::vector<int>> uses_;  // the temporaries each statement reads
  int lines_ = 0;
  int count_ = 0;
  std::vector<int> live_out_;  // bit v is set when temporary v is needed after the statement
  std::vector<int> start_;     // first and last statement that mentions each temporary
  std::vector<int> end_;
  TracedGrid live_;
  TracedGrid result_;
};

void run(const Json& input, Tracer& t) {
  const int k = static_cast<int>(input["registers"].as_int());
  t.legend("done", "Live after this line");
  t.legend("visited", "In the interval, not live");
  t.legend("rejected", "Removed from the graph");
  t.legend("frontier", "May have to be spilled");
  t.legend("target", "Spilled to memory");
  for (int r = 0; r < std::min(k, static_cast<int>(kRegisterStates.size())); r++) {
    t.legend(kRegisterStates[r], "In register r" + std::to_string(r + 1));
  }
  t.set("registers", k);
  Allocator allocator(input["code"], k, t);
  allocator.liveness();
  const int holes = allocator.intervals();
  if (holes > 0) {
    t.note("Some intervals have gaps in which the value is not needed. Linear scan keeps the register "
           "through the gap; the interference graph does not join temporaries across it");
  }
  const std::vector<int> scan = allocator.linear_scan();
  TracedGraph graph = t.graph("interference", allocator.interference());
  const std::vector<int> coloured = allocator.colour(graph);
  t.set("spilled by linear scan", static_cast<int>(std::count(scan.begin(), scan.end(), -1)));
  t.set("spilled by colouring", static_cast<int>(std::count(coloured.begin(), coloured.end(), -1)));
}

ALGOVIZ_TOPIC("developer-tools/register-allocation", run)

}  // namespace
