// Datalog evaluation: derive everything that follows from facts and rules, bottom-up. Naive evaluation
// applies every rule to all facts each round; semi-naive evaluation only joins with the facts that are new.
#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// relation(term, ...). A term is the number of a constant, or -1 - v for variable number v.
struct Atom {
  int relation;
  std::vector<int> terms;
};

// head :- body. Every variable of the head also appears in the body.
struct Rule {
  Atom head;
  std::vector<Atom> body;
  int variables;
};

using Fact = std::vector<int>;

bool contains(const std::vector<Fact>& facts, const Fact& fact) {
  return std::find(facts.begin(), facts.end(), fact) != facts.end();
}

// relation(term, ...) as text.
std::string text(const Json& source) {
  std::string terms;
  for (std::size_t k = 1; k < source.size(); k++) {
    terms += (k == 1 ? "" : ", ") + source[k].as_string();
  }
  return source[0].as_string() + "(" + terms + ")";
}

// Facts and rules about the functions of a call graph.
//
// Constants are the nodes of the graph and an edge u -> v is the fact edge_relation(u, v). facts_[r]
// lists the tuples of relation r in the order they were added; a relation is derived if it is the
// head of some rule. Derived relations with two columns are shown as tables, those with one column
// as marks on the nodes.
class Engine {
 public:
  Engine(TracedGraph& graph, const Json& input, Tracer& t)
      : graph_(graph), t_(t), n_(graph.size()), firings(read(input)) {}

  // Apply the rules round after round until a round derives nothing new. Returns the number of rule
  // firings.
  //
  // Naive: every body atom ranges over all facts known at the start of the round. Semi-naive: a rule
  // is run once for each body atom, with that atom restricted to the facts derived in the round
  // before, the atoms before it over all facts and the atoms after it over the older facts only, so
  // that no combination of facts is ever joined twice.
  int evaluate(bool semi_naive, int column) {
    facts_ = base_;
    std::vector<int> old(relations_.size(), 0);  // facts numbered below old[r] were known before the last round
    int total = 0;
    int round = 0;
    while (true) {
      round++;
      t_.set("round", round);
      std::vector<int> known;
      for (const std::vector<Fact>& facts : facts_) {
        known.push_back(static_cast<int>(facts.size()));
      }
      std::vector<std::vector<Fact>> fresh(relations_.size());
      int count = 0;
      for (const Rule& rule : rules_) {
        const int atoms = static_cast<int>(rule.body.size());
        if (!semi_naive) {
          std::vector<std::pair<int, int>> ranges;
          for (const Atom& atom : rule.body) {
            ranges.emplace_back(0, known[atom.relation]);
          }
          for (const std::vector<int>& values : matches(rule, ranges)) {
            count++;
            fire(rule, values, round, fresh, column > 0);
          }
          continue;
        }
        for (int fresh_atom = 0; fresh_atom < atoms; fresh_atom++) {
          std::vector<std::pair<int, int>> ranges;
          for (int k = 0; k < atoms; k++) {
            const int r = rule.body[k].relation;
            if (k < fresh_atom) {
              ranges.emplace_back(0, known[r]);
            } else if (k == fresh_atom) {
              ranges.emplace_back(old[r], known[r]);
            } else {
              ranges.emplace_back(0, old[r]);
            }
          }
          for (const std::vector<int>& values : matches(rule, ranges)) {
            count++;
            fire(rule, values, round, fresh, column > 0);
          }
        }
      }
      record(round, column, count);
      total += count;
      int added = 0;
      for (std::size_t r = 0; r < relations_.size(); r++) {
        old[r] = known[r];
        facts_[r].insert(facts_[r].end(), fresh[r].begin(), fresh[r].end());
        added += static_cast<int>(fresh[r].size());
      }
      if (added == 0) {
        break;
      }
    }
    t_.set("round", nullptr);
    return total;
  }

  // The facts that fit the query, as the values of its variables.
  std::vector<std::string> answer() {
    std::vector<std::string> answers;
    for (const Fact& fact : facts_[query_.relation]) {
      std::vector<int> values(query_names_.size(), -1);
      bool fits = true;
      for (std::size_t position = 0; position < fact.size(); position++) {
        const int term = query_.terms[position];
        if (term >= 0) {
          fits = fits && term == fact[position];
        } else if (values[-1 - term] == -1) {
          values[-1 - term] = fact[position];
        } else {
          fits = fits && values[-1 - term] == fact[position];
        }
      }
      if (!fits) {
        continue;
      }
      if (table_of_[query_.relation] != -1) {
        tables_[table_of_[query_.relation]].mark(fact[0], fact[1], "path");
      }
      if (!values.empty()) {
        graph_.mark_node(values[0], "path");
      }
      std::string names;
      for (std::size_t k = 0; k < values.size(); k++) {
        names += (k == 0 ? "" : " ") + graph_.label(values[k]);
      }
      answers.push_back(names);
    }
    return answers;
  }

  std::vector<std::string> rule_text;

 private:
  // Read the facts, the rules and the query, show the given facts about single functions, and make a
  // table for every derived relation between two functions and one for the counts of rule firings.
  TracedGrid read(const Json& input) {
    edge_relation_ = relation(input["edge_relation"].as_string(), 2);
    for (const Edge& edge : graph_.edges()) {
      if (!contains(base_[edge_relation_], {edge.u, edge.v})) {
        base_[edge_relation_].push_back({edge.u, edge.v});
      }
    }
    for (const Json& fact : input["facts"].as_array()) {
      const int r = relation(fact[0].as_string(), static_cast<int>(fact.size()) - 1);
      Fact constants;
      for (std::size_t k = 1; k < fact.size(); k++) {
        constants.push_back(constant(fact[k].as_string()));
      }
      if (!contains(base_[r], constants)) {  // a relation is a set: a fact given twice counts once
        base_[r].push_back(constants);
      }
    }
    for (const Json& spec : input["rules"].as_array()) {
      std::vector<std::string> names;
      std::vector<Atom> body;
      std::string parts;
      for (const Json& part : spec["body"].as_array()) {
        body.push_back(atom(part, names));
        parts += (parts.empty() ? "" : ", ") + text(part);
      }
      const std::size_t bound = names.size();
      const Atom head = atom(spec["head"], names);
      if (names.size() > bound) {
        throw std::invalid_argument("a variable of the head must appear in the body");
      }
      rules_.push_back({head, body, static_cast<int>(names.size())});
      rule_text.push_back(text(spec["head"]) + " :- " + parts);
    }
    query_ = atom(input["query"], query_names_);
    std::vector<bool> derived(relations_.size(), false);
    for (const Rule& rule : rules_) {
      derived[rule.head.relation] = true;
    }
    std::vector<std::string> labels;
    for (int u = 0; u < n_; u++) {
      labels.push_back(graph_.label(u));
    }
    table_of_.assign(relations_.size(), -1);
    for (std::size_t r = 0; r < relations_.size(); r++) {
      if (derived[r] && arity_[r] == 2) {
        table_of_[r] = static_cast<int>(tables_.size());
        tables_.push_back(t_.table(relations_[r], labels, labels));
      }
      if (!derived[r] && arity_[r] == 1) {
        for (const Fact& fact : base_[r]) {
          graph_.mark_node(fact[0], "target");
        }
      }
    }
    std::vector<std::string> methods;
    for (const Json& method : input["methods"].as_array()) {
      methods.push_back(method.as_string());
    }
    return t_.table("rule firings", {}, methods);
  }

  int relation(const std::string& name, int arity) {
    auto found = std::find(relations_.begin(), relations_.end(), name);
    if (found == relations_.end()) {
      relations_.push_back(name);
      arity_.push_back(arity);
      base_.emplace_back();
      found = relations_.end() - 1;
    }
    const int r = static_cast<int>(found - relations_.begin());
    if (arity_[r] != arity) {
      throw std::invalid_argument(name + " is used with " + std::to_string(arity) + " and with " +
                                  std::to_string(arity_[r]) + " terms");
    }
    return r;
  }

  int constant(const std::string& name) const {
    for (int u = 0; u < n_; u++) {
      if (graph_.label(u) == name) {
        return u;
      }
    }
    throw std::invalid_argument(name + " is not a function of the graph");
  }

  // An atom from ["reaches", "X", "wipe"]: a term that starts with a capital is a variable.
  Atom atom(const Json& source, std::vector<std::string>& names) {
    std::vector<int> terms;
    for (std::size_t k = 1; k < source.size(); k++) {
      const std::string& term = source[k].as_string();
      if (term[0] >= 'A' && term[0] <= 'Z') {
        if (std::find(names.begin(), names.end(), term) == names.end()) {
          names.push_back(term);
        }
        terms.push_back(-1 - static_cast<int>(std::find(names.begin(), names.end(), term) - names.begin()));
      } else {
        terms.push_back(constant(term));
      }
    }
    return {relation(source[0].as_string(), static_cast<int>(source.size()) - 1), terms};
  }

  // Every way to satisfy the body of a rule, as the values of its variables. Body atom k may only use
  // the facts of its relation numbered ranges[k].first up to ranges[k].second.
  std::vector<std::vector<int>> matches(const Rule& rule, const std::vector<std::pair<int, int>>& ranges) const {
    std::vector<std::vector<int>> partial{std::vector<int>(rule.variables, -1)};
    for (std::size_t k = 0; k < rule.body.size(); k++) {
      const Atom& atom = rule.body[k];
      std::vector<std::vector<int>> extended;
      for (const std::vector<int>& binding : partial) {
        for (int index = ranges[k].first; index < ranges[k].second; index++) {
          const Fact& fact = facts_[atom.relation][index];
          std::vector<int> values = binding;
          bool fits = true;
          for (std::size_t position = 0; position < fact.size() && fits; position++) {
            const int term = atom.terms[position];
            if (term >= 0) {
              fits = term == fact[position];
            } else if (values[-1 - term] == -1) {
              values[-1 - term] = fact[position];
            } else {
              fits = values[-1 - term] == fact[position];
            }
          }
          if (fits) {
            extended.push_back(values);
          }
        }
      }
      partial = extended;
    }
    return partial;
  }

  // The constants an atom stands for once its variables have values.
  static Fact ground(const Atom& atom, const std::vector<int>& values) {
    Fact fact;
    for (int term : atom.terms) {
      fact.push_back(term >= 0 ? term : values[-1 - term]);
    }
    return fact;
  }

  // One firing: the body is satisfied, so the head follows. It is new only if it is neither a known
  // fact nor already derived in this round.
  void fire(const Rule& rule, const std::vector<int>& values, int round, std::vector<std::vector<Fact>>& fresh,
            bool again) {
    for (const Atom& atom : rule.body) {
      if (atom.relation == edge_relation_) {
        const Fact edge = ground(atom, values);
        graph_.inspect(edge[0], edge[1]);
        break;
      }
    }
    const int r = rule.head.relation;
    const Fact fact = ground(rule.head, values);
    const int table = table_of_[r];
    if (contains(facts_[r], fact) || contains(fresh[r], fact)) {
      if (table != -1) {
        tables_[table].get(fact[0], fact[1]);  // derived before: this firing was wasted work
      }
      return;
    }
    fresh[r].push_back(fact);
    if (table != -1) {
      if (again) {
        tables_[table].mark(fact[0], fact[1], "done");
      } else {
        tables_[table].set(fact[0], fact[1], round);
      }
    } else if (arity_[r] == 1) {
      graph_.mark_node(fact[0], "frontier");
    }
  }

  // Write the number of firings of a round into the table of counts.
  void record(int round, int column, int count) {
    if (round > rounds_shown_) {
      firings.add_row("round " + std::to_string(round));
      rounds_shown_ = round;
    }
    firings.set(round - 1, column, count);
  }

  TracedGraph& graph_;
  Tracer& t_;
  int n_;
  std::vector<std::string> relations_;
  std::vector<int> arity_;
  std::vector<std::vector<Fact>> base_;  // the facts given, by relation
  int edge_relation_ = 0;
  std::vector<Rule> rules_;
  std::vector<std::string> query_names_;  // the variables of the query
  Atom query_{0, {}};
  std::vector<int> table_of_;  // the table that shows each relation, or -1
  std::vector<TracedGrid> tables_;
  std::vector<std::vector<Fact>> facts_;
  int rounds_shown_ = 0;

 public:
  TracedGrid firings;
};

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Derived fact about the function");
  t.legend("done", "Derived again by the second method");
  t.legend("path", "Answers the query");
  TracedGraph graph = t.graph("functions", input["functions"]);
  Engine engine(graph, input, t);
  for (const Json& fact : input["facts"].as_array()) {
    if (fact.size() == 2) {
      t.legend("target", fact[0].as_string() + " (given)");
      break;
    }
  }
  for (std::size_t k = 0; k < engine.rule_text.size(); k++) {
    t.set("rule " + std::to_string(k + 1), engine.rule_text[k]);
  }
  std::vector<std::string> methods;
  for (const Json& method : input["methods"].as_array()) {
    methods.push_back(method.as_string());
  }
  std::vector<int> totals;
  for (int column = 0; column < static_cast<int>(methods.size()); column++) {
    if (column > 0) {
      t.note("The same facts and rules again, this time " + methods[column] +
             ": a cell is marked when its fact is derived");
    }
    totals.push_back(engine.evaluate(methods[column] == "semi-naive", column));
  }
  const int row = engine.firings.add_row("total");
  for (int column = 0; column < static_cast<int>(totals.size()); column++) {
    engine.firings.set(row, column, totals[column]);
  }
  const std::vector<std::string> answers = engine.answer();
  const std::string query = text(input["query"]);
  if (answers.empty()) {
    t.note(query + " holds for nothing");
  } else if (answers[0].empty()) {
    t.note(query + " holds");
  } else {
    std::string names;
    for (const std::string& answer : answers) {
      names += (names.empty() ? "" : ", ") + answer;
    }
    t.note(query + " holds for " + names);
  }
  if (totals.size() == 2) {
    t.note("Both methods derive the same facts in the same rounds: " + methods[0] + " fired rules " +
           std::to_string(totals[0]) + " times, " + methods[1] + " " + std::to_string(totals[1]) + " times");
  }
}

ALGOVIZ_TOPIC("developer-tools/datalog-evaluation", run)

}  // namespace
