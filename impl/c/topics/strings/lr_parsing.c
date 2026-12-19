// LR parsing: build the SLR(1) table of a grammar from its LR(0) item sets, then parse by shifting
// tokens onto a stack and reducing the top of the stack by a rule whenever the table says so.
#include "algoviz/topic.h"

// Capital letters are nonterminals; every other character is a terminal.
static bool is_nonterminal(char symbol) { return symbol >= 'A' && symbol <= 'Z'; }

// The position of a character in a string, or -1.
static int find(const char *s, char c) {
  const char *found = strchr(s, c);
  return c != '\0' && found != NULL ? (int)(found - s) : -1;
}

// Add a character to the end of a string that has room for it.
static void add_char(char *s, char c) {
  size_t n = strlen(s);
  s[n] = c;
  s[n + 1] = '\0';
}

// head -> body. A symbol is one character; only the start rule's head, such as E', has two.
typedef struct {
  const char *head;
  const char *body;
} Rule;

// A rule with a mark in its body that says how much of it has been read.
typedef struct {
  int rule;
  int dot;
} Item;

typedef AV_VEC(Item) Items;

// From a state, moving the dot over `symbol` leads to state `target`.
typedef struct {
  char symbol;
  int target;
} Move;

typedef AV_VEC(Move) Moves;

// The SLR(1) parsing table of a grammar.
//
// The grammar is given as rules with a non-empty body; the head of the first is the start symbol S.
// Rule 0, S' -> S, is added in front. A state is a set of items.
//
// action[state][terminal] is "s7" (shift and go to state 7), "r3" (reduce by rule 3), "acc" or ""
// (error); go_to[state][nonterminal] is a state or -1. A cell that would need two different actions is
// a conflict.
typedef struct {
  AvTracer *t;
  AV_VEC(Rule) rules;
  char terminals[130];
  char nonterminals[30];
  AV_VEC(const char **) action;
  AV_VEC(int *) go_to;
  int conflicts;
  AV_VEC(Items) states;
  AV_VEC(Items) kernels;
  AV_VEC(Moves) moves;  // from each state: (symbol, state it leads to)
  bool **follow;
  AvGrid *grid;
} Table;

static const char *rule_text(const Table *table, int rule) {
  return av_format("%s → %s", table->rules.items[rule].head, table->rules.items[rule].body);
}

static const char *item_text(const Table *table, Item item) {
  const Rule *rule = &table->rules.items[item.rule];
  return av_format("%s→%.*s·%s", rule->head, item.dot, rule->body, rule->body + item.dot);
}

static bool same_item(Item a, Item b) { return a.rule == b.rule && a.dot == b.dot; }

static bool has_item(const Items *items, Item item) {
  for (int k = 0; k < items->len; k++) {
    if (same_item(items->items[k], item)) return true;
  }
  return false;
}

// A dot before a nonterminal means one of its rules may start here: add each with the dot in front.
static Items closure(const Table *table, const Items *kernel) {
  Items items = {0};
  for (int k = 0; k < kernel->len; k++) av_push(&items, kernel->items[k]);
  for (int k = 0; k < items.len; k++) {
    const char *body = table->rules.items[items.items[k].rule].body;
    const int dot = items.items[k].dot;
    if (dot < (int)strlen(body) && is_nonterminal(body[dot])) {
      for (int r = 1; r < table->rules.len; r++) {
        if (table->rules.items[r].head[0] == body[dot] && !has_item(&items, (Item){r, 0})) {
          av_push(&items, (Item){r, 0});
        }
      }
    }
  }
  return items;
}

// The symbol after the dot of an item, or '\0' if the dot is at the end.
static char next_symbol(const Table *table, Item item) {
  const char *body = table->rules.items[item.rule].body;
  return item.dot < (int)strlen(body) ? body[item.dot] : '\0';
}

static int compare_items(const void *a, const void *b) {
  const Item *x = a;
  const Item *y = b;
  if (x->rule != y->rule) return x->rule < y->rule ? -1 : 1;
  return x->dot < y->dot ? -1 : x->dot > y->dot;
}

static bool same_items(const Items *a, const Items *b) {
  if (a->len != b->len) return false;
  for (int k = 0; k < a->len; k++) {
    if (!same_item(a->items[k], b->items[k])) return false;
  }
  return true;
}

// The LR(0) automaton: from each state, moving the dot over a symbol leads to another state.
static void build_states(Table *table) {
  Items start = {0};
  av_push(&start, (Item){0, 0});
  av_push(&table->kernels, start);
  av_push(&table->states, closure(table, &start));
  for (int k = 0; k < table->states.len; k++) {
    const Items items = table->states.items[k];
    char symbols[130] = "";
    for (int i = 0; i < items.len; i++) {
      const char symbol = next_symbol(table, items.items[i]);
      if (symbol != '\0' && find(symbols, symbol) < 0) add_char(symbols, symbol);
    }
    Moves moves = {0};
    for (const char *symbol = symbols; *symbol != '\0'; symbol++) {
      Items kernel = {0};
      for (int i = 0; i < items.len; i++) {
        if (next_symbol(table, items.items[i]) == *symbol) {
          av_push(&kernel, (Item){items.items[i].rule, items.items[i].dot + 1});
        }
      }
      av_sort(kernel.items, kernel.len, sizeof(Item), compare_items);
      int known = 0;
      while (known < table->kernels.len && !same_items(&table->kernels.items[known], &kernel)) known++;
      if (known == table->kernels.len) {
        av_push(&table->kernels, kernel);
        av_push(&table->states, closure(table, &kernel));
      }
      av_push(&moves, (Move){*symbol, known});
    }
    av_push(&table->moves, moves);
  }
}

static bool **bool_matrix(int rows, int cols) {
  bool **matrix = AV_NEW(bool *, rows);
  for (int r = 0; r < rows; r++) matrix[r] = AV_NEW(bool, cols);
  return matrix;
}

// follow[A][a]: terminal a can come directly after nonterminal A in some sentence.
//
// No rule has an empty body, so what a symbol can start with is simple: a terminal starts with
// itself, a nonterminal with whatever the first symbol of one of its rules starts with.
static bool **follow_sets(const Table *table) {
  const int count = (int)strlen(table->nonterminals);
  const int width = (int)strlen(table->terminals);
  bool **first = bool_matrix(count, width);
  bool changed = true;
  while (changed) {
    changed = false;
    for (int r = 1; r < table->rules.len; r++) {
      const int a = find(table->nonterminals, table->rules.items[r].head[0]);
      const char start = table->rules.items[r].body[0];
      for (int x = 0; x < width; x++) {
        const bool starts = is_nonterminal(start) ? first[find(table->nonterminals, start)][x] : start == table->terminals[x];
        if (starts && !first[a][x]) {
          first[a][x] = true;
          changed = true;
        }
      }
    }
  }
  bool **follow = bool_matrix(count, width);
  follow[0][width - 1] = true;  // the end of the input can follow the start symbol
  changed = true;
  while (changed) {
    changed = false;
    for (int r = 1; r < table->rules.len; r++) {
      const char *body = table->rules.items[r].body;
      const int length = (int)strlen(body);
      const int a = find(table->nonterminals, table->rules.items[r].head[0]);
      for (int k = 0; k < length; k++) {
        if (!is_nonterminal(body[k])) {
          continue;
        }
        const int b = find(table->nonterminals, body[k]);
        for (int x = 0; x < width; x++) {
          bool after;
          if (k + 1 == length) {
            after = follow[a][x];
          } else if (is_nonterminal(body[k + 1])) {
            after = first[find(table->nonterminals, body[k + 1])][x];
          } else {
            after = body[k + 1] == table->terminals[x];
          }
          if (after && !follow[b][x]) {
            follow[b][x] = true;
            changed = true;
          }
        }
      }
    }
  }
  return follow;
}

static Table *new_table(const Rule *grammar, int count, AvTracer *t) {
  Table *table = AV_NEW(Table, 1);
  table->t = t;
  av_push(&table->rules, (Rule){av_format("%s'", grammar[0].head), grammar[0].head});
  for (int r = 0; r < count; r++) {
    const Rule *rule = &grammar[r];
    if (strlen(rule->head) != 1 || !is_nonterminal(rule->head[0])) {
      av_fail("the head of a rule must be one capital letter");
    }
    if (rule->body[0] == '\0' || strchr(rule->body, '$') != NULL) {
      av_fail("the body of a rule must not be empty or contain $, which marks the end of the input");
    }
    if (find(table->nonterminals, rule->head[0]) < 0) {
      add_char(table->nonterminals, rule->head[0]);
    }
    av_push(&table->rules, *rule);
  }
  for (int r = 0; r < count; r++) {
    for (const char *symbol = grammar[r].body; *symbol != '\0'; symbol++) {
      if (!is_nonterminal(*symbol) && find(table->terminals, *symbol) < 0) {
        if (strlen(table->terminals) >= 128) av_fail("too many terminals");
        add_char(table->terminals, *symbol);
      }
      if (is_nonterminal(*symbol) && find(table->nonterminals, *symbol) < 0) {
        av_fail("%c has no rule", *symbol);
      }
    }
  }
  add_char(table->terminals, '$');  // the end of the input
  build_states(table);
  table->follow = follow_sets(table);
  return table;
}

// Enter an action. A cell that already holds another one is a conflict; the first stays.
static void put(Table *table, int state, int column, const char *wanted) {
  const char *existing = table->action.items[state][column];
  if (existing[0] == '\0') {
    table->action.items[state][column] = wanted;
    av_grid_set_text(table->grid, state, column, wanted);
    return;
  }
  table->conflicts++;
  av_grid_set_text(table->grid, state, column, av_format("%c/%c", existing[0], wanted[0]));
  av_grid_mark(table->grid, state, column, "target");
  const char *both;
  if (strcmp(existing, "acc") == 0) {
    both = "accept";
  } else if (existing[0] == 's') {
    both = "shift";
  } else {
    both = av_format("reduce by %s", rule_text(table, atoi(existing + 1)));
  }
  av_notef(table->t, "Conflict in state %d on %c: %s, or reduce by %s? One lookahead token cannot decide", state,
           table->terminals[column], both, rule_text(table, atoi(wanted + 1)));
}

// Write the table. A move over a terminal is a shift, a move over a nonterminal a goto, and an item
// with the dot at its end a reduction on every terminal that can follow its head. Returns the number
// of conflicts.
static int fill(Table *table) {
  const int count = table->states.len;
  const char **rows = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) {
    const char *items = "";
    for (int i = 0; i < table->kernels.items[k].len; i++) {
      items = av_format("%s%s%s", items, items[0] == '\0' ? "" : "  ", item_text(table, table->kernels.items[k].items[i]));
    }
    rows[k] = av_format("%d: %s", k, items);
  }
  const int width = (int)strlen(table->terminals);
  const int nonterminals = (int)strlen(table->nonterminals);
  const char **columns = AV_NEW(const char *, width + nonterminals);
  for (int x = 0; x < width + nonterminals; x++) {
    columns[x] = av_format("%c", x < width ? table->terminals[x] : table->nonterminals[x - width]);
  }
  table->grid = av_table(table->t, "table", rows, count, columns, width + nonterminals);
  for (int k = 0; k < count; k++) {
    const char **action = AV_NEW(const char *, width);
    for (int x = 0; x < width; x++) action[x] = "";
    av_push(&table->action, action);
    int *go_to = AV_NEW(int, nonterminals);
    for (int x = 0; x < nonterminals; x++) go_to[x] = -1;
    av_push(&table->go_to, go_to);
    const Moves *moves = &table->moves.items[k];
    for (int m = 0; m < moves->len; m++) {
      const char symbol = moves->items[m].symbol;
      const int target = moves->items[m].target;
      if (is_nonterminal(symbol)) {
        const int column = find(table->nonterminals, symbol);
        go_to[column] = target;
        av_grid_set(table->grid, k, width + column, target);
      } else {
        put(table, k, find(table->terminals, symbol), av_format("s%d", target));
      }
    }
    const Items *items = &table->states.items[k];
    for (int i = 0; i < items->len; i++) {
      const int rule = items->items[i].rule;
      if (items->items[i].dot < (int)strlen(table->rules.items[rule].body)) {
        continue;
      }
      if (rule == 0) {
        put(table, k, width - 1, "acc");
        continue;
      }
      const int a = find(table->nonterminals, table->rules.items[rule].head[0]);
      for (int x = 0; x < width; x++) {
        if (table->follow[a][x]) {
          put(table, k, x, av_format("r%d", rule));
        }
      }
    }
  }
  return table->conflicts;
}

// A shift-reduce parser driven by a table without conflicts.
//
// The state on top of the stack and the next token select an action, until the table says accept
// or has no entry. Returns whether the input is a sentence of the grammar.
static bool parse(Table *table, AvText *words, AvTracer *t) {
  AvStack *states = av_stack(t, "states", NULL);
  AvSymbolStack *symbols = av_symbol_stack(t, "symbols");
  AvNodes *nodes = av_nodes(t, "parse tree", "tree");
  AV_VEC(AvNode *) forest = {0};  // the parse tree of each symbol on the stack, by its root
  const int width = (int)strlen(table->terminals);
  av_stack_push(states, 0);
  int position = 0;
  while (true) {
    av_text_pointer(words, "next", position);
    const char token = av_text_peek(words, position);
    const int state = av_stack_top(states);
    const int column = find(table->terminals, token);
    const char *action = "";
    if (column != -1) {
      av_grid_get(table->grid, state, column);  // the parser looks at a cell of the table
      action = table->action.items[state][column];
    }
    if (strcmp(action, "acc") == 0) {
      av_node_mark(av_last(&forest), "done");
      av_note(t, "The whole input has been reduced to the start symbol: accepted");
      return true;
    }
    if (action[0] == '\0') {
      av_text_mark(words, position, "target");
      const char *expected = "";
      for (int x = 0; x < width; x++) {
        if (table->action.items[state][x][0] != '\0') {
          expected = av_format("%s%s%c", expected, expected[0] == '\0' ? "" : " or ", table->terminals[x]);
        }
      }
      const char *seen = position == av_text_size(words) - 1 ? "the end of the input" : av_format("'%c'", token);
      av_notef(t, "Syntax error at position %d: found %s, expected %s", position + 1, seen, expected);
      return false;
    }
    if (action[0] == 's') {
      const char *symbol = av_format("%c", token);
      av_symbol_stack_push(symbols, symbol);
      av_stack_push(states, atoi(action + 1));
      av_push(&forest, av_nodes_create_label(nodes, 0, symbol));
      av_text_mark(words, position, "done");
      position++;
      continue;
    }
    const int rule = atoi(action + 1);
    const char *head = table->rules.items[rule].head;
    const int length = (int)strlen(table->rules.items[rule].body);
    av_set(t, "reduce", av_str(rule_text(table, rule)));
    AvNode **kids = AV_NEW(AvNode *, length);
    for (int k = 0; k < length; k++) kids[k] = forest.items[forest.len - length + k];
    for (int k = 0; k < length; k++) {
      av_symbol_stack_pop(symbols);
      av_stack_pop(states);
      forest.len--;
    }
    AvNode *parent = av_nodes_create_label(nodes, 0, head);
    for (int k = 0; k < length; k++) {
      av_node_set_child(parent, av_format("%d", k), kids[k]);
    }
    const int exposed = av_stack_top(states);
    const int goto_column = find(table->nonterminals, head[0]);
    av_grid_get(table->grid, exposed, width + goto_column);
    av_symbol_stack_push(symbols, head);
    av_stack_push(states, table->go_to.items[exposed][goto_column]);
    av_push(&forest, parent);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Conflict or syntax error");
  av_legend(t, "done", "Read");
  const AvJson *given = av_get(input, "rules");
  const int count = av_len(given);
  Rule *rules = AV_NEW(Rule, count);
  for (int r = 0; r < count; r++) {
    rules[r] = (Rule){av_at_str(av_at(given, r), 0), av_at_str(av_at(given, r), 1)};
  }
  if (count == 0) {
    av_fail("a grammar needs at least one rule");
  }
  const char *sentence = av_get_str(input, "input");
  if (strchr(sentence, '$') != NULL) {
    av_fail("$ marks the end of the input and cannot be part of it");
  }
  AvText *words = av_text(t, "input", av_format("%s$", sentence));
  Table *table = new_table(rules, count, t);
  for (int rule = 1; rule < table->rules.len; rule++) {
    av_set(t, av_format("rule %d", rule), av_str(rule_text(table, rule)));
  }
  const int conflicts = fill(table);
  if (conflicts > 0) {
    av_notef(t,
             "%d conflict%s: a cell of the table would need two actions, so the grammar is not SLR(1) and no parser can "
             "be built from it",
             conflicts, conflicts == 1 ? "" : "s");
    av_set(t, "accepted", av_str("no parser"));
    return;
  }
  const bool accepted = parse(table, words, t);
  av_set(t, "accepted", av_str(accepted ? "yes" : "no"));
}

ALGOVIZ_TOPIC("strings/lr-parsing", run);
