// Evaluator-optimizer loop: a generator proposes a draft, an evaluator checks it against a list of
// concrete rules and reports the first failures, the generator repairs what the report names, and the
// two go round until nothing fails or the round limit is reached. The evaluator here is real code; the
// generator is a stand-in for a model, with one fixed repair for each kind of rule.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Rule {
  std::string kind;  // "min", "max", "digit", "upper", "nospace", "ends" or "without"
  int n;             // the length, for "min" and "max"
  std::string ch;    // the character, for "ends" and "without"
};

// A rule in words, as a column heading.
std::string rule_name(const Rule& rule) {
  if (rule.kind == "min") return "length >= " + std::to_string(rule.n);
  if (rule.kind == "max") return "length <= " + std::to_string(rule.n);
  if (rule.kind == "digit") return "has a digit";
  if (rule.kind == "upper") return "starts with a capital";
  if (rule.kind == "nospace") return "no spaces";
  if (rule.kind == "ends") return "ends with " + rule.ch;
  return "no " + rule.ch;  // "without"
}

// Does the text satisfy one rule? This is the grader: ordinary code with a yes or no answer.
bool passes(const Rule& rule, const std::string& text) {
  const int length = static_cast<int>(text.size());
  if (rule.kind == "min") return length >= rule.n;
  if (rule.kind == "max") return length <= rule.n;
  if (rule.kind == "digit") {
    for (char ch : text) {
      if (ch >= '0' && ch <= '9') return true;
    }
    return false;
  }
  if (rule.kind == "upper") return length > 0 && text[0] >= 'A' && text[0] <= 'Z';
  if (rule.kind == "nospace") return text.find(' ') == std::string::npos;
  if (rule.kind == "ends") return length > 0 && text.substr(text.size() - 1) == rule.ch;
  return text.find(rule.ch) == std::string::npos;  // "without"
}

// The stand-in for the generator: change the draft so that it satisfies the one rule named, with no
// regard for any other rule.
void scripted_repair(TracedText& draft, const Rule& rule) {
  if (rule.kind == "min") {
    if (draft.size() < rule.n) draft.append(std::string(static_cast<std::size_t>(rule.n - draft.size()), 'x'));
  } else if (rule.kind == "max") {
    if (draft.size() > rule.n) draft.remove(rule.n, draft.size() - rule.n);
  } else if (rule.kind == "digit") {
    draft.append("7");
  } else if (rule.kind == "upper") {
    if (draft.size() > 0 && draft.peek(0) >= 'a' && draft.peek(0) <= 'z') {
      draft.set(0, static_cast<char>(draft.peek(0) - 32));
    } else {
      draft.insert(0, "A");
    }
  } else if (rule.kind == "nospace") {
    for (int i = 0; i < draft.size(); i++) {
      if (draft.peek(i) == ' ') draft.set(i, '-');
    }
  } else if (rule.kind == "ends") {
    draft.append(rule.ch);
  } else {  // "without"
    for (int i = draft.size() - 1; i >= 0; i--) {
      if (std::string(1, draft.peek(i)) == rule.ch) draft.remove(i);
    }
  }
}

// Check the text against the first `checked` rules, in order, stopping at the `limit`-th failure. Return
// the numbers of the rules that failed: the feedback.
std::vector<int> evaluate(TracedGrid& checks, int row, const std::string& text, const std::vector<Rule>& rules,
                          int checked, int limit) {
  std::vector<int> failures;
  for (int k = 0; k < checked; k++) {
    if (passes(rules[k], text)) {
      checks.set_text(row, k, "ok");
      checks.mark(row, k, "done");
    } else {
      checks.set_text(row, k, "no");
      checks.mark(row, k, "rejected");
      failures.push_back(k);
      if (static_cast<int>(failures.size()) == limit) break;
    }
  }
  return failures;
}

// Run the loop on the draft. The evaluator looks at the first `checked` rules only and reports at most
// `feedback_limit` failures a round. Return whether the evaluator accepted, and the rounds used.
std::pair<bool, int> refine(TracedText& draft, TracedGrid& checks, Tracer& t, const std::vector<Rule>& rules, int checked,
                            int feedback_limit, int max_rounds) {
  int rounds = 0;
  while (true) {
    rounds++;
    t.set("round", rounds);
    const int row = checks.add_row("round " + std::to_string(rounds) + ": " + draft.str());
    const std::vector<int> failures = evaluate(checks, row, draft.str(), rules, checked, feedback_limit);
    if (failures.empty()) return {true, rounds};
    if (rounds == max_rounds) return {false, rounds};
    for (int k : failures) scripted_repair(draft, rules[k]);
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Passes");
  t.legend("rejected", "Fails");
  std::vector<Rule> rules;
  std::vector<std::string> names;
  for (const Json& rule : input["rules"].as_array()) {
    rules.push_back({rule["kind"].as_string(), static_cast<int>(rule["n"].as_int()), rule["ch"].as_string()});
    names.push_back(rule_name(rules.back()));
  }
  const int count = static_cast<int>(rules.size());
  const int checked = static_cast<int>(input["checked"].as_int());
  TracedText draft = t.text("draft", input["draft"].as_string());
  TracedGrid checks = t.table("checks", {}, names);
  const std::pair<bool, int> result = refine(draft, checks, t, rules, checked, static_cast<int>(input["feedback_limit"].as_int()),
                                             static_cast<int>(input["max_rounds"].as_int()));
  if (result.first) {
    t.note("Round " + std::to_string(result.second) +
           ": the evaluator finds nothing wrong, and the loop ends with the draft accepted");
  } else {
    t.note("Round " + std::to_string(result.second) +
           " is the last one allowed: the loop stops with the draft still failing");
  }
  // An audit against every acceptance criterion, whatever the evaluator looked at.
  const int row = checks.add_row("audit: " + draft.str());
  const std::vector<int> missed = evaluate(checks, row, draft.str(), rules, count, count);
  if (result.first && !missed.empty()) {
    t.note("The evaluator looked at only " + std::to_string(checked) + " of the " + std::to_string(count) +
           " acceptance criteria: the draft it accepted fails " + std::to_string(missed.size()) + " of the others");
  }
}

ALGOVIZ_TOPIC("agents/evaluator-optimizer", run)

}  // namespace
