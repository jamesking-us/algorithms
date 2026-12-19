// Conflict-driven clause learning (CDCL): a SAT solver that guesses and propagates like DPLL, but after
// each conflict works out which earlier assignments caused it, records that as a new clause, and jumps
// straight back to the level where the new clause forces a value. With learning switched off it is plain
// chronological backtracking, for comparison.
#include <algorithm>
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
  if (clause.empty()) {
    return "the empty clause";
  }
  std::string text;
  for (std::size_t i = 0; i < clause.size(); i++) {
    if (i > 0) {
      text += " ∨ ";
    }
    text += literal_text(clause[i]);
  }
  return text;
}

bool contains(const Clause& clause, int literal) {
  return std::find(clause.begin(), clause.end(), literal) != clause.end();
}

// The resolvent of two clauses on a variable that one has plainly and the other negated:
// every other literal of both, each once, the first clause's literals first.
Clause resolve(const Clause& clause, const Clause& reason, int variable) {
  Clause result;
  for (int literal : clause) {
    if (std::abs(literal) != variable) {
      result.push_back(literal);
    }
  }
  for (int literal : reason) {
    if (std::abs(literal) != variable && !contains(result, literal)) {
      result.push_back(literal);
    }
  }
  return result;
}

std::vector<std::string> variable_names(int variables) {
  std::vector<std::string> names;
  for (int v = 1; v <= variables; v++) {
    names.push_back("x" + std::to_string(v));
  }
  return names;
}

// A formula over variables x1..xn: every clause must have at least one true literal.
//
// A literal is a variable number, negative for "not". The trail lists the literals made true, in order;
// each has a decision level (how many guesses were in force when it was made) and, unless it was a
// guess, a reason: the clause that forced it.
class Solver {
 public:
  Solver(int variables, const std::vector<Clause>& clauses, Tracer& t)
      : t_(t),
        table_(t.table("clauses", std::vector<std::string>{}, variable_names(variables))),
        shown_(t.symbol_stack("trail")),
        value(static_cast<std::size_t>(variables) + 1, 0),
        level_of_(static_cast<std::size_t>(variables) + 1, 0),
        reason_(static_cast<std::size_t>(variables) + 1, -1) {
    for (const Clause& clause : clauses) {
      add_clause(clause, "c" + std::to_string(clauses_.size() + 1));
    }
  }

  // Propagate, guess, and on every conflict either learn a clause and jump back, or backtrack.
  bool solve(bool learning) {
    t_.set("level", 0);
    while (true) {
      const int conflict = propagate();
      if (conflict == -1) {
        if (!decide()) {
          return true;
        }
        continue;
      }
      conflicts++;
      t_.set("conflicts", conflicts);
      const Clause failed = clause(conflict);
      for (int literal : failed) {
        table_.mark(conflict, std::abs(literal) - 1, "target");
      }
      t_.note("Conflict: every literal of " + names_[static_cast<std::size_t>(conflict)] + " is false");
      Clause learned;
      if (learning) {
        learned = analyse(conflict);
      }
      for (int literal : failed) {
        table_.mark(conflict, std::abs(literal) - 1, "visited");
      }
      if (!learning) {
        if (!backtrack()) {
          return false;
        }
      } else if (learned.empty()) {
        return false;
      } else {
        learn(learned);
      }
    }
  }

 private:
  Tracer& t_;
  std::vector<Clause> clauses_;
  std::vector<std::string> names_;  // c1, c2, ... for the formula's clauses and L1, L2, ... for learned ones
  TracedGrid table_;
  TracedSymbolStack shown_;

 public:
  std::vector<int> value;  // +1 true, -1 false, 0 not yet decided
  int decisions = 0;
  int conflicts = 0;

 private:
  std::vector<int> level_of_;
  std::vector<int> reason_;  // the clause that forced the variable, -1 for a guess
  std::vector<int> trail_;
  std::vector<int> level_start_;  // the length of the trail when each guess was made
  std::vector<bool> flipped_;  // without learning: whether a level's guess has been tried both ways
  int learned_ = 0;

  const Clause& clause(int c) const { return clauses_[static_cast<std::size_t>(c)]; }

  int clause_count() const { return static_cast<int>(clauses_.size()); }

  // Append a clause to the formula and to the table: +1 or -1 where a variable occurs.
  int add_clause(const Clause& clause, const std::string& name) {
    const int row = table_.add_row(name + ": " + clause_text(clause));
    for (int literal : clause) {
      table_.set(row, std::abs(literal) - 1, literal > 0 ? 1 : -1);
    }
    clauses_.push_back(clause);
    names_.push_back(name);
    return row;
  }

  int level() const { return static_cast<int>(level_start_.size()); }

  int level_of(int literal) const { return level_of_[static_cast<std::size_t>(std::abs(literal))]; }

  // +1 if the literal is true, -1 if it is false, 0 if its variable is undecided.
  int literal_value(int literal) const {
    const int v = value[static_cast<std::size_t>(std::abs(literal))];
    return literal > 0 ? v : -v;
  }

  // Make a literal true at the current level: a guess (reason -1), or forced by a clause.
  void assign(int literal, int reason) {
    const int v = std::abs(literal);
    value[static_cast<std::size_t>(v)] = literal > 0 ? 1 : -1;
    level_of_[static_cast<std::size_t>(v)] = level();
    reason_[static_cast<std::size_t>(v)] = reason;
    trail_.push_back(literal);
    const std::string why = reason == -1 ? "guess" : names_[static_cast<std::size_t>(reason)];
    shown_.push(literal_text(literal) + " @" + std::to_string(level()) + " " + why);
    for (int c = 0; c < clause_count(); c++) {
      if (contains(clause(c), literal)) {
        table_.mark(c, v - 1, "done");
      } else if (contains(clause(c), -literal)) {
        table_.mark(c, v - 1, "visited");
      }
    }
  }

  // Take back every assignment made since the trail was `length` long.
  void undo_to(int length) {
    while (static_cast<int>(trail_.size()) > length) {
      const int literal = trail_.back();
      trail_.pop_back();
      const int v = std::abs(literal);
      shown_.pop();
      value[static_cast<std::size_t>(v)] = 0;
      for (int c = 0; c < clause_count(); c++) {
        if (contains(clause(c), literal) || contains(clause(c), -literal)) {
          table_.mark(c, v - 1, "idle");
        }
      }
    }
  }

  // Drop every decision level above `level`.
  void jump_back(int target) {
    if (target < level()) {
      undo_to(level_start_[static_cast<std::size_t>(target)]);
      level_start_.resize(static_cast<std::size_t>(target));
      flipped_.resize(static_cast<std::size_t>(target));
    }
    t_.set("level", level());
  }

  bool satisfied(int c) const {
    for (int literal : clause(c)) {
      if (literal_value(literal) > 0) {
        return true;
      }
    }
    return false;
  }

  // Make every forced assignment. Returns the number of a clause with every literal false, or -1.
  int propagate() {
    bool changed = true;
    while (changed) {
      changed = false;
      for (int c = 0; c < clause_count(); c++) {
        if (satisfied(c)) {
          continue;
        }
        Clause left;
        for (int literal : clause(c)) {
          if (literal_value(literal) == 0) {
            left.push_back(literal);
          }
        }
        if (left.empty()) {
          return c;
        }
        if (left.size() == 1) {
          // A unit clause: its last literal must be true, and the clause is the reason.
          assign(left[0], c);
          changed = true;
        }
      }
    }
    return -1;
  }

  // Guess true for the lowest-numbered undecided variable. False if every clause is already satisfied.
  bool decide() {
    bool open = false;
    for (int c = 0; c < clause_count(); c++) {
      if (!satisfied(c)) {
        open = true;
      }
    }
    if (!open) {
      return false;
    }
    int v = 1;
    while (value[static_cast<std::size_t>(v)] != 0) {
      v++;
    }
    level_start_.push_back(static_cast<int>(trail_.size()));
    flipped_.push_back(false);
    decisions++;
    t_.set("decisions", decisions);
    t_.set("level", level());
    assign(v, -1);
    return true;
  }

  int at_current_level(const Clause& literals) const {
    int count = 0;
    for (int literal : literals) {
      if (level_of(literal) == level()) {
        count++;
      }
    }
    return count;
  }

  // Work back from a conflict to a clause that the formula implies and that rules it out.
  //
  // Start from the clause with every literal false. While it has more than one literal from the
  // current level, resolve it with the reason of the one assigned last. What is left has a single
  // literal from the current level: the first unique implication point. At level 0 nothing was
  // guessed, so the resolving goes on until no literal is left at all.
  Clause analyse(int conflict) {
    Clause result = clause(conflict);
    t_.set("resolvent", clause_text(result));
    std::size_t position = trail_.size() - 1;
    const int keep = level() > 0 ? 1 : 0;
    while (at_current_level(result) > keep) {
      while (!contains(result, -trail_[position])) {
        position--;
      }
      const int v = std::abs(trail_[position]);
      const int because = reason_[static_cast<std::size_t>(v)];
      table_.mark(because, v - 1, "active");
      result = resolve(result, clause(because), v);
      t_.note(literal_text(trail_[position]) + " was forced by " + names_[static_cast<std::size_t>(because)] +
              ": resolving on x" + std::to_string(v) + " leaves " + clause_text(result));
      t_.set("resolvent", clause_text(result));
      table_.mark(because, v - 1, "done");
    }
    return result;
  }

  // Add a learned clause, jump back to the deepest level of its other literals, and make its
  // one literal from the conflict level true: the clause now forces it.
  void learn(const Clause& learned) {
    int asserting = 0;
    int back = 0;
    for (int literal : learned) {
      if (level_of(literal) == level()) {
        asserting = literal;
      } else if (level_of(literal) > back) {
        back = level_of(literal);
      }
    }
    learned_++;
    t_.note("Learn L" + std::to_string(learned_) + ": " + clause_text(learned) + ". Jump back to level " +
            std::to_string(back) + ", where it forces " + literal_text(asserting));
    jump_back(back);
    const int row = add_clause(learned, "L" + std::to_string(learned_));
    for (int literal : learned) {
      if (literal != asserting) {
        table_.mark(row, std::abs(literal) - 1, "visited");
      }
    }
    t_.set("resolvent", Json());
    assign(asserting, row);
  }

  // Without learning: return to the most recent guess not yet tried both ways and flip it.
  // False if there is none left.
  bool backtrack() {
    while (level() > 0 && flipped_.back()) {
      jump_back(level() - 1);
    }
    if (level() == 0) {
      return false;
    }
    const int guess = trail_[static_cast<std::size_t>(level_start_.back())];
    t_.note("Take back the latest guess not yet tried both ways, x" + std::to_string(std::abs(guess)) +
            ", and try it false");
    undo_to(level_start_.back());
    flipped_.back() = true;
    t_.set("level", level());
    assign(-guess, -1);
    return true;
  }
};

std::string tally(const Solver& solver) {
  const std::string guesses = solver.decisions == 1 ? "1 guess" : std::to_string(solver.decisions) + " guesses";
  const std::string clashes = solver.conflicts == 1 ? "1 conflict" : std::to_string(solver.conflicts) + " conflicts";
  return guesses + ", " + clashes;
}

// A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or nothing if there is none.
std::vector<int> satisfiable(int variables, const std::vector<Clause>& clauses, bool learning, Tracer& t) {
  t.legend("done", "True");
  t.legend("visited", "False");
  t.legend("target", "Conflict");
  t.legend("active", "Resolved on");
  Solver solver(variables, clauses, t);
  if (solver.solve(learning)) {
    t.note("Satisfiable: every clause has a true literal (" + tally(solver) + ")");
    return std::vector<int>(solver.value.begin() + 1, solver.value.end());
  }
  if (learning) {
    t.note("Resolving reached the empty clause, which nothing satisfies: unsatisfiable (" + tally(solver) + ")");
  } else {
    t.note("Unsatisfiable: every guess has failed both ways (" + tally(solver) + ")");
  }
  return {};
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
  satisfiable(static_cast<int>(input["variables"].as_int()), clauses, input["learning"].as_bool(), t);
}

ALGOVIZ_TOPIC("game-search/cdcl-sat-solver", run)

}  // namespace
