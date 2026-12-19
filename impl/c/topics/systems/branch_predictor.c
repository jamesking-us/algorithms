// Branch predictors: guess whether each conditional branch will be taken before it is known, and count
// the wrong guesses. Four predictors see the same branches: always-taken; one bit per table entry (what
// the branch did last time); a two-bit saturating counter per entry (which takes two surprises to change
// its mind); and two-bit counters indexed by the last two outcomes of all branches (global history).
#include "algoviz/topic.h"

enum { SLOTS = 4 };  // entries in a table: a branch at address pc uses entry pc mod 4, and two history bits make 4 patterns
enum { ALWAYS, ONE_BIT, TWO_BIT, HISTORY };  // rows of the predictors table
static const char *const names[] = {"always taken", "one-bit", "two-bit", "history"};
enum { MISSES = SLOTS };  // the column of wrong guesses

typedef struct {
  int pc;
  bool taken;
} Branch;
typedef AV_VEC(Branch) Trace;

// The branches a small program executes, as (address, taken) pairs. Each round every branch runs once, in order.
// A branch with a pattern such as "TTTN" (a loop of four trips) repeats it for ever; a branch with a percentage
// is taken at random that often.
static Trace branch_trace(const AvJson *branches, int rounds, AvPrng *prng) {
  Trace trace = {0};
  for (int r = 0; r < rounds; r++) {
    for (int k = 0; k < av_len(branches); k++) {
      const AvJson *branch = av_at(branches, k);
      bool taken;
      if (av_has(branch, "pattern")) {
        const char *pattern = av_get_str(branch, "pattern");
        taken = pattern[(size_t)r % strlen(pattern)] == 'T';
      } else {
        const int roll = av_prng_next_int(prng, 100);
        taken = roll < av_get_int(branch, "percent");
      }
      av_push(&trace, (Branch){(int)av_get_int(branch, "pc"), taken});
    }
  }
  return trace;
}

// A two-bit saturating counter after one more outcome: up for taken, down for not, staying within 0 to 3.
static int counted(int counter, bool taken) {
  if (taken) return counter < 3 ? counter + 1 : 3;
  return counter > 0 ? counter - 1 : 0;
}

typedef struct {
  AvGrid *table;
  int history;  // the last two outcomes as a number: older outcome in the high bit, taken = 1
  int misses[4];
} Predictors;

static void init_predictors(Predictors *p, AvGrid *table) {
  p->table = table;
  p->history = 0;
  for (int row = 0; row < 4; row++) p->misses[row] = 0;
  for (int slot = 0; slot < SLOTS; slot++) {
    av_grid_set(table, ONE_BIT, slot, 0);  // "not taken last time"
    av_grid_set(table, TWO_BIT, slot, 1);  // weakly not taken
    av_grid_set(table, HISTORY, slot, 1);
  }
  for (int row = 0; row < 4; row++) {
    av_grid_set(table, row, MISSES, 0);
  }
}

// Every predictor guesses the branch at `pc`, then learns the outcome.
static void branch(Predictors *p, int pc, bool taken) {
  AvGrid *table = p->table;
  const int slot = pc % SLOTS;
  const int last = av_grid_get(table, ONE_BIT, slot);
  const int counter = av_grid_get(table, TWO_BIT, slot);
  const int by_history = av_grid_get(table, HISTORY, p->history);
  const bool guesses[4] = {true, last == 1, counter >= 2, by_history >= 2};
  for (int row = 0; row < 4; row++) {
    if (guesses[row] != taken) {
      p->misses[row]++;
      av_grid_set(table, row, MISSES, p->misses[row]);
    }
  }
  if ((last == 1) != taken) {
    av_grid_set(table, ONE_BIT, slot, taken ? 1 : 0);
  }
  if (counted(counter, taken) != counter) {
    av_grid_set(table, TWO_BIT, slot, counted(counter, taken));
  }
  if (counted(by_history, taken) != by_history) {
    av_grid_set(table, HISTORY, p->history, counted(by_history, taken));
  }
  p->history = (p->history * 2 + (taken ? 1 : 0)) % SLOTS;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const Trace trace = branch_trace(av_get(input, "branches"), (int)av_get_int(input, "rounds"), &prng);
  char *letters = AV_NEW(char, trace.len + 1);
  for (int k = 0; k < trace.len; k++) letters[k] = trace.items[k].taken ? 'T' : 'N';
  AvText *outcomes = av_text(t, "outcomes", letters);
  const char *columns[] = {"0 / NN", "1 / NT", "2 / TN", "3 / TT", "misses"};
  AvGrid *table = av_table(t, "predictors", names, 4, columns, 5);
  AvPlot *chart = av_plot(t, "accuracy", names, 4, "branches seen", "percent right");
  Predictors predictors;
  init_predictors(&predictors, table);
  int shown = -1;
  const int count = trace.len;
  for (int i = 0; i < count; i++) {
    const int pc = trace.items[i].pc;
    const bool taken = trace.items[i].taken;
    av_text_pointer(outcomes, "now", i);
    if (pc != shown) {
      shown = pc;
      av_set(t, "branch", av_str(av_format("address %d, entry %d", pc, pc % SLOTS)));
    }
    branch(&predictors, pc, taken);
    for (int row = 0; row < 4; row++) {
      av_plot_add(chart, names[row], i + 1, 100.0 * (i + 1 - predictors.misses[row]) / (i + 1));
    }
  }
  av_text_pointer(outcomes, "now", -1);
  const char *wrong = "";
  for (int row = 0; row < 4; row++) {
    wrong = av_format("%s%s%s %d", wrong, row > 0 ? ", " : "", names[row], predictors.misses[row]);
  }
  av_notef(t, "Wrong guesses out of %d: %s", count, wrong);
}

ALGOVIZ_TOPIC("systems/branch-predictor", run);
