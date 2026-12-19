// Program synthesis by example: find an expression that maps every example input to its wanted output
// by enumerating expressions from the smallest up. Each new expression is built from two already kept
// and is judged by its outputs on the examples; one that behaves like an expression already kept is
// dropped, so that only one representative of each behaviour is ever built upon.
#include <stdexcept>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

int apply(const std::string& op, int a, int b) {
  if (op == "+") {
    return a + b;
  }
  if (op == "-") {
    return a - b;
  }
  if (op == "*") {
    return a * b;
  }
  if (op == "max") {
    return a > b ? a : b;
  }
  throw std::invalid_argument("unknown operator: " + op);
}

// An input, a constant, or an operator applied to two smaller expressions of the bank.
struct Expression {
  std::string text;
  int size = 1;  // the number of inputs, constants and operators in it
  std::vector<int> values;  // its output on each example: its behaviour
  std::string op;
  int left = -1;  // positions in the bank
  int right = -1;
  int argument = -1;  // which input it is, if it is one
  int constant = 0;
  int row = -1;  // its row in the table, if it is shown
};

struct Example {
  std::vector<int> args;
  int want;
};

std::vector<Example> examples_of(const Json& list) {
  std::vector<Example> examples;
  for (const Json& item : list.as_array()) {
    Example example;
    for (const Json& arg : item["args"].as_array()) {
      example.args.push_back(static_cast<int>(arg.as_int()));
    }
    example.want = static_cast<int>(item["want"].as_int());
    examples.push_back(example);
  }
  return examples;
}

std::vector<std::string> strings_of(const Json& list) {
  std::vector<std::string> items;
  for (const Json& item : list.as_array()) {
    items.push_back(item.as_string());
  }
  return items;
}

std::string label(const std::vector<std::string>& names, const std::vector<int>& args) {
  std::string text;
  for (std::size_t k = 0; k < names.size(); k++) {
    text += (k > 0 ? ", " : "") + names[k] + "=" + std::to_string(args[k]);
  }
  return text;
}

std::vector<std::string> labels(const std::vector<std::string>& names, const std::vector<Example>& examples,
                                const std::string& prefix) {
  std::vector<std::string> result;
  for (const Example& example : examples) {
    result.push_back(prefix + label(names, example.args));
  }
  return result;
}

class Synthesiser {
 public:
  Synthesiser(const Json& input, Tracer& t)
      : t_(t),
        names(strings_of(input["inputs"])),
        operators_(strings_of(input["operators"])),
        examples(examples_of(input["examples"])),
        prune_(input["prune"].as_bool()),
        detail_size_(static_cast<int>(input["detail_size"].as_int())),
        max_candidates_(static_cast<int>(input["max_candidates"].as_int())),
        table(t.table("bank", std::vector<std::string>{}, labels(names, examples, ""))),
        sizes_(t.table("sizes", std::vector<std::string>{}, {"tried", "kept"})) {
    for (const Json& constant : input["constants"].as_array()) {
      constants_.push_back(static_cast<int>(constant.as_int()));
    }
    for (const Example& example : examples) {
      wanted_.push_back(example.want);
    }
    const int row = table.add_row("wanted");
    for (int k = 0; k < example_count(); k++) {
      table.set(row, k, wanted_[static_cast<std::size_t>(k)]);
      table.mark(row, k, "target");
    }
  }

  // Give an expression a row in the table: its output on each example.
  void show(Expression& e) {
    e.row = table.add_row(e.text);
    for (int k = 0; k < example_count(); k++) {
      const int value = e.values[static_cast<std::size_t>(k)];
      table.set(e.row, k, value);
      if (value == wanted_[static_cast<std::size_t>(k)]) {
        table.mark(e.row, k, "done");
      }
    }
  }

  // Grow expressions by size until one produces every wanted output. Returns its position in the
  // bank, or -1 if the size limit or the limit on candidates is reached first.
  int search(int max_size) {
    sized_.assign(static_cast<std::size_t>(max_size) + 1, {});
    for (int size = 1; size <= max_size; size += 2) {  // a binary operator joins two odd sizes into an odd size
      const int row = sizes_.add_row("size " + std::to_string(size));
      const int tried_before = tried_;
      const int kept_before = static_cast<int>(bank.size());
      const bool found = grow(size, size <= detail_size_);
      sizes_.set(row, 0, tried_ - tried_before);
      sizes_.set(row, 1, static_cast<int>(bank.size()) - kept_before);
      t_.set("tried", tried_);
      t_.set("kept", static_cast<int>(bank.size()));
      if (found) {
        return static_cast<int>(bank.size()) - 1;
      }
      if (capped_) {
        t_.note("Stopped at the limit of " + std::to_string(tried_) + " candidates, part of the way through size " +
                std::to_string(size));
        return -1;
      }
      if (size == detail_size_ && size < max_size) {
        t_.note("Larger sizes are built the same way: from here on only their counts are shown");
      }
    }
    t_.note("No expression of size " + std::to_string(max_size) + " or less fits the examples");
    return -1;
  }

  // Run a kept expression on inputs it was not built from.
  int value(int position, const std::vector<int>& args) const {
    const Expression& e = bank[static_cast<std::size_t>(position)];
    if (e.argument != -1) {
      return args[static_cast<std::size_t>(e.argument)];
    }
    if (e.op.empty()) {
      return e.constant;
    }
    const int a = value(e.left, args);
    const int b = value(e.right, args);
    return apply(e.op, a, b);
  }

 private:
  Tracer& t_;

 public:
  std::vector<std::string> names;

 private:
  std::vector<int> constants_;
  std::vector<std::string> operators_;

 public:
  std::vector<Example> examples;

 private:
  std::vector<int> wanted_;
  bool prune_;
  int detail_size_;
  int max_candidates_;
  bool capped_ = false;

 public:
  std::vector<Expression> bank;

 private:
  std::vector<std::vector<int>> sized_;  // sized_[s] lists the bank positions of the expressions of size s
  int tried_ = 0;

 public:
  TracedGrid table;

 private:
  TracedGrid sizes_;

  int example_count() const { return static_cast<int>(examples.size()); }

  static std::string bracketed(const Expression& e) {
    return e.size == 1 || e.op == "max" ? e.text : "(" + e.text + ")";
  }

  Expression combine(const std::string& op, int left, int right) const {
    const Expression& a = bank[static_cast<std::size_t>(left)];
    const Expression& b = bank[static_cast<std::size_t>(right)];
    Expression e;
    for (std::size_t k = 0; k < examples.size(); k++) {
      e.values.push_back(apply(op, a.values[k], b.values[k]));
    }
    e.text = op == "max" ? "max(" + a.text + ", " + b.text + ")" : bracketed(a) + " " + op + " " + bracketed(b);
    e.size = a.size + b.size + 1;
    e.op = op;
    e.left = left;
    e.right = right;
    return e;
  }

  // The position of a kept expression with exactly these outputs, or -1.
  int twin(const std::vector<int>& values) const {
    for (std::size_t position = 0; position < bank.size(); position++) {
      if (bank[position].values == values) {
        return static_cast<int>(position);
      }
    }
    return -1;
  }

  // Judge one candidate by its behaviour: drop it if a kept expression already behaves the same,
  // otherwise keep it. Returns whether it is the program wanted.
  bool consider(const Expression& e, bool detailed) {
    tried_++;
    const int same = prune_ ? twin(e.values) : -1;
    if (same != -1) {
      if (detailed) {
        const Expression& kept = bank[static_cast<std::size_t>(same)];
        t_.set("candidate", e.text + " behaves like " + kept.text + ": dropped");
        if (kept.row != -1) {
          table.get(kept.row, 0);
        }
      }
      return false;
    }
    bank.push_back(e);
    sized_[static_cast<std::size_t>(e.size)].push_back(static_cast<int>(bank.size()) - 1);
    if (detailed) {
      t_.set("candidate", e.text + ": kept");
      show(bank.back());
    }
    return e.values == wanted_;
  }

  // Build and judge every candidate of one size, in a fixed order, stopping at the program wanted
  // (returns true) or at the limit on candidates (sets `capped_`).
  bool grow(int size, bool detailed) {
    if (size == 1) {
      for (std::size_t k = 0; k < names.size(); k++) {
        Expression e;
        e.text = names[k];
        for (const Example& example : examples) {
          e.values.push_back(example.args[k]);
        }
        e.argument = static_cast<int>(k);
        if (consider(e, detailed)) {
          return true;
        }
      }
      for (int constant : constants_) {
        Expression e;
        e.text = std::to_string(constant);
        e.values.assign(examples.size(), constant);
        e.constant = constant;
        if (consider(e, detailed)) {
          return true;
        }
      }
      return false;
    }
    for (int left_size = 1; left_size < size - 1; left_size += 2) {  // the sizes of the two parts add up to one less
      // Copies: the lists of this size's parts do not change, but the bank they point into grows.
      const std::vector<int> lefts = sized_[static_cast<std::size_t>(left_size)];
      const std::vector<int> rights = sized_[static_cast<std::size_t>(size - 1 - left_size)];
      for (int left : lefts) {
        for (int right : rights) {
          for (const std::string& op : operators_) {
            if (tried_ == max_candidates_) {
              capped_ = true;
              return false;
            }
            if (consider(combine(op, left, right), detailed)) {
              return true;
            }
          }
        }
      }
    }
    return false;
  }
};

// Search for a program, then run it on the held-out examples.
void synthesise(const Json& input, Tracer& t) {
  t.legend("target", "Wanted");
  t.legend("done", "Matches");
  t.legend("path", "Found");
  t.legend("frontier", "Wrong");
  Synthesiser search(input, t);
  const std::vector<Example> held_out = examples_of(input["held_out"]);
  std::vector<std::string> rows = labels(search.names, search.examples, "");
  for (const std::string& row : labels(search.names, held_out, "held out: ")) {
    rows.push_back(row);
  }
  TracedGrid check = t.table("examples", rows, {"want", "got"});
  std::vector<Example> all = search.examples;
  all.insert(all.end(), held_out.begin(), held_out.end());
  for (std::size_t k = 0; k < all.size(); k++) {
    check.set(static_cast<int>(k), 0, all[k].want);
  }
  const int found = search.search(static_cast<int>(input["max_size"].as_int()));
  t.set("candidate", Json());
  if (found == -1) {
    return;
  }
  Expression& program = search.bank[static_cast<std::size_t>(found)];
  if (program.row == -1) {
    search.show(program);
  }
  for (std::size_t k = 0; k < search.examples.size(); k++) {
    search.table.mark(program.row, static_cast<int>(k), "path");
  }
  t.note(program.text + " gives the wanted output on every example, and nothing smaller does");
  int wrong = 0;
  for (std::size_t k = 0; k < all.size(); k++) {
    const int got = search.value(found, all[k].args);
    check.set(static_cast<int>(k), 1, got);
    check.mark(static_cast<int>(k), 1, got == all[k].want ? "done" : "frontier");
    if (got != all[k].want) {
      wrong++;
    }
  }
  if (wrong > 0) {
    t.note("But it is wrong on " + std::to_string(wrong) + " of the " + std::to_string(held_out.size()) +
           " held-out examples: it fits what it was shown, and that was not enough to pin the intended program down");
  } else if (!held_out.empty()) {
    t.note("It is right on the " + std::to_string(held_out.size()) + " held-out examples as well");
  }
}

void run(const Json& input, Tracer& t) { synthesise(input, t); }

ALGOVIZ_TOPIC("developer-tools/program-synthesis", run)

}  // namespace
