// Dining philosophers: n philosophers sit at a round table with a fork between each pair, and a
// philosopher needs both neighbouring forks to eat. If each picks up the left fork and then waits
// for the right one, all of them can end up holding one fork and waiting for ever: a deadlock.
// Two fixes: take the lower-numbered fork first (resource ordering), or have a waiter who lets at
// most n - 1 philosophers sit down at once. A seeded scheduler runs one philosopher's step at a time.
#include "algoviz/topic.h"

typedef enum { THINKING, HUNGRY, HAS_FIRST, EATING, DONE } At;
enum { MAX_STEPS = 300 };  // the scheduler stops here even if some philosopher has not finished

// Philosopher i is node i of the graph and fork j is node n + j. Fork i lies on philosopher
// i's left and fork i + 1 (mod n) on the right.
typedef struct {
  AvGraph *g;
  int n;
  const char *strategy;
  int meals;
  AvPrng prng;
  AvTracer *t;
  At *at;
  int *eaten;
  int *holder;  // who holds each fork, -1 if it is on the table
  int seated;   // for the waiter: how many philosophers are at the table
} Table;

static bool strategy_is(const Table *table, const char *strategy) { return strcmp(table->strategy, strategy) == 0; }

static Table *new_table(AvGraph *g, const char *strategy, int meals, uint64_t seed, AvTracer *t) {
  Table *table = AV_NEW(Table, 1);
  table->g = g;
  table->n = av_graph_size(g) / 2;
  table->strategy = strategy;
  table->meals = meals;
  table->prng = av_prng(seed);
  table->t = t;
  table->at = AV_NEW(At, table->n);  // zeroed: THINKING
  table->eaten = AV_NEW(int, table->n);
  table->holder = AV_NEW(int, table->n);
  for (int i = 0; i < table->n; i++) table->holder[i] = -1;
  for (int i = 0; i < table->n; i++) av_graph_set_value(g, i, 0);
  return table;
}

// The fork philosopher i picks up first, and the one second.
static void forks(const Table *table, int i, int *first, int *second) {
  const int left = i;
  const int right = (i + 1) % table->n;
  if (strategy_is(table, "ordered") && right < left) {  // always the lower-numbered fork first
    *first = right;
    *second = left;
    return;
  }
  *first = left;
  *second = right;
}

// The fork philosopher i is waiting for, or -1.
static int wanted(const Table *table, int i) {
  int first, second;
  forks(table, i, &first, &second);
  if (table->at[i] == HUNGRY) return first;
  if (table->at[i] == HAS_FIRST) return second;
  return -1;
}

static bool can_move(const Table *table, int i) {
  if (table->at[i] == DONE) return false;
  if (table->at[i] == THINKING) return !strategy_is(table, "waiter") || table->seated < table->n - 1;
  const int fork = wanted(table, i);
  return fork < 0 || table->holder[fork] < 0;
}

// Philosopher i takes one step of: sit down hungry, pick up a fork, pick up the other,
// finish eating and put both down.
static void take_step(Table *table, int i) {
  AvGraph *g = table->g;
  const int n = table->n;
  int first, second;
  forks(table, i, &first, &second);
  At *at = &table->at[i];
  if (*at == THINKING) {
    if (strategy_is(table, "waiter")) {
      table->seated++;
      av_set(table->t, "seated", av_int(table->seated));
    }
    *at = HUNGRY;
    av_graph_mark_node(g, i, "frontier");
    av_graph_mark_edge(g, i, n + first, "active");
  } else if (*at == HUNGRY) {
    table->holder[first] = i;
    av_graph_mark_edge(g, i, n + first, "path");
    *at = HAS_FIRST;
    av_graph_mark_edge(g, i, n + second, "active");
  } else if (*at == HAS_FIRST) {
    table->holder[second] = i;
    av_graph_mark_edge(g, i, n + second, "path");
    *at = EATING;
    av_graph_mark_node(g, i, "done");
  } else {  // eating: finish, and put both forks down
    table->holder[first] = -1;
    table->holder[second] = -1;
    av_graph_mark_edge(g, i, n + first, "idle");
    av_graph_mark_edge(g, i, n + second, "idle");
    table->eaten[i]++;
    av_graph_set_value(g, i, table->eaten[i]);
    if (strategy_is(table, "waiter")) {
      table->seated--;
      av_set(table->t, "seated", av_int(table->seated));
    }
    *at = table->eaten[i] == table->meals ? DONE : THINKING;
    av_graph_mark_node(g, i, *at == DONE ? "visited" : "idle");
  }
}

// Nobody can move: mark the forks everyone is waiting for.
static void deadlock(Table *table, const AvInts *hungry) {
  for (int k = 0; k < hungry->len; k++) {
    const int i = hungry->items[k];
    const int fork = wanted(table, i);
    if (fork >= 0) av_graph_mark_edge(table->g, i, table->n + fork, "pivot");
  }
  av_note(table->t, "Deadlock: every philosopher holds one fork and waits for a fork another one holds");
}

// Run until everyone has eaten their meals. Return false if they deadlock.
static bool dine(Table *table) {
  for (int step = 0; step < MAX_STEPS; step++) {
    AvInts hungry = {0};
    for (int i = 0; i < table->n; i++) {
      if (table->at[i] != DONE) av_push(&hungry, i);
    }
    if (hungry.len == 0) {
      av_notef(table->t, "Every philosopher has eaten %d times", table->meals);
      return true;
    }
    AvInts ready = {0};
    for (int k = 0; k < hungry.len; k++) {
      if (can_move(table, hungry.items[k])) av_push(&ready, hungry.items[k]);
    }
    if (ready.len == 0) {
      deadlock(table, &hungry);
      return false;
    }
    take_step(table, ready.items[av_prng_next_int(&table->prng, ready.len)]);
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Hungry");
  av_legend(t, "done", "Eating");
  av_legend(t, "visited", "Finished");
  av_legend(t, "active", "Reaching for");
  av_legend(t, "path", "Holding");
  av_legend(t, "pivot", "Waiting for ever");
  AvGraph *g = av_graph(t, "table", av_get(input, "table"), NULL);
  Table *table = new_table(g, av_get_str(input, "strategy"), (int)av_get_int(input, "meals"),
                           (uint64_t)av_get_int(input, "seed"), t);
  dine(table);
}

ALGOVIZ_TOPIC("systems/dining-philosophers", run);
