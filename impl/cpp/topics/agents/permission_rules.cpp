// Permission rules: before an agent's tool call runs, a list of allow, ask and deny rules decides
// what happens to it. A rule names a tool and a pattern for the call's argument. Deny rules are tried
// first, then ask rules, then allow rules, so a deny always wins; a call that no rule matches gets
// the permission mode's default.
//
// No language model runs here: the tool calls are scripted, where a real agent's model would choose them.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Rule {
  std::string effect;
  std::string tool;
  std::string pattern;
};

struct Call {
  std::string tool;
  std::string arg;
  std::string note;  // a scripted remark, or empty
};

struct Decision {
  std::string effect;
  int rule = -1;  // the rule that decided, or -1 if the mode did
};

const std::vector<std::string> kPrecedence = {"deny", "ask", "allow"};  // the strictest effect is tried first

// The mark that shows an effect.
std::string mark_of(const std::string& effect) {
  if (effect == "deny") return "rejected";
  return effect == "ask" ? "frontier" : "done";
}

// A pattern ending in * matches any argument that starts with the rest of it; any other pattern
// must equal the argument.
bool pattern_matches(const std::string& pattern, const std::string& argument) {
  if (!pattern.empty() && pattern.back() == '*') {
    return argument.compare(0, pattern.size() - 1, pattern, 0, pattern.size() - 1) == 0;
  }
  return argument == pattern;
}

// Does the rule speak about this call? A rule for tool * is about every tool.
bool rule_matches(const Rule& rule, const Call& call) {
  return (rule.tool == "*" || rule.tool == call.tool) && pattern_matches(rule.pattern, call.arg);
}

// Return what happens to the call and the rule that decided.
Decision decide(const std::vector<Rule>& rules, const std::string& mode, const Call& call, int c, TracedGrid& checks) {
  for (const std::string& effect : kPrecedence) {
    for (int r = 0; r < static_cast<int>(rules.size()); r++) {
      const Rule& rule = rules[static_cast<std::size_t>(r)];
      if (rule.effect != effect) continue;
      if (rule_matches(rule, call)) {
        checks.set_text(r, c, effect);
        checks.mark(r, c, mark_of(effect));
        return {effect, r};
      }
      checks.set_text(r, c, "no");
    }
  }
  int last = static_cast<int>(rules.size());
  checks.set_text(last, c, mode);  // no rule matched: the mode's default
  checks.mark(last, c, mark_of(mode));
  return {mode, -1};
}

// Decide every call in turn. Return each decision with the rule that made it.
std::vector<Decision> evaluate(const std::vector<Rule>& rules, const std::string& mode, const std::vector<Call>& calls,
                               Tracer& t) {
  std::vector<std::string> row_labels;
  for (const Rule& rule : rules) {
    row_labels.push_back(rule.effect + " " + rule.tool + "(" + rule.pattern + ")");
  }
  row_labels.push_back("no rule: " + mode);
  std::vector<std::string> col_labels;
  for (const Call& call : calls) {
    col_labels.push_back(call.tool + "(" + call.arg + ")");
  }
  TracedGrid checks = t.table("rules", row_labels, col_labels);
  t.set("mode default", mode);
  int allowed = 0;
  int asked = 0;
  int denied = 0;
  std::vector<Decision> decisions;
  for (int c = 0; c < static_cast<int>(calls.size()); c++) {
    const Call& call = calls[static_cast<std::size_t>(c)];
    t.set("call", col_labels[static_cast<std::size_t>(c)]);
    if (!call.note.empty()) {
      t.note(call.note);
    }
    Decision decision = decide(rules, mode, call, c, checks);
    if (decision.effect == "allow") {
      allowed++;
      t.set("allowed", allowed);
    } else if (decision.effect == "ask") {
      asked++;
      t.set("approvals asked", asked);
    } else {
      denied++;
      t.set("denied", denied);
    }
    decisions.push_back(decision);
  }
  return decisions;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Allowed");
  t.legend("frontier", "Ask the user");
  t.legend("rejected", "Denied");
  std::vector<Rule> rules;
  for (const Json& item : input["rules"].as_array()) {
    rules.push_back({item["effect"].as_string(), item["tool"].as_string(), item["pattern"].as_string()});
  }
  std::vector<Call> calls;
  for (const Json& item : input["calls"].as_array()) {
    calls.push_back({item["tool"].as_string(), item["arg"].as_string(),
                     item.contains("note") ? item["note"].as_string() : std::string()});
  }
  evaluate(rules, input["mode"].as_string(), calls, t);
}

ALGOVIZ_TOPIC("agents/permission-rules", run)

}  // namespace
