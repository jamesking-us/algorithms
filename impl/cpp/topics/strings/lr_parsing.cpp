// LR parsing: build the SLR(1) table of a grammar from its LR(0) item sets, then parse by shifting
// tokens onto a stack and reducing the top of the stack by a rule whenever the table says so.
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Capital letters are nonterminals; every other character is a terminal.
bool is_nonterminal(char symbol) { return symbol >= 'A' && symbol <= 'Z'; }

// head -> body. A symbol is one character; only the start rule's head, such as E', has two.
struct Rule {
  std::string head;
  std::string body;
};

// A rule with a mark in its body that says how much of it has been read: (rule, dot).
using Item = std::pair<int, int>;

// Two actions wanted by one cell of the table.
struct Conflict {
  int state;
  char terminal;
  std::string first;
  std::string second;
};

// The SLR(1) parsing table of a grammar.
//
// The grammar is given as rules with a non-empty body; the head of the first is the start symbol S.
// Rule 0, S' -> S, is added in front. A state is a set of items.
//
// action[state][terminal] is "s7" (shift and go to state 7), "r3" (reduce by rule 3), "acc" or ""
// (error); go_to[state][nonterminal] is a state or -1. A cell that would need two different actions is
// a conflict.
class Table {
 public:
  Table(const std::vector<Rule>& grammar, Tracer& t) : t_(t) {
    rules.push_back({grammar[0].head + "'", grammar[0].head});
    for (const Rule& rule : grammar) {
      if (rule.head.size() != 1 || !is_nonterminal(rule.head[0])) {
        throw std::invalid_argument("the head of a rule must be one capital letter");
      }
      if (rule.body.empty() || rule.body.find('$') != std::string::npos) {
        throw std::invalid_argument(
            "the body of a rule must not be empty or contain $, which marks the end of the input");
      }
      if (nonterminals.find(rule.head) == std::string::npos) {
        nonterminals += rule.head;
      }
      rules.push_back(rule);
    }
    for (const Rule& rule : grammar) {
      for (char symbol : rule.body) {
        if (!is_nonterminal(symbol) && terminals.find(symbol) == std::string::npos) {
          terminals += symbol;
        }
        if (is_nonterminal(symbol) && nonterminals.find(symbol) == std::string::npos) {
          throw std::invalid_argument(std::string(1, symbol) + " has no rule");
        }
      }
    }
    terminals += '$';  // the end of the input
    build_states();
    follow_ = follow_sets();
  }

  std::string rule_text(int rule) const { return rules[rule].head + " → " + rules[rule].body; }

  // Write the table. A move over a terminal is a shift, a move over a nonterminal a goto, and an item
  // with the dot at its end a reduction on every terminal that can follow its head. Returns the number
  // of conflicts.
  int fill() {
    std::vector<std::string> rows;
    for (std::size_t k = 0; k < states_.size(); k++) {
      std::string items;
      for (const Item& item : kernels_[k]) {
        items += (items.empty() ? "" : "  ") + item_text(item);
      }
      rows.push_back(std::to_string(k) + ": " + items);
    }
    std::vector<std::string> columns;
    for (char symbol : terminals + nonterminals) {
      columns.push_back(std::string(1, symbol));
    }
    grid_ = t_.table("table", rows, columns);
    const int width = static_cast<int>(terminals.size());
    for (int k = 0; k < static_cast<int>(states_.size()); k++) {
      action.emplace_back(terminals.size(), "");
      go_to.emplace_back(nonterminals.size(), -1);
      for (const auto& [symbol, target] : moves_[k]) {
        if (is_nonterminal(symbol)) {
          const int column = static_cast<int>(nonterminals.find(symbol));
          go_to[k][column] = target;
          grid_->set(k, width + column, target);
        } else {
          put(k, static_cast<int>(terminals.find(symbol)), "s" + std::to_string(target));
        }
      }
      for (const auto& [rule, dot] : states_[k]) {
        if (dot < static_cast<int>(rules[rule].body.size())) {
          continue;
        }
        if (rule == 0) {
          put(k, width - 1, "acc");
          continue;
        }
        const std::size_t a = nonterminals.find(rules[rule].head);
        for (int x = 0; x < width; x++) {
          if (follow_[a][x]) {
            put(k, x, "r" + std::to_string(rule));
          }
        }
      }
    }
    return static_cast<int>(conflicts.size());
  }

  // Record that the parser looks at a cell of the table.
  void look(int state, int column) { grid_->get(state, column); }

  std::vector<Rule> rules;
  std::string terminals;
  std::string nonterminals;
  std::vector<std::vector<std::string>> action;
  std::vector<std::vector<int>> go_to;
  std::vector<Conflict> conflicts;

 private:
  std::string item_text(const Item& item) const {
    const Rule& rule = rules[item.first];
    return rule.head + "→" + rule.body.substr(0, item.second) + "·" + rule.body.substr(item.second);
  }

  // A dot before a nonterminal means one of its rules may start here: add each with the dot in front.
  std::vector<Item> closure(const std::vector<Item>& kernel) const {
    std::vector<Item> items = kernel;
    for (std::size_t k = 0; k < items.size(); k++) {
      const std::string& body = rules[items[k].first].body;
      const int dot = items[k].second;
      if (dot < static_cast<int>(body.size()) && is_nonterminal(body[dot])) {
        for (int r = 1; r < static_cast<int>(rules.size()); r++) {
          if (rules[r].head[0] == body[dot] && std::find(items.begin(), items.end(), Item{r, 0}) == items.end()) {
            items.emplace_back(r, 0);
          }
        }
      }
    }
    return items;
  }

  // The symbol after the dot of an item, or 0 if the dot is at the end.
  char next_symbol(const Item& item) const {
    const std::string& body = rules[item.first].body;
    return item.second < static_cast<int>(body.size()) ? body[item.second] : '\0';
  }

  // The LR(0) automaton: from each state, moving the dot over a symbol leads to another state.
  void build_states() {
    kernels_.push_back({Item{0, 0}});
    states_.push_back(closure(kernels_[0]));
    for (std::size_t k = 0; k < states_.size(); k++) {
      const std::vector<Item> items = states_[k];
      std::string symbols;
      for (const Item& item : items) {
        const char symbol = next_symbol(item);
        if (symbol != '\0' && symbols.find(symbol) == std::string::npos) {
          symbols += symbol;
        }
      }
      std::vector<std::pair<char, int>> moves;
      for (char symbol : symbols) {
        std::vector<Item> kernel;
        for (const Item& item : items) {
          if (next_symbol(item) == symbol) {
            kernel.emplace_back(item.first, item.second + 1);
          }
        }
        std::sort(kernel.begin(), kernel.end());
        auto known = std::find(kernels_.begin(), kernels_.end(), kernel);
        if (known == kernels_.end()) {
          kernels_.push_back(kernel);
          states_.push_back(closure(kernel));
          known = kernels_.end() - 1;
        }
        moves.emplace_back(symbol, static_cast<int>(known - kernels_.begin()));
      }
      moves_.push_back(moves);
    }
  }

  // follow[A][a]: terminal a can come directly after nonterminal A in some sentence.
  //
  // No rule has an empty body, so what a symbol can start with is simple: a terminal starts with
  // itself, a nonterminal with whatever the first symbol of one of its rules starts with.
  std::vector<std::vector<bool>> follow_sets() const {
    const std::size_t count = nonterminals.size();
    const std::size_t width = terminals.size();
    std::vector<std::vector<bool>> first(count, std::vector<bool>(width, false));
    bool changed = true;
    while (changed) {
      changed = false;
      for (std::size_t r = 1; r < rules.size(); r++) {
        const std::size_t a = nonterminals.find(rules[r].head);
        const char start = rules[r].body[0];
        for (std::size_t x = 0; x < width; x++) {
          const bool starts = is_nonterminal(start) ? first[nonterminals.find(start)][x] : start == terminals[x];
          if (starts && !first[a][x]) {
            first[a][x] = true;
            changed = true;
          }
        }
      }
    }
    std::vector<std::vector<bool>> follow(count, std::vector<bool>(width, false));
    follow[0][width - 1] = true;  // the end of the input can follow the start symbol
    changed = true;
    while (changed) {
      changed = false;
      for (std::size_t r = 1; r < rules.size(); r++) {
        const std::string& body = rules[r].body;
        const std::size_t a = nonterminals.find(rules[r].head);
        for (std::size_t k = 0; k < body.size(); k++) {
          if (!is_nonterminal(body[k])) {
            continue;
          }
          const std::size_t b = nonterminals.find(body[k]);
          for (std::size_t x = 0; x < width; x++) {
            bool after;
            if (k + 1 == body.size()) {
              after = follow[a][x];
            } else if (is_nonterminal(body[k + 1])) {
              after = first[nonterminals.find(body[k + 1])][x];
            } else {
              after = body[k + 1] == terminals[x];
            }
            if (after && !follow[b][x]) {
              follow[b][x] = true;
              changed = true;
            }
          }
        }
      }
    }
    return follow;
  }

  // Enter an action. A cell that already holds another one is a conflict; the first stays.
  void put(int state, int column, const std::string& wanted) {
    const std::string existing = action[state][column];
    if (existing.empty()) {
      action[state][column] = wanted;
      grid_->set_text(state, column, wanted);
      return;
    }
    conflicts.push_back({state, terminals[column], existing, wanted});
    grid_->set_text(state, column, existing.substr(0, 1) + "/" + wanted.substr(0, 1));
    grid_->mark(state, column, "target");
    std::string both;
    if (existing == "acc") {
      both = "accept";
    } else if (existing[0] == 's') {
      both = "shift";
    } else {
      both = "reduce by " + rule_text(std::stoi(existing.substr(1)));
    }
    t_.note("Conflict in state " + std::to_string(state) + " on " + std::string(1, terminals[column]) + ": " +
            both + ", or reduce by " + rule_text(std::stoi(wanted.substr(1))) +
            "? One lookahead token cannot decide");
  }

  Tracer& t_;
  std::vector<std::vector<Item>> states_;
  std::vector<std::vector<Item>> kernels_;
  std::vector<std::vector<std::pair<char, int>>> moves_;  // from each state: (symbol, state it leads to)
  std::vector<std::vector<bool>> follow_;
  std::optional<TracedGrid> grid_;
};

// A node of the parse tree: a symbol and, for a nonterminal, the nodes of the rule's body.
struct Tree {
  std::string symbol;
  std::vector<Tree> kids;
  TracedNode* view;
};

// A shift-reduce parser driven by a table without conflicts.
class Parser {
 public:
  Parser(Table& table, TracedText& words, Tracer& t) : table_(table), words_(words), t_(t) {}

  // The state on top of the stack and the next token select an action, until the table says accept
  // or has no entry. Returns whether the input is a sentence of the grammar.
  bool parse() {
    TracedStack states = t_.stack("states");
    TracedSymbolStack symbols = t_.symbol_stack("symbols");
    TracedNodes nodes = t_.nodes("parse tree", "tree");
    std::vector<Tree> forest;  // the tree of each symbol on the stack
    const int width = static_cast<int>(table_.terminals.size());
    states.push(0);
    int position = 0;
    while (true) {
      words_.pointer("next", position);
      const char token = words_.peek(position);
      const int state = states.top();
      const std::size_t found = table_.terminals.find(token);
      const int column = found == std::string::npos ? -1 : static_cast<int>(found);
      std::string action;
      if (column != -1) {
        table_.look(state, column);
        action = table_.action[state][column];
      }
      if (action == "acc") {
        root = forest.back();
        root->view->mark("done");
        t_.note("The whole input has been reduced to the start symbol: accepted");
        return true;
      }
      if (action.empty()) {
        error_at = position;
        words_.mark(position, "target");
        std::string expected;
        for (int x = 0; x < width; x++) {
          if (!table_.action[state][x].empty()) {
            expected += (expected.empty() ? "" : " or ") + std::string(1, table_.terminals[x]);
          }
        }
        const std::string seen =
            position == words_.size() - 1 ? "the end of the input" : "'" + std::string(1, token) + "'";
        t_.note("Syntax error at position " + std::to_string(position + 1) + ": found " + seen + ", expected " +
                expected);
        return false;
      }
      if (action[0] == 's') {
        const std::string symbol(1, token);
        symbols.push(symbol);
        states.push(std::stoi(action.substr(1)));
        forest.push_back({symbol, {}, nodes.create(0, symbol)});
        words_.mark(position, "done");
        position++;
        continue;
      }
      const int rule = std::stoi(action.substr(1));
      const std::string& head = table_.rules[rule].head;
      const std::size_t length = table_.rules[rule].body.size();
      t_.set("reduce", table_.rule_text(rule));
      const std::vector<Tree> kids(forest.end() - static_cast<std::ptrdiff_t>(length), forest.end());
      for (std::size_t k = 0; k < length; k++) {
        symbols.pop();
        states.pop();
        forest.pop_back();
      }
      Tree parent{head, kids, nodes.create(0, head)};
      for (std::size_t k = 0; k < length; k++) {
        parent.view->set_child(std::to_string(k), kids[k].view);
      }
      const int exposed = states.top();
      const int goto_column = static_cast<int>(table_.nonterminals.find(head));
      table_.look(exposed, width + goto_column);
      symbols.push(head);
      states.push(table_.go_to[exposed][goto_column]);
      forest.push_back(parent);
    }
  }

  int error_at = -1;
  std::optional<Tree> root;

 private:
  Table& table_;
  TracedText& words_;  // the input with the end marker $ after it
  Tracer& t_;
};

void run(const Json& input, Tracer& t) {
  t.legend("target", "Conflict or syntax error");
  t.legend("done", "Read");
  std::vector<Rule> rules;
  for (const Json& rule : input["rules"].as_array()) {
    rules.push_back({rule[0].as_string(), rule[1].as_string()});
  }
  if (rules.empty()) {
    throw std::invalid_argument("a grammar needs at least one rule");
  }
  const std::string& sentence = input["input"].as_string();
  if (sentence.find('$') != std::string::npos) {
    throw std::invalid_argument("$ marks the end of the input and cannot be part of it");
  }
  TracedText words = t.text("input", sentence + "$");
  Table table(rules, t);
  for (int rule = 1; rule < static_cast<int>(table.rules.size()); rule++) {
    t.set("rule " + std::to_string(rule), table.rule_text(rule));
  }
  const int conflicts = table.fill();
  if (conflicts > 0) {
    t.note(std::to_string(conflicts) + " conflict" + (conflicts == 1 ? "" : "s") +
           ": a cell of the table would need two actions, so the grammar is not SLR(1) and no parser can be "
           "built from it");
    t.set("accepted", "no parser");
    return;
  }
  Parser parser(table, words, t);
  const bool accepted = parser.parse();
  t.set("accepted", accepted ? "yes" : "no");
}

ALGOVIZ_TOPIC("strings/lr-parsing", run)

}  // namespace
