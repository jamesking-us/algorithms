// Earley parsing: decide whether a context-free grammar derives a string, filling one chart column of dotted rules per position.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Capital letters are nonterminals; every other character is a terminal.
bool is_nonterminal(char symbol) { return symbol >= 'A' && symbol <= 'Z'; }

struct Rule {
  char head;
  std::string body;
};

// An item: a rule, how much of its body has been read, and the position where reading it began.
struct Item {
  int rule;
  int dot;
  int origin;
};

// A grammar given as rules (head, body), where the head is a capital letter and the body a
// non-empty string of symbols. The head of the first rule is the start symbol.
//
// An item is a rule with a dot in its body, saying how much of the body has been read, and an
// origin, the position where reading the rule began. Column k of the chart holds the items that
// are possible after reading the first k characters. The table has one row for each dotted rule
// and one column for each position; a cell lists the origins of the items it holds.
class Parser {
 public:
  Parser(std::vector<Rule> rules, TracedText& words, Tracer& t)
      : rules_(std::move(rules)), words_(words), t_(t), n_(words.size()),
        chart_(t.table("chart", dotted_labels(), positions())), agenda_(t.symbol_stack("agenda")),
        columns_(static_cast<std::size_t>(n_ + 1)),
        origins_(labels_.size(), std::vector<std::vector<int>>(static_cast<std::size_t>(n_ + 1))) {}

  bool parse() {
    char start = rules_[0].head;
    for (int r = 0; r < static_cast<int>(rules_.size()); r++) {
      if (rules_[r].head == start) add(r, 0, 0, 0, 0);
    }
    for (int k = 0; k <= n_; k++) {
      if (k > 0) {
        words_.pointer("k", k);
        for (const Item& item : columns_[k]) {  // the items the scans put here wait their turn
          agenda_.push(name(item.rule, item.dot, item.origin));
          pending_.push_back(item);
        }
      }
      while (!agenda_.empty()) {
        agenda_.pop();
        Item item = pending_.back();
        pending_.pop_back();
        int row = this->row(item.rule, item.dot);
        chart_.mark(row, k, "active");
        const std::string& body = rules_[item.rule].body;
        if (item.dot == static_cast<int>(body.size())) {
          complete(item.rule, item.origin, k);
        } else if (is_nonterminal(body[item.dot])) {
          predict(body[item.dot], k);
        } else if (k < n_) {
          scan(item.rule, item.dot, item.origin, k);
        }
        chart_.mark(row, k, "visited");
      }
      if (k < n_) {
        if (columns_[k + 1].empty()) {
          words_.mark(k, "rejected");
          t_.note("No item in column " + std::to_string(k) + " can read '" + std::string(1, words_.peek(k)) +
                  "': the input is rejected there");
          return false;
        }
        words_.mark(k, "done");
      }
    }
    return accept(start);
  }

 private:
  std::vector<std::string> dotted_labels() {
    for (const Rule& rule : rules_) {
      first_row_.push_back(static_cast<int>(labels_.size()));
      for (std::size_t dot = 0; dot <= rule.body.size(); dot++) {
        labels_.push_back(std::string(1, rule.head) + "→" + rule.body.substr(0, dot) + "·" + rule.body.substr(dot));
      }
    }
    return labels_;
  }

  std::vector<std::string> positions() const {
    std::vector<std::string> out;
    for (int k = 0; k <= n_; k++) out.push_back(std::to_string(k));
    return out;
  }

  int row(int rule, int dot) const { return first_row_[static_cast<std::size_t>(rule)] + dot; }

  std::string name(int rule, int dot, int origin) const {
    return "(" + labels_[static_cast<std::size_t>(row(rule, dot))] + ", " + std::to_string(origin) + ")";
  }

  // Put an item into a column of the chart, unless it is there already.
  void add(int rule, int dot, int origin, int column, int current) {
    int row = this->row(rule, dot);
    std::vector<int>& here = origins_[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)];
    if (std::find(here.begin(), here.end(), origin) != here.end()) return;
    here.push_back(origin);
    columns_[static_cast<std::size_t>(column)].push_back({rule, dot, origin});
    std::vector<int> sorted = here;
    std::sort(sorted.begin(), sorted.end());
    std::string shown;
    for (int o : sorted) shown += (shown.empty() ? "" : ",") + std::to_string(o);
    chart_.set_text(row, column, shown);
    if (column == current) {
      agenda_.push(name(rule, dot, origin));
      pending_.push_back({rule, dot, origin});
    }
  }

  // The dot is before a nonterminal: every rule for it may begin here.
  void predict(char symbol, int k) {
    for (int r = 0; r < static_cast<int>(rules_.size()); r++) {
      if (rules_[r].head == symbol) add(r, 0, k, k, k);
    }
  }

  // The dot is before a terminal: if the next character is that terminal, step over it into the next column.
  void scan(int rule, int dot, int origin, int k) {
    if (words_.get(k) == rules_[rule].body[dot]) add(rule, dot + 1, origin, k + 1, k);
  }

  // A rule was read in full from `origin` to k: every item at `origin` waiting for its head steps over it.
  void complete(int rule, int origin, int k) {
    char head = rules_[rule].head;
    std::vector<Item> waiting = columns_[static_cast<std::size_t>(origin)];
    for (const Item& item : waiting) {
      const std::string& body = rules_[item.rule].body;
      if (item.dot < static_cast<int>(body.size()) && body[item.dot] == head) {
        chart_.get(row(item.rule, item.dot), origin);
        add(item.rule, item.dot + 1, item.origin, k, k);
      }
    }
  }

  // Accepted if the last column holds a rule for the start symbol read in full from position 0.
  bool accept(char start) {
    bool accepted = false;
    for (int r = 0; r < static_cast<int>(rules_.size()); r++) {
      int row = this->row(r, static_cast<int>(rules_[r].body.size()));
      const std::vector<int>& last = origins_[static_cast<std::size_t>(row)][static_cast<std::size_t>(n_)];
      if (rules_[r].head == start && std::find(last.begin(), last.end(), 0) != last.end()) {
        chart_.mark(row, n_, "path");
        accepted = true;
      }
    }
    std::string symbol(1, start);
    if (accepted) {
      t_.note("Column " + std::to_string(n_) + " holds a rule for " + symbol +
              " read in full from position 0: the input is accepted");
    } else {
      t_.note("Column " + std::to_string(n_) + " holds no rule for " + symbol +
              " read in full from position 0: the input is rejected");
    }
    return accepted;
  }

  std::vector<Rule> rules_;
  TracedText& words_;
  Tracer& t_;
  int n_;
  std::vector<int> first_row_;  // the row of each rule with the dot at the start
  std::vector<std::string> labels_;
  TracedGrid chart_;
  TracedSymbolStack agenda_;
  std::vector<Item> pending_;  // the agenda's items
  std::vector<std::vector<Item>> columns_;  // items in the order added
  std::vector<std::vector<std::vector<int>>> origins_;  // by row, then column
};

void run(const Json& input, Tracer& t) {
  t.legend("active", "Being processed");
  t.legend("visited", "Processed");
  t.legend("path", "Accepting item");
  std::vector<Rule> rules;
  for (const Json& rule : input["rules"].as_array()) {
    rules.push_back({rule[0].as_string()[0], rule[1].as_string()});
  }
  TracedText words = t.text("input", input["input"].as_string());
  Parser parser(rules, words, t);
  bool accepted = parser.parse();
  t.set("accepted", accepted ? "yes" : "no");
}

ALGOVIZ_TOPIC("strings/earley-parser", run)

}  // namespace
