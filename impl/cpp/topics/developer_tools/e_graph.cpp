// E-graphs and equality saturation: keep every form of an expression that the rewrite rules can reach
// in one shared structure, instead of committing to one rewrite at a time, and then pick the cheapest.
#include <algorithm>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kUnknown = 1'000'000;  // the cost of a class no term has been found for yet

// An expression or a pattern: an operator with arguments, or a leaf. A leaf whose name starts with
// `?` is a pattern variable, which matches anything.
struct Term {
  std::string op;
  std::vector<Term> kids;
};

// The term that starts at token `at`, which is left at the token after it.
Term read(const std::vector<std::string>& tokens, std::size_t& at) {
  if (at >= tokens.size() || tokens[at] == ")") {
    throw std::invalid_argument("a term is missing");
  }
  if (tokens[at] != "(") {
    return {tokens[at++], {}};
  }
  if (at + 1 >= tokens.size() || tokens[at + 1] == "(" || tokens[at + 1] == ")") {
    throw std::invalid_argument("an operator is missing");
  }
  Term term{tokens[at + 1], {}};
  at += 2;
  while (at < tokens.size() && tokens[at] != ")") {
    term.kids.push_back(read(tokens, at));
  }
  if (at == tokens.size()) {
    throw std::invalid_argument("a closing bracket is missing");
  }
  at++;
  return term;
}

// `(* a 2)` is a * 2: an operator and then its arguments, in brackets. A bare word is a leaf.
Term parse(const std::string& source) {
  std::vector<std::string> tokens;
  std::string word;
  for (char c : source + " ") {
    if (c == ' ' || c == '(' || c == ')') {
      if (!word.empty()) {
        tokens.push_back(word);
        word.clear();
      }
      if (c != ' ') {
        tokens.push_back(std::string(1, c));
      }
    } else {
      word += c;
    }
  }
  std::size_t at = 0;
  const Term term = read(tokens, at);
  if (at != tokens.size()) {
    throw std::invalid_argument("there is text after the end of the term");
  }
  return term;
}

std::string show(const Term& term) {
  if (term.kids.empty()) {
    return term.op;
  }
  std::string text;
  for (std::size_t k = 0; k < term.kids.size(); k++) {
    const Term& kid = term.kids[k];
    text += k == 0 ? "" : " " + term.op + " ";
    text += kid.kids.empty() ? show(kid) : "(" + show(kid) + ")";
  }
  return text;
}

std::string without_spaces(std::string text) {
  text.erase(std::remove(text.begin(), text.end(), ' '), text.end());
  return text;
}

bool same(const Term& a, const Term& b) {
  if (a.op != b.op || a.kids.size() != b.kids.size()) {
    return false;
  }
  for (std::size_t k = 0; k < a.kids.size(); k++) {
    if (!same(a.kids[k], b.kids[k])) {
      return false;
    }
  }
  return true;
}

bool is_variable(const Term& pattern) { return pattern.op[0] == '?'; }

struct Rule {
  std::string name;
  Term lhs;
  Term rhs;
};

// What one operator costs; anything the table does not list, such as a leaf, costs 1.
int cost_of(const std::string& op, const Json& costs) {
  return costs.contains(op) ? static_cast<int>(costs[op].as_int()) : 1;
}

int term_cost(const Term& term, const Json& costs) {
  int cost = cost_of(term.op, costs);
  for (const Term& kid : term.kids) {
    cost += term_cost(kid, costs);
  }
  return cost;
}

// The number of operators and leaves in a term.
int term_size(const Term& term) {
  int size = 1;
  for (const Term& kid : term.kids) {
    size += term_size(kid);
  }
  return size;
}

// -- rewriting one term at a time ------------------------------------------------------

// Whether the pattern fits the term, binding the pattern's variables in `bound`.
bool match_term(const Term& pattern, const Term& term, std::map<std::string, Term>& bound) {
  if (is_variable(pattern)) {
    const auto known = bound.find(pattern.op);
    if (known != bound.end()) {
      return same(known->second, term);
    }
    bound[pattern.op] = term;
    return true;
  }
  if (pattern.op != term.op || pattern.kids.size() != term.kids.size()) {
    return false;
  }
  for (std::size_t k = 0; k < pattern.kids.size(); k++) {
    if (!match_term(pattern.kids[k], term.kids[k], bound)) {
      return false;
    }
  }
  return true;
}

Term substitute(const Term& pattern, const std::map<std::string, Term>& bound) {
  if (is_variable(pattern)) {
    return bound.at(pattern.op);
  }
  Term term{pattern.op, {}};
  for (const Term& kid : pattern.kids) {
    term.kids.push_back(substitute(kid, bound));
  }
  return term;
}

// Apply the rule at the first place it fits, looking at a term before its arguments.
std::optional<Term> rewrite_first(const Term& term, const Rule& rule) {
  std::map<std::string, Term> bound;
  if (match_term(rule.lhs, term, bound)) {
    return substitute(rule.rhs, bound);
  }
  for (std::size_t k = 0; k < term.kids.size(); k++) {
    const std::optional<Term> changed = rewrite_first(term.kids[k], rule);
    if (changed) {
      Term out = term;
      out.kids[k] = *changed;
      return out;
    }
  }
  return std::nullopt;
}

// Rewrite destructively: at each step apply the first rule in the list that fits anywhere, and forget
// the term it replaced. Stops when no rule fits or after `max_steps` steps.
Term greedy(Term term, const std::vector<Rule>& rules, int max_steps, Tracer& t) {
  TracedText strip = t.text("rewriting", without_spaces(show(term)));
  for (int step = 1; step <= max_steps; step++) {
    std::optional<Term> changed;
    for (const Rule& rule : rules) {
      changed = rewrite_first(term, rule);
      if (changed) {
        t.set("greedy step", std::to_string(step) + ": " + rule.name);
        break;
      }
    }
    if (!changed) {
      t.note("No rule fits " + show(term) + ": rewriting one step at a time ends here");
      return term;
    }
    strip.splice(0, strip.size(), without_spaces(show(*changed)));
    term = *changed;
  }
  t.note("Stopped after " + std::to_string(max_steps) + " steps with a rule still fitting");
  return term;
}

// -- the e-graph -----------------------------------------------------------------------

// The classes that the variables of a pattern stand for.
using Bindings = std::map<std::string, int>;

// E-nodes grouped into e-classes of equal terms.
//
// E-node i has an operator and argument classes. `parent_` is a union-find forest over the node
// numbers: a class is named by the smallest node in it, and find(i) gives the class of node i.
// `memo_` maps an operator with its argument classes to the node that already stands for it, so the
// same term is never stored twice (hash-consing).
class EGraph {
 public:
  EGraph(const Json& costs, int max_nodes, Tracer& t)
      : t_(t), costs_(costs), max_nodes_(max_nodes), table_(t.table("e-nodes", {}, {"class", "cost"})) {}

  int size() const { return static_cast<int>(op_.size()); }

  int find(int a) {
    while (parent_[a] != a) {
      parent_[a] = parent_[parent_[a]];
      a = parent_[a];
    }
    return a;
  }

  // The class of the term `op(args)`, adding a node for it unless one exists. Returns -1 when the
  // graph is full.
  int add(const std::string& op, const std::vector<int>& args) {
    const std::string key = key_of(op, args);
    const auto known = memo_.find(key);
    if (known != memo_.end()) {
      return find(known->second);
    }
    if (size() == max_nodes_) {
      full_ = true;
      return -1;
    }
    const int node = size();
    std::vector<int> classes;
    std::string label = op;
    for (int a : args) {
      classes.push_back(find(a));
      label = (classes.size() == 1 ? "" : label + " " + op + " ") + "e" + std::to_string(classes.back());
    }
    op_.push_back(op);
    args_.push_back(classes);
    parent_.push_back(node);
    alive_.push_back(true);
    shown_.push_back(node);
    memo_[key] = node;
    table_.add_row("e" + std::to_string(node) + ": " + label);
    table_.set(node, 0, node);
    return node;
  }

  int add_term(const Term& term) {
    std::vector<int> args;
    for (const Term& kid : term.kids) {
      args.push_back(add_term(kid));
    }
    return add(term.op, args);
  }

  // Declare two classes equal. Returns false if they already were.
  bool unite(int a, int b) {
    a = find(a);
    b = find(b);
    if (a == b) {
      return false;
    }
    parent_[std::max(a, b)] = std::min(a, b);
    for (int node = 0; node < size(); node++) {
      const int cls = find(node);
      if (shown_[node] != cls) {
        shown_[node] = cls;
        table_.set(node, 0, cls);
      }
    }
    return true;
  }

  // Restore the invariant after unions: two nodes with the same operator and equal argument classes
  // are the same term, so their classes are merged and the later node is retired.
  void rebuild() {
    bool changed = true;
    while (changed) {
      changed = false;
      std::map<std::string, int> memo;
      for (int node = 0; node < size(); node++) {
        if (!alive_[node]) {
          continue;
        }
        const std::string key = key_of(op_[node], args_[node]);
        const auto known = memo.find(key);
        if (known == memo.end()) {
          memo[key] = node;
          continue;
        }
        alive_[node] = false;
        table_.mark(node, 0, "rejected");
        if (unite(known->second, node)) {
          changed = true;
        }
      }
      memo_ = memo;
    }
  }

  // Every way the pattern fits some term of the class, as bindings of its variables to classes.
  std::vector<Bindings> match(const Term& pattern, int cls, const Bindings& bound) {
    cls = find(cls);
    if (is_variable(pattern)) {
      const auto known = bound.find(pattern.op);
      if (known != bound.end()) {
        return find(known->second) == cls ? std::vector<Bindings>{bound} : std::vector<Bindings>{};
      }
      Bindings extended = bound;
      extended[pattern.op] = cls;
      return {extended};
    }
    std::vector<Bindings> found;
    for (int node = 0; node < size(); node++) {
      if (!alive_[node] || find(node) != cls) {
        continue;
      }
      if (op_[node] != pattern.op || args_[node].size() != pattern.kids.size()) {
        continue;
      }
      std::vector<Bindings> partial{bound};
      for (std::size_t k = 0; k < pattern.kids.size(); k++) {
        std::vector<Bindings> extended;
        for (const Bindings& bindings : partial) {
          const std::vector<Bindings> more = match(pattern.kids[k], args_[node][k], bindings);
          extended.insert(extended.end(), more.begin(), more.end());
        }
        partial = extended;
      }
      found.insert(found.end(), partial.begin(), partial.end());
    }
    return found;
  }

  // Add the pattern with its variables filled in. Returns its class, or -1 if the graph is full.
  int instantiate(const Term& pattern, const Bindings& bound) {
    if (is_variable(pattern)) {
      return bound.at(pattern.op);
    }
    std::vector<int> args;
    for (const Term& kid : pattern.kids) {
      const int arg = instantiate(kid, bound);
      if (arg == -1) {
        return -1;
      }
      args.push_back(arg);
    }
    return add(pattern.op, args);
  }

  // Apply every rule everywhere it fits, adding the result beside what it matched instead of in its
  // place, until a round adds nothing. Returns false if a limit stopped it first.
  bool saturate(const std::vector<Rule>& rules, TracedGrid& rule_table, int max_iterations) {
    struct Match {
      int rule;
      int cls;
      Bindings bindings;
    };
    std::vector<int> merges(rules.size(), 0);
    std::vector<int> shown(rules.size(), -1);
    for (int iteration = 1; iteration <= max_iterations; iteration++) {
      t_.set("iteration", iteration);
      std::vector<Match> matches;
      for (int r = 0; r < static_cast<int>(rules.size()); r++) {
        int count = 0;
        for (int cls = 0; cls < size(); cls++) {
          if (find(cls) == cls) {
            for (const Bindings& bindings : match(rules[r].lhs, cls, {})) {
              matches.push_back({r, cls, bindings});
              count++;
            }
          }
        }
        if (count != shown[r]) {
          shown[r] = count;
          rule_table.set(r, 0, count);
        }
      }
      const int before = size();
      bool merged = false;
      for (const Match& found : matches) {  // all matches were found before anything is changed
        const int result = instantiate(rules[found.rule].rhs, found.bindings);
        if (result == -1) {
          break;
        }
        if (unite(found.cls, result)) {
          merged = true;
          merges[found.rule]++;
          rule_table.set(found.rule, 1, merges[found.rule]);
        }
      }
      rebuild();
      t_.set("e-nodes", size());
      if (full_) {
        return false;
      }
      if (size() == before && !merged) {
        return true;
      }
    }
    return false;
  }

  // The cheapest term of a class. The cost of a node is its operator's cost plus the cost of the
  // cheapest term of each argument class; repeat until no class gets cheaper.
  Term extract(int root) {
    std::vector<int> best(size(), kUnknown);  // by class: the cost of its cheapest term, and the node at its top
    std::vector<int> choice(size(), -1);
    std::vector<int> node_cost(size(), kUnknown);
    bool changed = true;
    while (changed) {
      changed = false;
      for (int node = 0; node < size(); node++) {
        if (!alive_[node]) {
          continue;
        }
        int cost = cost_of(op_[node], costs_);
        for (int arg : args_[node]) {
          cost = std::min(kUnknown, cost + best[find(arg)]);
        }
        node_cost[node] = cost;
        const int cls = find(node);
        if (cost < best[cls]) {
          best[cls] = cost;
          choice[cls] = node;
          changed = true;
        }
      }
    }
    for (int node = 0; node < size(); node++) {
      if (alive_[node] && node_cost[node] < kUnknown) {
        table_.set(node, 1, node_cost[node]);
      }
    }
    return build(find(root), choice);
  }

 private:
  std::string key_of(const std::string& op, const std::vector<int>& args) {
    std::string key = op + "(";
    for (std::size_t k = 0; k < args.size(); k++) {
      key += (k == 0 ? "" : ",") + std::to_string(find(args[k]));
    }
    return key + ")";
  }

  Term build(int cls, const std::vector<int>& choice) {
    const int node = choice[cls];
    table_.mark(node, 1, "path");
    Term term{op_[node], {}};
    for (int arg : args_[node]) {
      term.kids.push_back(build(find(arg), choice));
    }
    return term;
  }

  Tracer& t_;
  const Json& costs_;
  int max_nodes_;
  std::vector<std::string> op_;
  std::vector<std::vector<int>> args_;
  std::vector<int> parent_;
  std::vector<bool> alive_;  // false for a node that has become a copy of an earlier one
  std::vector<int> shown_;   // the class each row of the table shows
  std::map<std::string, int> memo_;
  bool full_ = false;
  TracedGrid table_;
};

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Copy of an earlier node");
  t.legend("path", "In the cheapest term");
  const Term expression = parse(input["expression"].as_string());
  std::vector<Rule> rules;
  std::vector<std::string> rule_labels;
  for (const Json& rule : input["rules"].as_array()) {
    rules.push_back({rule["name"].as_string(), parse(rule["lhs"].as_string()), parse(rule["rhs"].as_string())});
    rule_labels.push_back(rules.back().name + ": " + show(rules.back().lhs) + " => " + show(rules.back().rhs));
  }
  const Json& costs = input["costs"];
  const int max_nodes = static_cast<int>(input["max_nodes"].as_int());
  if (term_size(expression) > max_nodes) {
    throw std::invalid_argument("max_nodes is too small to hold the expression");
  }
  TracedGrid rule_table = t.table("rules", rule_labels, {"matches", "merges"});
  t.set("start cost", term_cost(expression, costs));
  const Term stuck = greedy(expression, rules, static_cast<int>(input["max_greedy_steps"].as_int()), t);
  t.set("greedy cost", term_cost(stuck, costs));

  EGraph graph(costs, max_nodes, t);
  const int root = graph.add_term(expression);
  const bool saturated = graph.saturate(rules, rule_table, static_cast<int>(input["max_iterations"].as_int()));
  if (saturated) {
    t.note("A whole round added nothing: the e-graph is saturated with " + std::to_string(graph.size()) +
           " e-nodes, and holds every form the rules can reach");
  } else {
    t.note("Stopped at the limit with " + std::to_string(graph.size()) +
           " e-nodes and rules still adding more: the answer is the best form found so far, not the best there is");
  }
  const Term best = graph.extract(root);
  t.set("best", show(best));
  t.set("best cost", term_cost(best, costs));
}

ALGOVIZ_TOPIC("developer-tools/e-graph", run)

}  // namespace
