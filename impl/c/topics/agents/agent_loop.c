// The agent loop: call the model, run the tools it asks for, append the results to the transcript, and
// repeat until the model answers without a tool call or the harness stops the loop (a turn limit, or the
// same call returning the same result several times in a row). The model here is a stand-in: a short
// table of rules that looks only at the results of the last turn. A token is a word.
#include <ctype.h>

#include "algoviz/topic.h"

enum { ROLE = 0, TOKENS = 1, CONTEXT = 2 };  // the columns of the transcript
enum { HITS = 0, READS = 1 };                // the columns of the files table
enum { FIRED = 0 };                          // the column of the rules table

typedef AvStrs Words;
typedef AV_VEC(Words) Calls;

typedef struct {
  const char *after;   // "user", or the tool whose result came last
  const char *has;     // a word the last results must hold, or "" for any
  Calls calls;         // the tool calls to ask for; none means: answer
  const char *answer;
} Rule;

typedef struct {
  const char *reason;  // "answered", "max turns" or "doom loop"
  const char *answer;
  int turns;
} Outcome;

static Words split(const char *text) {
  Words words = {0};
  const char *p = text;
  while (*p) {
    while (*p && isspace((unsigned char)*p)) p++;
    const char *begin = p;
    while (*p && !isspace((unsigned char)*p)) p++;
    if (p > begin) av_push(&words, av_format("%.*s", (int)(p - begin), begin));
  }
  return words;
}

static const char *join(const Words *words, const char *separator) {
  const char *out = "";
  for (int k = 0; k < words->len; k++) out = av_format("%s%s%s", out, k > 0 ? separator : "", words->items[k]);
  return out;
}

// The calls of one turn as text: "read a.txt; read b.txt".
static const char *show(const Calls *calls) {
  Words parts = {0};
  for (int c = 0; c < calls->len; c++) av_push(&parts, join(&calls->items[c], " "));
  return join(&parts, "; ");
}

// The value of a word of one to six digits, or -1 if it is anything else.
static int number(const char *word) {
  const size_t size = strlen(word);
  if (size == 0 || size > 6) return -1;
  int value = 0;
  for (const char *ch = word; *ch; ch++) {
    if (*ch < '0' || *ch > '9') return -1;
    value = value * 10 + (*ch - '0');
  }
  return value;
}

// Replace a placeholder: "$2" stands for the second word of the last results, "?" if there is none.
static const char *fill(const char *word, const Words *seen) {
  if (strlen(word) == 2 && word[0] == '$' && word[1] >= '1' && word[1] <= '9') {
    const int k = word[1] - '1';
    return k < seen->len ? seen->items[k] : "?";
  }
  return word;
}

// A rule as one line of text, for the rules table.
static const char *describe(const Rule *rule) {
  const char *when = av_format("after %s", rule->after);
  if (rule->has[0] != '\0') when = av_format("%s with %s", when, rule->has);
  if (rule->calls.len == 0) return av_format("%s: answer %s", when, rule->answer);
  return av_format("%s: %s", when, show(&rule->calls));
}

// The stand-in for a language model: the number of the first rule that fits what came last, or -1.
// `after` is "user" or the tool whose result came last, and `seen` the words of the last results.
static int scripted_model(const Rule *rules, int count, const char *after, const Words *seen) {
  for (int k = 0; k < count; k++) {
    const Rule *rule = &rules[k];
    if (strcmp(rule->after, after) == 0 && (rule->has[0] == '\0' || av_strs_contains(seen, rule->has))) return k;
  }
  return -1;
}

// A few named files, and the tools that work on them.
typedef struct {
  const char **names;
  const char **contents;
  int files;
  AvGrid *table;
} Environment;

static Environment new_environment(AvTracer *t, const char **names, const char **contents, int files) {
  const char **labels = AV_NEW(const char *, files);
  for (int f = 0; f < files; f++) labels[f] = av_format("%s: %s", names[f], contents[f]);
  static const char *const columns[] = {"hits", "reads"};
  return (Environment){names, contents, files, av_table(t, "files", labels, files, columns, 2)};
}

// Execute one tool call and return its result as text.
static const char *run_tool(Environment *env, const Words *call) {
  const char *tool = call->items[0];
  if (strcmp(tool, "search") == 0 && call->len == 2) {  // the names of the files that hold the word
    Words found = {0};
    for (int f = 0; f < env->files; f++) {
      const Words words = split(env->contents[f]);
      if (av_strs_contains(&words, call->items[1])) {
        av_grid_set(env->table, f, HITS, av_grid_value(env->table, f, HITS) + 1);
        av_push(&found, env->names[f]);
      }
    }
    return found.len == 0 ? "no match" : join(&found, " ");
  }
  if (strcmp(tool, "read") == 0 && call->len == 2) {  // the whole of one file
    for (int f = 0; f < env->files; f++) {
      if (strcmp(env->names[f], call->items[1]) == 0) {
        av_grid_set(env->table, f, READS, av_grid_value(env->table, f, READS) + 1);
        return env->contents[f];
      }
    }
    return "no such file";
  }
  if (strcmp(tool, "add") == 0 && call->len == 3) {  // the sum of two numbers
    const int a = number(call->items[1]);
    const int b = number(call->items[2]);
    return a >= 0 && b >= 0 ? av_format("%d", a + b) : "not a number";
  }
  return "no such tool";
}

// Every message so far, in order. The whole of it is the context of the next model call.
typedef struct {
  AvTracer *t;
  AvGrid *table;
  int messages;
  int context;  // tokens in the transcript
} Transcript;

static Transcript new_transcript(AvTracer *t) {
  static const char *const no_rows[1] = {NULL};
  static const char *const columns[] = {"role", "tokens", "context"};
  return (Transcript){t, av_table(t, "transcript", no_rows, 0, columns, 3), 0, 0};
}

// Append a message and return its row.
static int add_message(Transcript *transcript, const char *role, const char *content) {
  transcript->messages++;
  const int row = av_grid_add_row(transcript->table, av_format("%d: %s", transcript->messages, content));
  av_grid_set_text(transcript->table, row, ROLE, role);
  av_grid_mark(transcript->table, row, ROLE,
               strcmp(role, "user") == 0 ? "target" : strcmp(role, "model") == 0 ? "active" : "visited");
  const int tokens = split(content).len;
  av_grid_set(transcript->table, row, TOKENS, tokens);
  transcript->context += tokens;
  av_grid_set(transcript->table, row, CONTEXT, transcript->context);
  av_set(transcript->t, "context tokens", av_int(transcript->context));
  return row;
}

// Run the loop on one task. The outcome says why it stopped, the answer ("" if there is none) and the
// number of turns.
static Outcome agent_loop(AvTracer *t, const char *task, const char **names, const char **contents, int files,
                          const Rule *rules, int rule_count, int max_turns, int repeat_limit) {
  Environment env = new_environment(t, names, contents, files);
  const char **descriptions = AV_NEW(const char *, rule_count);
  for (int k = 0; k < rule_count; k++) descriptions[k] = describe(&rules[k]);
  static const char *const fired_column[] = {"fired"};
  AvGrid *rule_table = av_table(t, "rules", descriptions, rule_count, fired_column, 1);
  Transcript transcript = new_transcript(t);
  add_message(&transcript, "user", task);
  const char *after = "user";  // what the model is answering: the user, or the tool whose result came last
  Words seen = split(task);    // the words of the last results
  int turns = 0;
  int read = 0;                // tokens the model has read over all its calls
  const char *previous = "";   // the calls and results of the turn before
  int repeats = 0;
  while (true) {
    if (turns == max_turns) {
      av_notef(t, "The turn limit of %d is reached: the harness stops the loop without an answer", max_turns);
      return (Outcome){"max turns", "", turns};
    }
    turns++;
    av_set(t, "turn", av_int(turns));
    read += transcript.context;  // every call reads the whole transcript again
    av_set(t, "tokens read", av_int(read));
    const int k = scripted_model(rules, rule_count, after, &seen);
    if (k >= 0) av_grid_set(rule_table, k, FIRED, av_grid_value(rule_table, k, FIRED) + 1);
    if (k < 0 || rules[k].calls.len == 0) {  // no tool call: this is the answer, and the loop ends
      const char *answer = "I do not know";
      if (k >= 0) {
        Words words = split(rules[k].answer);
        for (int w = 0; w < words.len; w++) words.items[w] = fill(words.items[w], &seen);
        answer = join(&words, " ");
      }
      const int row = add_message(&transcript, "model", answer);
      av_grid_mark(transcript.table, row, ROLE, "done");
      return (Outcome){"answered", answer, turns};
    }
    Calls calls = {0};
    for (int c = 0; c < rules[k].calls.len; c++) {
      const Words *template = &rules[k].calls.items[c];
      Words call = {0};
      for (int w = 0; w < template->len; w++) av_push(&call, fill(template->items[w], &seen));
      av_push(&calls, call);
    }
    add_message(&transcript, "model", show(&calls));
    if (calls.len > 1) {
      av_notef(t,
               "One turn asks for %d tool calls that do not depend on each other: the harness may run them at the same "
               "time",
               calls.len);
    }
    Words results = {0};
    int row = 0;
    for (int c = 0; c < calls.len; c++) {
      const char *result = run_tool(&env, &calls.items[c]);
      row = add_message(&transcript, "tool", result);
      av_push(&results, result);
    }
    const char *outcome = av_format("%s => %s", show(&calls), join(&results, "; "));
    repeats = strcmp(outcome, previous) == 0 ? repeats + 1 : 1;
    previous = outcome;
    if (repeats == repeat_limit) {
      av_grid_mark(transcript.table, row, ROLE, "rejected");
      av_notef(t, "The same call has returned the same result %d times in a row: the repeat detector stops the loop",
               repeats);
      return (Outcome){"doom loop", "", turns};
    }
    after = av_last(&calls).items[0];
    seen = split(join(&results, " "));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "User");
  av_legend(t, "active", "Model");
  av_legend(t, "visited", "Tool result");
  av_legend(t, "done", "Final answer");
  av_legend(t, "rejected", "Loop stopped");
  const AvJson *file_list = av_get(input, "files");
  const int files = av_len(file_list);
  const char **names = AV_NEW(const char *, files);
  const char **contents = AV_NEW(const char *, files);
  for (int f = 0; f < files; f++) {
    names[f] = av_at_str(av_at(file_list, f), 0);
    contents[f] = av_at_str(av_at(file_list, f), 1);
  }
  const AvJson *rule_list = av_get(input, "rules");
  const int rule_count = av_len(rule_list);
  Rule *rules = AV_NEW(Rule, rule_count);
  for (int k = 0; k < rule_count; k++) {
    const AvJson *item = av_at(rule_list, k);
    rules[k].after = av_get_str(item, "after");
    rules[k].has = av_get_str(item, "has");
    rules[k].answer = av_get_str(item, "answer");
    const AvJson *calls = av_get(item, "calls");
    for (int c = 0; c < av_len(calls); c++) {
      const AvJson *call = av_at(calls, c);
      Words words = {0};
      for (int w = 0; w < av_len(call); w++) av_push(&words, av_at_str(call, w));
      av_push(&rules[k].calls, words);
    }
  }
  agent_loop(t, av_get_str(input, "task"), names, contents, files, rules, rule_count,
             (int)av_get_int(input, "max_turns"), (int)av_get_int(input, "repeat_limit"));
}

ALGOVIZ_TOPIC("agents/agent-loop", run);
