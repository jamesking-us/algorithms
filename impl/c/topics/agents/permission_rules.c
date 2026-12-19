// Permission rules: before an agent's tool call runs, a list of allow, ask and deny rules decides
// what happens to it. A rule names a tool and a pattern for the call's argument. Deny rules are tried
// first, then ask rules, then allow rules, so a deny always wins; a call that no rule matches gets
// the permission mode's default.
//
// No language model runs here: the tool calls are scripted, where a real agent's model would choose them.
#include "algoviz/topic.h"

typedef struct {
  const char *effect;
  const char *tool;
  const char *pattern;
} Rule;

typedef struct {
  const char *tool;
  const char *arg;
  const char *note;  // a scripted remark, or empty
} Call;

typedef struct {
  const char *effect;
  int rule;  // the rule that decided, or -1 if the mode did
} Decision;

static const char *const PRECEDENCE[] = {"deny", "ask", "allow"};  // the strictest effect is tried first

// The mark that shows an effect.
static const char *mark_of(const char *effect) {
  if (strcmp(effect, "deny") == 0) return "rejected";
  return strcmp(effect, "ask") == 0 ? "frontier" : "done";
}

// A pattern ending in * matches any argument that starts with the rest of it; any other pattern
// must equal the argument.
static bool pattern_matches(const char *pattern, const char *argument) {
  const size_t size = strlen(pattern);
  if (size > 0 && pattern[size - 1] == '*') return strncmp(argument, pattern, size - 1) == 0;
  return strcmp(argument, pattern) == 0;
}

// Does the rule speak about this call? A rule for tool * is about every tool.
static bool rule_matches(const Rule *rule, const Call *call) {
  return (strcmp(rule->tool, "*") == 0 || strcmp(rule->tool, call->tool) == 0) &&
         pattern_matches(rule->pattern, call->arg);
}

// Return what happens to the call and the rule that decided.
static Decision decide(const Rule *rules, int count, const char *mode, const Call *call, int c, AvGrid *checks) {
  for (int e = 0; e < 3; e++) {
    const char *effect = PRECEDENCE[e];
    for (int r = 0; r < count; r++) {
      const Rule *rule = &rules[r];
      if (strcmp(rule->effect, effect) != 0) continue;
      if (rule_matches(rule, call)) {
        av_grid_set_text(checks, r, c, effect);
        av_grid_mark(checks, r, c, mark_of(effect));
        return (Decision){effect, r};
      }
      av_grid_set_text(checks, r, c, "no");
    }
  }
  const int last = count;
  av_grid_set_text(checks, last, c, mode);  // no rule matched: the mode's default
  av_grid_mark(checks, last, c, mark_of(mode));
  return (Decision){mode, -1};
}

// Decide every call in turn. Return each decision with the rule that made it.
static Decision *evaluate(const Rule *rules, int rule_count, const char *mode, const Call *calls, int call_count,
                          AvTracer *t) {
  const char **row_labels = AV_NEW(const char *, rule_count + 1);
  for (int r = 0; r < rule_count; r++) {
    row_labels[r] = av_format("%s %s(%s)", rules[r].effect, rules[r].tool, rules[r].pattern);
  }
  row_labels[rule_count] = av_format("no rule: %s", mode);
  const char **col_labels = AV_NEW(const char *, call_count);
  for (int c = 0; c < call_count; c++) col_labels[c] = av_format("%s(%s)", calls[c].tool, calls[c].arg);
  AvGrid *checks = av_table(t, "rules", row_labels, rule_count + 1, col_labels, call_count);
  av_set(t, "mode default", av_str(mode));
  int allowed = 0;
  int asked = 0;
  int denied = 0;
  Decision *decisions = AV_NEW(Decision, call_count);
  for (int c = 0; c < call_count; c++) {
    const Call *call = &calls[c];
    av_set(t, "call", av_str(col_labels[c]));
    if (call->note[0] != '\0') {
      av_note(t, call->note);
    }
    const Decision decision = decide(rules, rule_count, mode, call, c, checks);
    if (strcmp(decision.effect, "allow") == 0) {
      allowed++;
      av_set(t, "allowed", av_int(allowed));
    } else if (strcmp(decision.effect, "ask") == 0) {
      asked++;
      av_set(t, "approvals asked", av_int(asked));
    } else {
      denied++;
      av_set(t, "denied", av_int(denied));
    }
    decisions[c] = decision;
  }
  return decisions;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Allowed");
  av_legend(t, "frontier", "Ask the user");
  av_legend(t, "rejected", "Denied");
  const AvJson *rule_list = av_get(input, "rules");
  const int rule_count = av_len(rule_list);
  Rule *rules = AV_NEW(Rule, rule_count);
  for (int r = 0; r < rule_count; r++) {
    const AvJson *item = av_at(rule_list, r);
    rules[r] = (Rule){av_get_str(item, "effect"), av_get_str(item, "tool"), av_get_str(item, "pattern")};
  }
  const AvJson *call_list = av_get(input, "calls");
  const int call_count = av_len(call_list);
  Call *calls = AV_NEW(Call, call_count);
  for (int c = 0; c < call_count; c++) {
    const AvJson *item = av_at(call_list, c);
    calls[c] = (Call){av_get_str(item, "tool"), av_get_str(item, "arg"),
                      av_has(item, "note") ? av_get_str(item, "note") : ""};
  }
  evaluate(rules, rule_count, av_get_str(input, "mode"), calls, call_count, t);
}

ALGOVIZ_TOPIC("agents/permission-rules", run);
