// Coverage-guided fuzzing: feed a program inputs made by small random changes to earlier inputs, and
// watch which branches each run reaches. An input that reaches a branch no earlier input reached is kept
// in the corpus and mutated further, so the fuzzer climbs through nested checks one at a time instead of
// having to guess them all at once. The target is a stand-in for a parser: a chain of checks on the bytes
// of its input, with a bug behind the last one.
#include <stdint.h>

#include "algoviz/topic.h"

enum { SHOWN = 5 };  // how many runs are shown in full before the trace skips to the ones that find something

// One check of the program under test: the bytes from `at` on must equal `text`.
typedef struct {
  int at;
  const char *text;
} Check;

// The program under test. Each check compares some bytes of the input with a constant and is only
// reached if the one before it passed. Return how many passed; all of them means the bug.
static int checks_passed(const char *data, const Check *checks, int nchecks) {
  int passed = 0;
  for (int k = 0; k < nchecks; k++) {
    if (strncmp(data + checks[k].at, checks[k].text, strlen(checks[k].text)) != 0) {
      break;
    }
    passed++;
  }
  return passed;
}

// Change the input in one place: one byte to a random value or, if there is a dictionary, half of the
// time a whole dictionary word written over the bytes at a random position.
static void mutate(AvText *trial, const char *alphabet, const AvStrs *dictionary, AvPrng *prng) {
  int at = 0;
  if (dictionary->len > 0 && av_prng_next_int(prng, 2) == 1) {
    const char *word = dictionary->items[av_prng_next_int(prng, dictionary->len)];
    const int length = (int)strlen(word);
    at = av_prng_next_int(prng, av_text_size(trial) - length + 1);
    av_text_splice(trial, at, length, word);
  } else {
    at = av_prng_next_int(prng, av_text_size(trial));
    const char value = alphabet[av_prng_next_int(prng, (int)strlen(alphabet))];
    av_text_set(trial, at, value);
  }
  av_text_mark(trial, at, "active");
}

// Add an input to the table of the corpus: its bytes, with those that pass a check marked, and the run
// that made it.
static void show_in_corpus(AvGrid *kept, const char *data, const Check *checks, int execution, int passed) {
  const int size = (int)strlen(data);
  const int row = av_grid_add_row(kept, av_format("%d", av_grid_rows(kept) + 1));
  for (int i = 0; i < size; i++) {
    av_grid_set_text(kept, row, i, av_format("%c", data[i]));
  }
  av_grid_set(kept, row, size, execution);
  for (int k = 0; k < passed; k++) {
    const Check *check = &checks[k];
    for (int i = check->at; i < check->at + (int)strlen(check->text); i++) {
      av_grid_mark(kept, row, i, "done");
    }
  }
}

typedef struct {
  int runs;     // how many runs were made
  int deepest;  // the deepest check passed
  AvStrs corpus;
} Outcome;

// Run the program on up to `budget` mutated inputs, stopping at the bug. Without guidance the corpus
// never grows.
static Outcome fuzz(const char *first, const Check *checks, int nchecks, const char *alphabet,
                    const AvStrs *dictionary, bool guided, int budget, AvPrng *prng, AvText *trial, AvGrid *coverage,
                    AvGrid *kept, AvTracer *t) {
  const int size = (int)strlen(first);
  const int bug = nchecks;
  AvStrs corpus = {0};
  av_push(&corpus, first);
  int deepest = checks_passed(first, checks, nchecks);
  show_in_corpus(kept, first, checks, 0, deepest);
  for (int branch = 0; branch <= deepest; branch++) {
    av_grid_set(coverage, 0, branch, 0);
    av_grid_mark(coverage, 0, branch, "done");
  }
  for (int execution = 1; execution <= budget; execution++) {
    if (deepest == bug) {
      return (Outcome){execution - 1, deepest, corpus};
    }
    const bool skipping = execution > SHOWN;
    if (execution == SHOWN + 1) {
      av_note(t,
              "Most runs reach nothing new and are thrown away. From here on only the runs that reach a "
              "new branch are shown");
    }
    if (skipping) {
      av_pause(t);
    }
    const char *parent = corpus.items[av_prng_next_int(prng, corpus.len)];
    av_text_splice(trial, 0, size, parent);
    mutate(trial, alphabet, dictionary, prng);
    const char *child = av_strdup(av_text_str(trial));
    const int passed = checks_passed(child, checks, nchecks);
    av_set(t, "checks this run passed", av_int(passed));
    if (passed > deepest) {  // this run reached a branch that no run before it did
      if (skipping) {
        av_resume(t);
        av_text_splice(trial, 0, size, child);  // show what the skipped steps arrived at
        av_set(t, "checks this run passed", av_int(passed));
      }
      av_set(t, "runs", av_int(execution));
      for (int branch = deepest + 1; branch <= passed; branch++) {
        av_grid_set(coverage, 0, branch, execution);
        av_grid_mark(coverage, 0, branch, "done");
      }
      deepest = passed;
      if (guided) {
        av_push(&corpus, child);
        show_in_corpus(kept, child, checks, execution, passed);
      }
    }
    av_resume(t);
  }
  av_set(t, "runs", av_int(budget));
  return (Outcome){budget, deepest, corpus};
}

// A check as a column heading: "[0]=c" for one byte, "[1..3]=afe" for several.
static const char *describe(const Check *check) {
  const int length = (int)strlen(check->text);
  if (length == 1) {
    return av_format("[%d]=%s", check->at, check->text);
  }
  return av_format("[%d..%d]=%s", check->at, check->at + length - 1, check->text);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Check passed");
  av_legend(t, "active", "Mutated");
  const char *first = av_get_str(input, "first_input");
  const AvJson *check_specs = av_get(input, "checks");
  const int nchecks = av_len(check_specs);
  Check *checks = AV_NEW(Check, nchecks + 1);
  for (int k = 0; k < nchecks; k++) {
    const AvJson *check = av_at(check_specs, k);
    checks[k] = (Check){(int)av_get_int(check, "at"), av_get_str(check, "text")};
  }
  AvStrs dictionary = {0};
  const AvJson *words = av_get(input, "dictionary");
  for (int k = 0; k < av_len(words); k++) {
    av_push(&dictionary, av_at_str(words, k));
  }
  const bool guided = av_get_bool(input, "guided");
  const int budget = (int)av_get_int(input, "budget");
  AvText *trial = av_text(t, "input", first);
  const char **branches = AV_NEW(const char *, nchecks + 1);
  branches[0] = "start";
  for (int k = 0; k < nchecks; k++) {
    branches[k + 1] = describe(&checks[k]);
  }
  const char *coverage_rows[] = {"first reached by run"};
  AvGrid *coverage = av_table(t, "coverage", coverage_rows, 1, branches, nchecks + 1);
  const int size = (int)strlen(first);
  const char **columns = AV_NEW(const char *, size + 1);
  for (int i = 0; i < size; i++) {
    columns[i] = av_format("byte %d", i);
  }
  columns[size] = "made by run";
  static const char *const no_rows[] = {""};
  AvGrid *kept = av_table(t, "corpus", no_rows, 0, columns, size + 1);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const Outcome found = fuzz(first, checks, nchecks, av_get_str(input, "alphabet"), &dictionary, guided, budget, &prng,
                             trial, coverage, kept, t);
  const int deepest = found.deepest;
  if (deepest == nchecks) {
    av_notef(t, "Run %d passes every check and reaches the bug. The corpus holds %d input%s", found.runs,
             found.corpus.len, found.corpus.len > 1 ? "s" : "");
  } else if (!guided) {
    av_notef(t,
             "%d runs, and check %d never passed. Without coverage feedback every run starts again from the first "
             "input, so a byte that was right is never kept",
             budget, deepest + 1);
  } else if (strlen(checks[deepest].text) > 1) {
    av_notef(t,
             "%d runs, and check %d never passed. It compares %d bytes at once: getting one of them right reaches no "
             "new branch, so nothing is kept to build on",
             budget, deepest + 1, (int)strlen(checks[deepest].text));
  } else {
    av_notef(t, "The budget of %d runs is spent before check %d passed", budget, deepest + 1);
  }
}

ALGOVIZ_TOPIC("developer-tools/coverage-guided-fuzzing", run);
