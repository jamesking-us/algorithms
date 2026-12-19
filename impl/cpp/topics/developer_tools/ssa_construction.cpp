// SSA construction: find which block dominates which, place a phi function wherever two definitions of
// a variable can meet, and rename so that every name is assigned exactly once.
#include <algorithm>
#include <bit>
#include <stdexcept>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Variables start with a small letter. `if` and `return` are keywords, and a name that ends with a
// bracket, such as `f(`, is a function.
bool is_variable(const std::string& token) {
  return token[0] >= 'a' && token[0] <= 'z' && token.back() != '(' && token != "if" && token != "return";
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

// An assignment (target is not empty), a branch or a return.
struct Statement {
  std::string target;
  std::vector<std::string> tokens;
};

// A phi function at the top of a block: one argument for each predecessor of the block.
struct Phi {
  int variable;
  std::string target;
  std::vector<std::string> arguments;
  int row;  // its row in the table of code
};

// A control-flow graph whose block 0 is the entry, and the statements of each block.
//
// A set of blocks is one integer with bit b set when block b is in it.
class SsaBuilder {
 public:
  SsaBuilder(TracedGraph& graph, const Json& blocks, Tracer& t)
      : graph_(graph),
        t_(t),
        n_(graph.size()),
        successors_(graph.size()),
        predecessors_(graph.size()),
        dom_(graph.size(), 0),
        idom_(graph.size(), -1),
        frontier_(graph.size(), 0),
        phis_(graph.size()),
        renamed_(graph.size()),
        code_(make_table(graph, blocks, t)) {
    counter_.assign(variables_.size(), 0);
    stack_.assign(variables_.size(), std::vector<int>{0});  // version 0 is the value a variable has on entry
  }

  // dom[b], the blocks that are on every path from the entry to b. Returns the number of passes.
  //
  // The entry is dominated only by itself. Every other block starts with all blocks and is cut down
  // to itself plus what all its predecessors agree on, until a whole pass changes nothing.
  int dominators() {
    const int everything = (1 << n_) - 1;
    for (int b = 0; b < n_; b++) {
      dom_[b] = b == 0 ? 1 : everything;
      t_.set("dom " + graph_.label(b), names(dom_[b]));
    }
    int passes = 0;
    bool changed = true;
    while (changed) {
      changed = false;
      passes++;
      t_.set("pass", passes);
      for (int b = 1; b < n_; b++) {
        graph_.mark_node(b, "active");
        int agreed = everything;
        for (int p : predecessors_[b]) {
          graph_.inspect(p, b);
          agreed &= dom_[p];
        }
        agreed |= 1 << b;
        if (agreed != dom_[b]) {
          dom_[b] = agreed;
          t_.set("dom " + graph_.label(b), names(agreed));
          changed = true;
        }
        graph_.mark_node(b, "idle");
      }
    }
    t_.set("pass", nullptr);
    return passes;
  }

  // idom[b], the closest block that dominates b and is not b. These links form a tree with the entry
  // at its root.
  //
  // The dominators of a block lie on one chain from the entry, so the closest is the one with the
  // most dominators of its own.
  void immediate_dominators() {
    for (int b = 1; b < n_; b++) {
      int best = -1;
      for (int d = 0; d < n_; d++) {
        if (d != b && has(dom_[b], d)) {
          if (best == -1 || count(dom_[d]) > count(dom_[best])) {
            best = d;
          }
        }
      }
      idom_[b] = best;
    }
    for (int b = 0; b < n_; b++) {
      t_.set("dom " + graph_.label(b), nullptr);
    }
    for (int b = 1; b < n_; b++) {
      t_.set("idom " + graph_.label(b), graph_.label(idom_[b]));
    }
  }

  // frontier[b]: the blocks where b's dominance ends. Such a block has a predecessor that b
  // dominates, but b does not strictly dominate the block itself.
  //
  // For each block with several predecessors, climb the idom links from each predecessor and stop
  // at the block's own immediate dominator: every block passed has it in its frontier.
  void frontiers() {
    for (int b = 0; b < n_; b++) {
      if (predecessors_[b].size() < 2) {
        continue;
      }
      for (int p : predecessors_[b]) {
        graph_.inspect(p, b);
        int runner = p;
        while (runner != idom_[b]) {
          if (!has(frontier_[runner], b)) {
            frontier_[runner] |= 1 << b;
            t_.set("DF " + graph_.label(runner), names(frontier_[runner]));
          }
          runner = idom_[runner];
        }
      }
    }
  }

  // Give a variable a phi at every block in the dominance frontier of a block that assigns it. The
  // phi is itself an assignment, so its block's frontier counts too. Returns the number placed.
  int place_phis() {
    int placed = 0;
    for (int v = 0; v < static_cast<int>(variables_.size()); v++) {
      const std::string& name = variables_[v];
      std::vector<int> work;
      for (int b = 0; b < n_; b++) {
        const bool assigns = std::any_of(blocks_[b].begin(), blocks_[b].end(),
                                         [&](const Statement& s) { return s.target == name; });
        if (assigns) {
          work.push_back(b);
        }
      }
      if (work.empty()) {
        continue;
      }
      t_.set("variable", name);
      std::vector<bool> queued(n_, false);
      for (int b : work) {
        queued[b] = true;
        graph_.mark_node(b, "done");
      }
      std::vector<bool> has_phi(n_, false);
      int found = 0;
      for (std::size_t next = 0; next < work.size(); next++) {
        const int b = work[next];
        for (int d = 0; d < n_; d++) {
          if (has(frontier_[b], d) && !has_phi[d]) {
            has_phi[d] = true;
            Phi phi{v, "", std::vector<std::string>(predecessors_[d].size(), ""), -1};
            found++;
            graph_.mark_node(d, "target");
            phi.row = code_.add_row(graph_.label(d) + ": " + name + " = phi");
            code_.mark(phi.row, 0, "target");
            phis_[d].push_back(phi);
            t_.note("Phi for " + name + " at " + graph_.label(d) + ": it is in the dominance frontier of " +
                    graph_.label(b) + ", which assigns " + name);
            if (!queued[d]) {
              queued[d] = true;
              work.push_back(d);
            }
          }
        }
      }
      if (found == 0) {
        t_.note("No phi for " + name + ": the blocks that assign it have empty dominance frontiers");
      }
      for (int b = 0; b < n_; b++) {
        if (queued[b]) {
          graph_.mark_node(b, "idle");
        }
      }
      placed += found;
    }
    t_.set("variable", nullptr);
    return placed;
  }

  // Rename block b, tell the phis of its successors which name arrives from b, rename the blocks b
  // immediately dominates, and then forget the names b introduced. Called on the entry, this walks
  // the whole dominator tree.
  void rename(int b) {
    graph_.mark_node(b, "active");
    std::vector<int> pushed;
    for (Phi& phi : phis_[b]) {
      phi.target = fresh(phi.variable);
      pushed.push_back(phi.variable);
      code_.set_text(phi.row, 0, phi.target);
    }
    for (int k = 0; k < static_cast<int>(blocks_[b].size()); k++) {
      const Statement& statement = blocks_[b][k];
      const int row = first_row_[b] + k;
      std::vector<std::string> tokens;
      int reads = 0;
      for (const std::string& token : statement.tokens) {
        if (is_variable(token)) {
          tokens.push_back(current(index_of(token)));
          reads++;
          code_.set_text(row, reads, tokens.back());
        } else {
          tokens.push_back(token);
        }
      }
      std::string text = join(tokens);
      if (!statement.target.empty()) {
        const int v = index_of(statement.target);
        const std::string name = fresh(v);
        pushed.push_back(v);
        code_.set_text(row, 0, name);
        text = name + " = " + text;
      }
      renamed_[b].push_back(text);
      t_.set("in SSA form", text);
    }
    for (int s : successors_[b]) {
      const auto found = std::find(predecessors_[s].begin(), predecessors_[s].end(), b);
      const int position = static_cast<int>(found - predecessors_[s].begin());
      if (!phis_[s].empty()) {
        graph_.inspect(b, s);
      }
      for (Phi& phi : phis_[s]) {
        phi.arguments[position] = current(phi.variable);
        code_.set_text(phi.row, 1 + position, phi.arguments[position]);
      }
    }
    for (int child = 1; child < n_; child++) {
      if (idom_[child] == b) {
        rename(child);
      }
    }
    for (auto v = pushed.rbegin(); v != pushed.rend(); ++v) {
      stack_[*v].pop_back();
    }
    graph_.mark_node(b, "visited");
  }

  // Run every step. Returns the number of phi functions placed.
  int build() {
    dominators();
    immediate_dominators();
    frontiers();
    const int placed = place_phis();
    rename(0);
    t_.set("in SSA form", nullptr);
    return placed;
  }

 private:
  static bool has(int set, int b) { return (set >> b & 1) != 0; }
  static int count(int set) { return std::popcount(static_cast<unsigned>(set)); }

  // Read the edges and the statements, check the graph, and make the table of code: one row for
  // every statement, a column for the name it defines and one for each name it reads.
  TracedGrid make_table(const TracedGraph& graph, const Json& blocks, Tracer& t) {
    for (const Edge& edge : graph.edges()) {
      successors_[edge.u].push_back(edge.v);
      predecessors_[edge.v].push_back(edge.u);
    }
    if (!predecessors_[0].empty()) {
      throw std::invalid_argument("the entry block must have no predecessor");
    }
    std::vector<bool> seen(n_, false);
    seen[0] = true;
    std::vector<int> stack{0};
    while (!stack.empty()) {
      const int u = stack.back();
      stack.pop_back();
      for (int v : successors_[u]) {
        if (!seen[v]) {
          seen[v] = true;
          stack.push_back(v);
        }
      }
    }
    if (std::find(seen.begin(), seen.end(), false) != seen.end()) {
      throw std::invalid_argument("every block must be reachable from the entry");
    }
    std::vector<std::string> labels;
    std::size_t widest = 1;  // the most names one statement reads, or one phi merges
    for (int b = 0; b < n_; b++) {
      first_row_.push_back(static_cast<int>(labels.size()));
      widest = std::max(widest, predecessors_[b].size());
      blocks_.emplace_back();
      for (const Json& item : blocks[b].as_array()) {
        Statement statement;
        statement.target = item.contains("def") ? item["def"].as_string() : "";
        std::vector<std::string> names{statement.target};
        for (const Json& token : item["expr"].as_array()) {
          statement.tokens.push_back(token.as_string());
          if (is_variable(token.as_string())) {
            names.push_back(token.as_string());
          }
        }
        widest = std::max(widest, names.size() - 1);
        for (const std::string& name : names) {
          if (!name.empty() && std::find(variables_.begin(), variables_.end(), name) == variables_.end()) {
            variables_.push_back(name);  // in order of first appearance
          }
        }
        const std::string text =
            statement.target.empty() ? join(statement.tokens) : statement.target + " = " + join(statement.tokens);
        labels.push_back(graph.label(b) + ": " + text);
        blocks_.back().push_back(statement);
      }
    }
    std::vector<std::string> columns{"defines"};
    for (std::size_t k = 0; k < widest; k++) {
      columns.push_back("arg " + std::to_string(k + 1));
    }
    return t.table("code", labels, columns);
  }

  // The labels of a set of blocks.
  std::string names(int blocks) const {
    std::string text;
    for (int b = 0; b < n_; b++) {
      if (has(blocks, b)) {
        text += (text.empty() ? "" : " ") + graph_.label(b);
      }
    }
    return text;
  }

  int index_of(const std::string& name) const {
    return static_cast<int>(std::find(variables_.begin(), variables_.end(), name) - variables_.begin());
  }

  // The name that variable v goes by at this point of the walk.
  std::string current(int v) const { return variables_[v] + std::to_string(stack_[v].back()); }

  // A new name for variable v, which is from now on the current one.
  std::string fresh(int v) {
    counter_[v]++;
    stack_[v].push_back(counter_[v]);
    return current(v);
  }

  TracedGraph& graph_;
  Tracer& t_;
  int n_;
  std::vector<std::vector<int>> successors_;
  std::vector<std::vector<int>> predecessors_;
  std::vector<std::vector<Statement>> blocks_;
  std::vector<std::string> variables_;
  std::vector<int> first_row_;  // the row of each block's first statement in the table of code
  std::vector<int> dom_;
  std::vector<int> idom_;
  std::vector<int> frontier_;
  std::vector<std::vector<Phi>> phis_;
  std::vector<std::vector<std::string>> renamed_;  // the statements of each block in SSA form
  std::vector<int> counter_;
  std::vector<std::vector<int>> stack_;
  TracedGrid code_;
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "Assigns the variable");
  t.legend("target", "Gets a phi");
  t.legend("visited", "Renamed");
  t.legend("active", "Being renamed");
  TracedGraph graph = t.graph("cfg", input["cfg"]);
  SsaBuilder builder(graph, input["blocks"], t);
  const int placed = builder.build();
  if (placed == 0) {
    t.note("No two definitions of a variable ever meet, so no phi was needed: every name is assigned once");
  } else {
    t.note(std::to_string(placed) + " phi function" + (placed == 1 ? "" : "s") +
           " placed: every name is now assigned exactly once");
  }
}

ALGOVIZ_TOPIC("developer-tools/ssa-construction", run)

}  // namespace
