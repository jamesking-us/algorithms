// Speculative decoding: a small draft model guesses the next k tokens, the large target model checks
// all of them in one pass and keeps the longest run it agrees with, then adds one token of its own.
// The text is exactly what the target would have written alone, in fewer target passes when the
// draft guesses well.
//
// Both models are scripted stand-ins: each is a table from the last few tokens to the next one.
#include <string.h>

#include "algoviz/topic.h"

static const char *const END = "<end>";
enum { TARGET_ORDER = 4 };  // the target looks at up to this many tokens back
enum { DRAFT_ORDER = 1 };   // the draft only at the last one

static const char *const NO_ROWS[] = {""};

// A table from the last few tokens, joined by spaces, to the next token.
typedef struct {
  int count;
  const char **keys;
  const char **values;
} Table;

typedef struct {
  AvStrs text;
  int target_passes;
  int draft_passes;
} Outcome;

// The entry for `key`, or NULL if there is none. A later entry with the same key replaces an earlier one.
static const char *table_find(const Table *table, const char *key) {
  const char *found = NULL;
  for (int i = 0; i < table->count; i++) {
    if (strcmp(table->keys[i], key) == 0) found = table->values[i];
  }
  return found;
}

// The next token after `context`: the entry for its longest listed ending, at most `order` tokens long.
static const char *scripted_model(const Table *table, int order, const AvStrs *context) {
  const int size = context->len;
  for (int length = order < size ? order : size; length > 0; length--) {
    const char *key = "";
    for (int i = size - length; i < size; i++) {
      key = key[0] != '\0' ? av_format("%s %s", key, context->items[i]) : context->items[i];
    }
    const char *found = table_find(table, key);
    if (found != NULL) return found;
  }
  return END;
}

static AvStrs copy_strs(const AvStrs *words) {
  AvStrs copy = {0};
  for (int i = 0; i < words->len; i++) av_push(&copy, words->items[i]);
  return copy;
}

// The words of `words` from index `from` on.
static AvStrs tail_of(const AvStrs *words, int from) {
  AvStrs tail = {0};
  for (int i = from; i < words->len; i++) av_push(&tail, words->items[i]);
  return tail;
}

// What the target writes by itself: one pass per token.
static AvStrs plain_decoding(const Table *target, const AvStrs *prompt, int limit) {
  AvStrs text = copy_strs(prompt);
  while (text.len - prompt->len < limit) {
    const char *token = scripted_model(target, TARGET_ORDER, &text);
    if (strcmp(token, END) == 0) break;
    av_push(&text, token);
  }
  return tail_of(&text, prompt->len);
}

// Write up to `limit` tokens after the prompt. Returns the tokens, the target passes and the draft passes.
static Outcome speculative_decoding(const Table *target, const Table *draft, const AvStrs *prompt, int k, int limit,
                                    int target_cost, int draft_cost, AvGrid *rounds, AvGrid *output, AvPlot *chart,
                                    AvTracer *t) {
  AvStrs text = copy_strs(prompt);
  int written = 0;
  int target_passes = 0;
  int draft_passes = 0;
  int wasted = 0;
  bool finished = false;
  while (written < limit && !finished) {
    // The draft model writes k tokens, one cheap pass each.
    AvStrs guesses = {0};
    AvStrs ahead = copy_strs(&text);  // the text with the guesses so far
    const int row = av_grid_add_row(rounds, av_format("draft %d", target_passes + 1));
    while (guesses.len < k) {
      const char *guess = scripted_model(draft, DRAFT_ORDER, &ahead);
      draft_passes++;
      if (strcmp(guess, END) == 0) break;  // the draft has nothing to propose; whether the text ends here is for the target to say
      av_push(&guesses, guess);
      av_push(&ahead, guess);
      av_grid_set_text(rounds, row, guesses.len - 1, guess);
    }
    av_set(t, "draft passes", av_int(draft_passes));

    // One target pass gives the target's own choice after the text and after each guess.
    const int count = guesses.len;
    AvStrs choices = {0};
    AvStrs context = copy_strs(&text);
    for (int i = 0; i <= count; i++) {
      av_push(&choices, scripted_model(target, TARGET_ORDER, &context));
      if (i < count) av_push(&context, guesses.items[i]);
    }
    target_passes++;
    av_set(t, "target passes", av_int(target_passes));
    const int check = av_grid_add_row(rounds, av_format("target %d", target_passes));
    int accepted = 0;
    while (accepted < count && strcmp(guesses.items[accepted], choices.items[accepted]) == 0) {
      av_grid_set_text(rounds, check, accepted, choices.items[accepted]);
      av_grid_mark(rounds, row, accepted, "done");
      accepted++;
    }
    for (int i = accepted; i < count; i++) av_grid_mark(rounds, row, i, "rejected");
    wasted += count - accepted;
    av_grid_set_text(rounds, check, accepted, choices.items[accepted]);
    av_grid_mark(rounds, check, accepted, "target");

    // Keep the agreed guesses, then the target's own token: a correction, or one more token for free.
    for (int i = 0; i <= accepted; i++) {
      const char *token = i < accepted ? guesses.items[i] : choices.items[accepted];
      if (strcmp(token, END) == 0 || written == limit) {
        finished = true;
        break;
      }
      av_push(&text, token);
      av_grid_set_text(output, 0, written, token);
      av_grid_mark(output, 0, written, i < accepted ? "done" : "target");
      written++;
    }
    av_set(t, "tokens written", av_int(written));
    av_set(t, "guesses thrown away", av_int(wasted));
    av_plot_add(chart, "plain decoding", written, written);
    av_plot_add(chart, "speculative", written, target_passes);
  }
  av_set(t, "cost", av_int(target_passes * target_cost + draft_passes * draft_cost));
  Outcome outcome = {tail_of(&text, prompt->len), target_passes, draft_passes};
  return outcome;
}

static Table table_of(const AvJson *spec) {
  Table table = {spec->count, spec->keys, AV_NEW(const char *, spec->count > 0 ? spec->count : 1)};
  for (int i = 0; i < spec->count; i++) table.values[i] = av_as_str(spec->items[i]);
  return table;
}

static const char **numbered(int count) {
  const char **labels = AV_NEW(const char *, count > 0 ? count : 1);
  for (int i = 0; i < count; i++) labels[i] = av_format("%d", i + 1);
  return labels;
}

// The whitespace-separated words of a text.
static AvStrs words_of(const char *text) {
  AvStrs words = {0};
  const char *start = NULL;
  for (const char *p = text;; p++) {
    const bool space = *p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\v' || *p == '\f';
    if (!space && *p != '\0') {
      if (start == NULL) start = p;
    } else {
      if (start != NULL) {
        av_push(&words, av_format("%.*s", (int)(p - start), start));
        start = NULL;
      }
      if (*p == '\0') break;
    }
  }
  return words;
}

static bool same_words(const AvStrs *a, const AvStrs *b) {
  if (a->len != b->len) return false;
  for (int i = 0; i < a->len; i++) {
    if (strcmp(a->items[i], b->items[i]) != 0) return false;
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Guess the target agrees with");
  av_legend(t, "rejected", "Guess thrown away");
  av_legend(t, "target", "The target's own token");
  const AvStrs prompt = words_of(av_get_str(input, "prompt"));
  const int k = (int)av_get_int(input, "k");
  const int limit = (int)av_get_int(input, "max_tokens");
  const int target_cost = (int)av_get_int(av_get(input, "costs"), "target");
  const int draft_cost = (int)av_get_int(av_get(input, "costs"), "draft");
  const Table target = table_of(av_get(input, "target"));
  const Table draft = table_of(av_get(input, "draft"));
  AvGrid *rounds = av_table(t, "rounds", NO_ROWS, 0, numbered(k + 1), k + 1);
  static const char *const TOKEN_ROW[] = {"token"};
  AvGrid *output = av_table(t, "output", TOKEN_ROW, 1, numbered(limit), limit);
  static const char *const SERIES[] = {"plain decoding", "speculative"};
  AvPlot *chart = av_plot(t, "target passes", SERIES, 2, "tokens written", "target passes");
  av_set(t, "k", av_int(k));
  const Outcome outcome =
      speculative_decoding(&target, &draft, &prompt, k, limit, target_cost, draft_cost, rounds, output, chart, t);
  const AvStrs plain = plain_decoding(&target, &prompt, limit);
  // Plain decoding also needs the pass that says "stop here" when the text ends before the limit.
  const int plain_passes = plain.len + (plain.len < limit ? 1 : 0);
  av_set(t, "cost of plain decoding", av_int(plain_passes * target_cost));
  const char *same = same_words(&outcome.text, &plain) ? "The same text as" : "A different text from";
  av_notef(t, "%s plain decoding. Target passes: %d instead of %d. Draft passes: %d", same, outcome.target_passes,
           plain_passes, outcome.draft_passes);
}

ALGOVIZ_TOPIC("language-models/speculative-decoding", run);
