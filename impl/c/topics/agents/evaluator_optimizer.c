// Evaluator-optimizer loop: a generator proposes a draft, an evaluator checks it against a list of
// concrete rules and reports the first failures, the generator repairs what the report names, and the
// two go round until nothing fails or the round limit is reached. The evaluator here is real code; the
// generator is a stand-in for a model, with one fixed repair for each kind of rule.
#include "algoviz/topic.h"

typedef struct {
  const char *kind;  // "min", "max", "digit", "upper", "nospace", "ends" or "without"
  int n;             // the length, for "min" and "max"
  const char *ch;    // the character, for "ends" and "without"
} Rule;

static bool is(const Rule *rule, const char *kind) { return strcmp(rule->kind, kind) == 0; }

// A rule in words, as a column heading.
static const char *rule_name(const Rule *rule) {
  if (is(rule, "min")) return av_format("length >= %d", rule->n);
  if (is(rule, "max")) return av_format("length <= %d", rule->n);
  if (is(rule, "digit")) return "has a digit";
  if (is(rule, "upper")) return "starts with a capital";
  if (is(rule, "nospace")) return "no spaces";
  if (is(rule, "ends")) return av_format("ends with %s", rule->ch);
  return av_format("no %s", rule->ch);  // "without"
}

// Does the text satisfy one rule? This is the grader: ordinary code with a yes or no answer.
static bool passes(const Rule *rule, const char *text) {
  const int length = (int)strlen(text);
  if (is(rule, "min")) return length >= rule->n;
  if (is(rule, "max")) return length <= rule->n;
  if (is(rule, "digit")) {
    for (const char *ch = text; *ch; ch++) {
      if (*ch >= '0' && *ch <= '9') return true;
    }
    return false;
  }
  if (is(rule, "upper")) return length > 0 && text[0] >= 'A' && text[0] <= 'Z';
  if (is(rule, "nospace")) return strchr(text, ' ') == NULL;
  if (is(rule, "ends")) return length > 0 && strcmp(text + length - 1, rule->ch) == 0;
  return strstr(text, rule->ch) == NULL;  // "without"
}

// The stand-in for the generator: change the draft so that it satisfies the one rule named, with no
// regard for any other rule.
static void scripted_repair(AvText *draft, const Rule *rule) {
  if (is(rule, "min")) {
    if (av_text_size(draft) < rule->n) {
      const int missing = rule->n - av_text_size(draft);
      char *padding = AV_NEW(char, missing + 1);
      memset(padding, 'x', (size_t)missing);
      av_text_append(draft, padding);
    }
  } else if (is(rule, "max")) {
    if (av_text_size(draft) > rule->n) av_text_remove(draft, rule->n, av_text_size(draft) - rule->n);
  } else if (is(rule, "digit")) {
    av_text_append(draft, "7");
  } else if (is(rule, "upper")) {
    if (av_text_size(draft) > 0 && av_text_peek(draft, 0) >= 'a' && av_text_peek(draft, 0) <= 'z') {
      av_text_set(draft, 0, (char)(av_text_peek(draft, 0) - 32));
    } else {
      av_text_insert(draft, 0, "A");
    }
  } else if (is(rule, "nospace")) {
    for (int i = 0; i < av_text_size(draft); i++) {
      if (av_text_peek(draft, i) == ' ') av_text_set(draft, i, '-');
    }
  } else if (is(rule, "ends")) {
    av_text_append(draft, rule->ch);
  } else {  // "without"
    for (int i = av_text_size(draft) - 1; i >= 0; i--) {
      if (rule->ch[0] == av_text_peek(draft, i) && rule->ch[0] != '\0' && rule->ch[1] == '\0') av_text_remove(draft, i, 1);
    }
  }
}

// Check the text against the first `checked` rules, in order, stopping at the `limit`-th failure. Return
// the numbers of the rules that failed: the feedback.
static AvInts evaluate(AvGrid *checks, int row, const char *text, const Rule *rules, int checked, int limit) {
  AvInts failures = {0};
  for (int k = 0; k < checked; k++) {
    if (passes(&rules[k], text)) {
      av_grid_set_text(checks, row, k, "ok");
      av_grid_mark(checks, row, k, "done");
    } else {
      av_grid_set_text(checks, row, k, "no");
      av_grid_mark(checks, row, k, "rejected");
      av_push(&failures, k);
      if (failures.len == limit) break;
    }
  }
  return failures;
}

// Run the loop on the draft. The evaluator looks at the first `checked` rules only and reports at most
// `feedback_limit` failures a round. Return whether the evaluator accepted, and the rounds used in *rounds_used.
static bool refine(AvText *draft, AvGrid *checks, AvTracer *t, const Rule *rules, int checked, int feedback_limit,
                   int max_rounds, int *rounds_used) {
  int rounds = 0;
  while (true) {
    rounds++;
    av_set(t, "round", av_int(rounds));
    *rounds_used = rounds;
    const int row = av_grid_add_row(checks, av_format("round %d: %s", rounds, av_text_str(draft)));
    const AvInts failures = evaluate(checks, row, av_strdup(av_text_str(draft)), rules, checked, feedback_limit);
    if (failures.len == 0) return true;
    if (rounds == max_rounds) return false;
    for (int f = 0; f < failures.len; f++) scripted_repair(draft, &rules[failures.items[f]]);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Passes");
  av_legend(t, "rejected", "Fails");
  const AvJson *list = av_get(input, "rules");
  const int count = av_len(list);
  Rule *rules = AV_NEW(Rule, count);
  const char **names = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) {
    const AvJson *rule = av_at(list, k);
    rules[k] = (Rule){av_get_str(rule, "kind"), (int)av_get_int(rule, "n"), av_get_str(rule, "ch")};
    names[k] = rule_name(&rules[k]);
  }
  const int checked = (int)av_get_int(input, "checked");
  AvText *draft = av_text(t, "draft", av_get_str(input, "draft"));
  static const char *const no_rows[1] = {NULL};
  AvGrid *checks = av_table(t, "checks", no_rows, 0, names, count);
  int rounds = 0;
  const bool accepted = refine(draft, checks, t, rules, checked, (int)av_get_int(input, "feedback_limit"),
                               (int)av_get_int(input, "max_rounds"), &rounds);
  if (accepted) {
    av_notef(t, "Round %d: the evaluator finds nothing wrong, and the loop ends with the draft accepted", rounds);
  } else {
    av_notef(t, "Round %d is the last one allowed: the loop stops with the draft still failing", rounds);
  }
  // An audit against every acceptance criterion, whatever the evaluator looked at.
  const int row = av_grid_add_row(checks, av_format("audit: %s", av_text_str(draft)));
  const AvInts missed = evaluate(checks, row, av_strdup(av_text_str(draft)), rules, count, count);
  if (accepted && missed.len > 0) {
    av_notef(t,
             "The evaluator looked at only %d of the %d acceptance criteria: the draft it accepted fails %d of the "
             "others",
             checked, count, missed.len);
  }
}

ALGOVIZ_TOPIC("agents/evaluator-optimizer", run);
