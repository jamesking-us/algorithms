// Prolog-style resolution (SLD): answer a query against facts and rules by taking the first goal, trying
// each clause whose head unifies with it in the order written, replacing the goal by that clause's body,
// and going back to the most recent untried clause whenever a goal cannot be resolved.
#include <map>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Atom = std::vector<std::string>;  // a predicate name followed by its arguments, each a constant or a variable
using Rule = std::vector<Atom>;  // a head followed by the atoms of its body

// Variables start with a capital letter, as in Prolog; anything else is a constant.
bool is_variable(const std::string& term) { return term[0] >= 'A' && term[0] <= 'Z'; }

std::string atom_text(const Atom& atom) {
  std::string text = atom[0] + "(";
  for (std::size_t k = 1; k < atom.size(); k++) {
    text += (k > 1 ? ", " : "") + atom[k];
  }
  return text + ")";
}

std::string atoms_text(const std::vector<Atom>& atoms, std::size_t from) {
  std::string text;
  for (std::size_t k = from; k < atoms.size(); k++) {
    text += (k > from ? ", " : "") + atom_text(atoms[k]);
  }
  return text;
}

std::string clause_text(const Rule& clause) {
  if (clause.size() == 1) {
    return atom_text(clause[0]) + ".";
  }
  return atom_text(clause[0]) + " :- " + atoms_text(clause, 1) + ".";
}

std::vector<std::string> clause_labels(const std::vector<Rule>& program) {
  std::vector<std::string> labels;
  for (std::size_t k = 0; k < program.size(); k++) {
    labels.push_back(std::to_string(k + 1) + ": " + clause_text(program[k]));
  }
  return labels;
}

std::vector<std::string> query_variables(const std::vector<Atom>& query) {
  std::vector<std::string> variables;
  for (const Atom& atom : query) {
    for (std::size_t k = 1; k < atom.size(); k++) {
      bool seen = false;
      for (const std::string& known : variables) {
        seen = seen || known == atom[k];
      }
      if (is_variable(atom[k]) && !seen) {
        variables.push_back(atom[k]);
      }
    }
  }
  return variables;
}

// A program, a substitution built up by unification, and the trail that lets it be undone.
class Resolution {
 public:
  Resolution(const std::vector<Rule>& program, const std::vector<Atom>& query, int depth_limit, int step_limit, Tracer& t)
      : program_(program),
        depth_limit_(depth_limit),
        step_limit_(step_limit),
        t_(t),
        variables_(query_variables(query)),
        uses_(program.size(), 0),
        clauses_(t.table("program", clause_labels(program), {"used"})),
        pending(t.symbol_stack("goals")),
        trail_(t.symbol_stack("bindings")),
        found_(t.table("answers", std::vector<std::string>{},
                       variables_.empty() ? std::vector<std::string>{"proved"} : variables_)) {}

  // Prove the goals in order, depth first, recording an answer each time none are left.
  // The stack on screen holds the same goals, the first of them on top.
  void solve(const std::vector<Atom>& goals, int depth) {
    if (goals.empty()) {
      record_answer();
      return;
    }
    const Atom goal = resolved(goals[0]);
    pending.pop();
    t_.set("goal", atom_text(goal));
    if (depth > depth_limit_) {
      stopped = "Stopped " + std::to_string(depth) + " goals deep: " + goal[0] +
                " keeps calling itself with nothing new known. Prolog would go on until it ran out of memory";
      return;
    }
    for (std::size_t k = 0; k < program_.size(); k++) {
      const Rule& clause = program_[k];
      if (clause[0][0] != goal[0] || clause[0].size() != goal.size()) {
        continue;  // another predicate: Prolog's index never looks at it
      }
      if (steps >= step_limit_) {
        stopped = "Stopped after " + std::to_string(steps) + " resolution steps";
        return;
      }
      steps++;
      const Rule fresh = renamed(clause, depth);
      const std::size_t mark = bound_.size();
      clauses_.get(static_cast<int>(k), 0);
      if (unify(goal, fresh[0])) {
        uses_[k]++;
        clauses_.set(static_cast<int>(k), 0, uses_[k]);
        // The goal is replaced by the clause's body, with what is known so far filled in.
        std::vector<Atom> body;
        for (std::size_t at = 1; at < fresh.size(); at++) {
          body.push_back(resolved(fresh[at]));
        }
        for (std::size_t at = body.size(); at > 0; at--) {
          pending.push(atom_text(body[at - 1]));
        }
        std::vector<Atom> rest = body;
        rest.insert(rest.end(), goals.begin() + 1, goals.end());
        solve(rest, depth + 1);
        if (!stopped.empty()) {
          return;
        }
        // Back here for another way to prove the goal: take the body off again.
        for (std::size_t at = 0; at < body.size(); at++) {
          pending.pop();
        }
        t_.set("goal", atom_text(goal));
      }
      undo(mark);
    }
    // No clause is left for this goal: put it back and fail back to the choice made before it.
    t_.note("No clause is left for " + atom_text(goal) + ": go back to the choice before it");
    pending.push(atom_text(goals[0]));
  }

 private:
  const std::vector<Rule>& program_;
  int depth_limit_;
  int step_limit_;
  Tracer& t_;
  std::map<std::string, std::string> binding_;  // what each bound variable stands for
  std::vector<std::string> bound_;  // the variables bound so far, in order, so that binding can be undone
  std::vector<std::string> variables_;
  std::vector<int> uses_;
  TracedGrid clauses_;

 public:
  TracedSymbolStack pending;  // the goals still to prove, the next one on top
  int steps = 0;  // clause heads tried against a goal
  std::string stopped;  // why the search was cut short, if it was
  int answers = 0;

 private:
  TracedSymbolStack trail_;
  TracedGrid found_;

  // Follow the substitution from a variable to what it stands for now.
  std::string walk(std::string term) const {
    auto found = binding_.find(term);
    while (found != binding_.end()) {
      term = found->second;
      found = binding_.find(term);
    }
    return term;
  }

  // An atom with the substitution applied to its arguments.
  Atom resolved(const Atom& atom) const {
    Atom result{atom[0]};
    for (std::size_t k = 1; k < atom.size(); k++) {
      result.push_back(walk(atom[k]));
    }
    return result;
  }

  void bind(const std::string& variable, const std::string& term) {
    binding_[variable] = term;
    bound_.push_back(variable);
    trail_.push(variable + " = " + term);
  }

  // Forget every binding made since `length` variables were bound.
  void undo(std::size_t length) {
    while (bound_.size() > length) {
      binding_.erase(bound_.back());
      bound_.pop_back();
      trail_.pop();
    }
  }

  // Make a goal and a clause head equal by binding variables, if that is possible.
  // Bindings made before a mismatch is found are left for the caller to undo.
  bool unify(const Atom& goal, const Atom& head) {
    if (goal[0] != head[0] || goal.size() != head.size()) {
      return false;
    }
    for (std::size_t k = 1; k < goal.size(); k++) {
      const std::string a = walk(goal[k]);
      const std::string b = walk(head[k]);
      if (a == b) {
        continue;
      }
      if (is_variable(b)) {
        bind(b, a);
      } else if (is_variable(a)) {
        bind(a, b);
      } else {
        return false;  // two different constants
      }
    }
    return true;
  }

  // A copy of a clause with variables of its own: X becomes X1 at the first step of a derivation,
  // X2 at the second, and so on. No two steps of one derivation share a depth, so none share a name.
  static Rule renamed(const Rule& clause, int depth) {
    Rule fresh;
    for (const Atom& atom : clause) {
      Atom copy{atom[0]};
      for (std::size_t k = 1; k < atom.size(); k++) {
        copy.push_back(is_variable(atom[k]) ? atom[k] + std::to_string(depth) : atom[k]);
      }
      fresh.push_back(copy);
    }
    return fresh;
  }

  void record_answer() {
    answers++;
    const int row = found_.add_row("answer " + std::to_string(answers));
    if (variables_.empty()) {
      found_.set_text(row, 0, "yes");
      t_.note("Nothing is left to prove: the query holds. Go back for other proofs");
      return;
    }
    std::string shown;
    for (std::size_t k = 0; k < variables_.size(); k++) {
      const std::string value = walk(variables_[k]);
      found_.set_text(row, static_cast<int>(k), value);
      shown += (k > 0 ? ", " : "") + variables_[k] + " = " + value;
    }
    t_.note("Nothing is left to prove: " + shown + ". Go back for more answers");
  }
};

// Run a query: its answers go to the table, and the last note says how the search ended.
void answer(const Json& input, Tracer& t) {
  std::vector<Rule> program;
  for (const Json& clause : input["program"].as_array()) {
    Rule rule;
    for (const Json& atom : clause.as_array()) {
      Atom terms;
      for (const Json& term : atom.as_array()) {
        terms.push_back(term.as_string());
      }
      rule.push_back(terms);
    }
    program.push_back(rule);
  }
  std::vector<Atom> query;
  for (const Json& atom : input["query"].as_array()) {
    Atom terms;
    for (const Json& term : atom.as_array()) {
      terms.push_back(term.as_string());
    }
    query.push_back(terms);
  }
  Resolution search(program, query, static_cast<int>(input["depth_limit"].as_int()),
                    static_cast<int>(input["step_limit"].as_int()), t);
  t.note("Query: " + atoms_text(query, 0) + "?");
  for (std::size_t at = query.size(); at > 0; at--) {
    search.pending.push(atom_text(query[at - 1]));
  }
  search.solve(query, 1);
  if (search.stopped.empty()) {
    t.set("goal", Json());
  }
  t.set("steps", search.steps);
  if (!search.stopped.empty()) {
    t.note(search.stopped);
  } else if (search.answers == 0) {
    t.note("Every clause has been tried and none led to a proof: the answer is no");
  } else {
    t.note("No clause is left to try: " + std::to_string(search.answers) + (search.answers == 1 ? " answer" : " answers") +
           " in all");
  }
}

void run(const Json& input, Tracer& t) { answer(input, t); }

ALGOVIZ_TOPIC("game-search/sld-resolution", run)

}  // namespace
