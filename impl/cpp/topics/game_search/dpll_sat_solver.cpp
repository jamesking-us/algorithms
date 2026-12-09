// DPLL: decide whether a formula in conjunctive normal form can be made true, by guessing and propagating.
#include <cstdlib>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Clause = std::vector<int>;

std::string literal_text(int literal) {
  return literal > 0 ? "x" + std::to_string(literal) : "¬x" + std::to_string(-literal);
}

std::string clause_text(const Clause& clause) {
  std::string text;
  for (std::size_t i = 0; i < clause.size(); i++) {
    if (i > 0) {
      text += " ∨ ";
    }
    text += literal_text(clause[i]);
  }
  return text;
}

std::vector<std::string> variable_names(int variables) {
  std::vector<std::string> names;
  for (int v = 1; v <= variables; v++) {
    names.push_back("x" + std::to_string(v));
  }
  return names;
}

// The table of clauses: a row for every clause and a column for every variable, holding +1 or -1
// where the variable occurs.
Json clause_table(int variables, const std::vector<Clause>& clauses) {
  Json::Array rows;
  std::vector<std::string> labels;
  for (const Clause& clause : clauses) {
    Json::Array row(static_cast<std::size_t>(variables));
    for (int literal : clause) {
      row[static_cast<std::size_t>(std::abs(literal) - 1)] = Json(literal > 0 ? 1 : -1);
    }
    rows.emplace_back(std::move(row));
    labels.push_back(clause_text(clause));
  }
  return Json(Json::Object{{"values", Json(std::move(rows))},
                           {"row_labels", Json(labels)},
                           {"col_labels", Json(variable_names(variables))}});
}

// A formula over variables x1..xn: every clause must have at least one true literal.
// A literal is a variable number, negative for "not".
class Dpll {
 public:
  Dpll(int variables, const std::vector<Clause>& clauses, Tracer& t)
      : variables_(variables),
        clauses_(clauses),
        t_(t),
        occurs_(static_cast<std::size_t>(variables) + 1),
        table_(t.grid("clauses", clause_table(variables, clauses))),
        assignment_(t.table("assignment", {"value"}, variable_names(variables))),
        trail_(t.stack("trail")),
        value(static_cast<std::size_t>(variables) + 1, 0) {
    for (std::size_t c = 0; c < clauses.size(); c++) {
      for (int literal : clauses[c]) {
        occurs_[static_cast<std::size_t>(std::abs(literal))].push_back(static_cast<int>(c));
      }
    }
  }

  // Propagate, then guess a variable both ways in turn, backtracking from conflicts.
  bool solve() {
    if (!propagate()) {
      return false;
    }
    int undecided = 0;
    for (int c = 0; c < clause_count(); c++) {
      if (!satisfied(c)) {
        undecided = std::abs(open_literals(c)[0]);  // a variable of the first open clause
        break;
      }
    }
    if (undecided == 0) {
      return true;  // every clause is satisfied
    }
    for (int literal : {undecided, -undecided}) {
      int depth = trail_.size();
      decisions++;
      t_.set("decisions", decisions);
      t_.note("Guess x" + std::to_string(undecided) + " = " + (literal > 0 ? "true" : "false"));
      assign(literal, true);
      if (solve()) {
        return true;
      }
      undo(depth);
    }
    return false;
  }

 private:
  int variables_;
  const std::vector<Clause>& clauses_;
  Tracer& t_;
  std::vector<std::vector<int>> occurs_;  // the clauses each variable is in
  TracedGrid table_;
  TracedGrid assignment_;
  TracedStack trail_;

 public:
  std::vector<int> value;  // +1 true, -1 false, 0 not yet decided
  int decisions = 0;
  int conflicts = 0;

 private:
  int clause_count() const { return static_cast<int>(clauses_.size()); }

  const Clause& clause(int c) const { return clauses_[static_cast<std::size_t>(c)]; }

  // +1 if the literal is true, -1 if it is false, 0 if its variable is undecided.
  int literal_value(int literal) const {
    int v = value[static_cast<std::size_t>(std::abs(literal))];
    return literal > 0 ? v : -v;
  }

  // Make a literal true: a guess, or forced by the clauses.
  void assign(int literal, bool decision) {
    int v = std::abs(literal);
    value[static_cast<std::size_t>(v)] = literal > 0 ? 1 : -1;
    trail_.push(literal);
    assignment_.set(0, v - 1, literal > 0 ? 1 : 0);
    assignment_.mark(0, v - 1, decision ? "pivot" : "path");
    for (int c : occurs_[static_cast<std::size_t>(v)]) {
      table_.mark(c, v - 1, literal_value(sign_in(c, v)) > 0 ? "done" : "rejected");
    }
  }

  // The literal of variable v in clause c.
  int sign_in(int c, int v) const {
    for (int literal : clause(c)) {
      if (std::abs(literal) == v) {
        return literal;
      }
    }
    return 0;
  }

  // Take back every assignment made since the trail was `depth` long.
  void undo(int depth) {
    while (trail_.size() > depth) {
      int v = std::abs(trail_.pop());
      value[static_cast<std::size_t>(v)] = 0;
      assignment_.clear(0, v - 1);
      assignment_.mark(0, v - 1, "idle");
      for (int c : occurs_[static_cast<std::size_t>(v)]) {
        table_.mark(c, v - 1, "idle");
      }
    }
  }

  bool satisfied(int c) const {
    for (int literal : clause(c)) {
      if (literal_value(literal) > 0) {
        return true;
      }
    }
    return false;
  }

  // The literals of a clause whose variables are undecided.
  std::vector<int> open_literals(int c) const {
    std::vector<int> left;
    for (int literal : clause(c)) {
      if (literal_value(literal) == 0) {
        left.push_back(literal);
      }
    }
    return left;
  }

  // Make every forced assignment. Returns false if some clause can no longer be satisfied.
  bool propagate() {
    while (true) {
      bool forced = false;
      for (int c = 0; c < clause_count(); c++) {
        if (satisfied(c)) {
          continue;
        }
        std::vector<int> left = open_literals(c);
        if (left.empty()) {
          conflicts++;
          t_.set("conflicts", conflicts);
          t_.note("Every literal of " + clause_text(clause(c)) + " is false: a conflict");
          return false;
        }
        if (left.size() == 1) {
          // A unit clause: its last literal must be true.
          table_.mark(c, std::abs(left[0]) - 1, "active");
          t_.note("Only " + literal_text(left[0]) + " is left in " + clause_text(clause(c)) + ": it must be true");
          assign(left[0], false);
          forced = true;
          break;
        }
      }
      if (forced) {
        continue;
      }
      // A pure literal: a variable that occurs with only one sign in the clauses still open.
      for (int v = 1; v <= variables_; v++) {
        if (value[static_cast<std::size_t>(v)] != 0) {
          continue;
        }
        int signs = 0;  // bit 1: occurs positive, bit 2: occurs negative
        for (int c : occurs_[static_cast<std::size_t>(v)]) {
          if (!satisfied(c)) {
            signs |= sign_in(c, v) > 0 ? 1 : 2;
          }
        }
        if (signs == 1 || signs == 2) {
          int literal = signs == 1 ? v : -v;
          t_.note("x" + std::to_string(v) + " occurs only as " + literal_text(literal) +
                  " in the open clauses: make it true");
          assign(literal, false);
          forced = true;
          break;
        }
      }
      if (!forced) {
        return true;
      }
    }
  }
};

std::string tally(int decisions, int conflicts) {
  std::string guesses = decisions == 1 ? "1 guess" : std::to_string(decisions) + " guesses";
  std::string clashes = conflicts == 1 ? "1 conflict" : std::to_string(conflicts) + " conflicts";
  return guesses + ", " + clashes;
}

// A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or nothing if there is none.
std::vector<int> satisfiable(int variables, const std::vector<Clause>& clauses, Tracer& t) {
  t.legend("pivot", "Guess");
  t.legend("path", "Forced");
  t.legend("done", "True");
  t.legend("rejected", "False");
  Dpll dpll(variables, clauses, t);
  if (!dpll.solve()) {
    t.note("Unsatisfiable: every guess ends in a conflict (" + tally(dpll.decisions, dpll.conflicts) + ")");
    return {};
  }
  t.note("Satisfiable: every clause has a true literal (" + tally(dpll.decisions, dpll.conflicts) + ")");
  return std::vector<int>(dpll.value.begin() + 1, dpll.value.end());
}

void run(const Json& input, Tracer& t) {
  std::vector<Clause> clauses;
  for (const Json& clause : input["clauses"].as_array()) {
    Clause literals;
    for (const Json& literal : clause.as_array()) {
      literals.push_back(static_cast<int>(literal.as_int()));
    }
    clauses.push_back(literals);
  }
  satisfiable(static_cast<int>(input["variables"].as_int()), clauses, t);
}

ALGOVIZ_TOPIC("game-search/dpll-sat-solver", run)

}  // namespace
