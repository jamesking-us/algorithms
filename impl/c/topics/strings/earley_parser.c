// Earley parsing: decide whether a context-free grammar derives a string, filling one chart column of dotted rules per position.
#include "algoviz/topic.h"

// Capital letters are nonterminals; every other character is a terminal.
static bool is_nonterminal(char symbol) { return symbol >= 'A' && symbol <= 'Z'; }

typedef struct {
  char head;
  const char *body;
} Rule;

// An item: a rule, how much of its body has been read, and the position where reading it began.
typedef struct {
  int rule;
  int dot;
  int origin;
} Item;

typedef AV_VEC(Item) Items;

// A grammar given as rules (head, body), where the head is a capital letter and the body a
// non-empty string of symbols. The head of the first rule is the start symbol.
//
// An item is a rule with a dot in its body, saying how much of the body has been read, and an
// origin, the position where reading the rule began. Column k of the chart holds the items that
// are possible after reading the first k characters. The table has one row for each dotted rule
// and one column for each position; a cell lists the origins of the items it holds.
typedef struct {
  Rule *rules;
  int rule_count;
  AvText *words;
  AvTracer *t;
  int n;
  int *first_row;  // the row of each rule with the dot at the start
  AvStrs labels;
  AvGrid *chart;
  AvSymbolStack *agenda;
  Items pending;    // the agenda's items
  Items *columns;   // items in the order added
  AvInts *origins;  // by row, then column: origins[row * (n + 1) + column]
} Parser;

static int body_length(const Parser *p, int rule) { return (int)strlen(p->rules[rule].body); }

static void dotted_labels(Parser *p) {
  p->first_row = AV_NEW(int, p->rule_count);
  for (int r = 0; r < p->rule_count; r++) {
    const Rule *rule = &p->rules[r];
    p->first_row[r] = p->labels.len;
    for (int dot = 0; dot <= (int)strlen(rule->body); dot++) {
      av_push(&p->labels, av_format("%c→%.*s·%s", rule->head, dot, rule->body, rule->body + dot));
    }
  }
}

static const char **positions(int n) {
  const char **out = AV_NEW(const char *, n + 1);
  for (int k = 0; k <= n; k++) out[k] = av_format("%d", k);
  return out;
}

static void init_parser(Parser *p, Rule *rules, int rule_count, AvText *words, AvTracer *t) {
  *p = (Parser){.rules = rules, .rule_count = rule_count, .words = words, .t = t, .n = av_text_size(words)};
  dotted_labels(p);
  p->chart = av_table(t, "chart", p->labels.items, p->labels.len, positions(p->n), p->n + 1);
  p->agenda = av_symbol_stack(t, "agenda");
  p->columns = AV_NEW(Items, p->n + 1);
  p->origins = AV_NEW(AvInts, p->labels.len * (p->n + 1));
}

static int row_of(const Parser *p, int rule, int dot) { return p->first_row[rule] + dot; }

static const char *name(const Parser *p, int rule, int dot, int origin) {
  return av_format("(%s, %d)", p->labels.items[row_of(p, rule, dot)], origin);
}

static int compare_ints(const void *a, const void *b) {
  int x = *(const int *)a;
  int y = *(const int *)b;
  return x < y ? -1 : x > y;
}

// Put an item into a column of the chart, unless it is there already.
static void add(Parser *p, int rule, int dot, int origin, int column, int current) {
  int row = row_of(p, rule, dot);
  AvInts *here = &p->origins[row * (p->n + 1) + column];
  if (av_ints_contains(here, origin)) return;
  av_push(here, origin);
  av_push(&p->columns[column], (Item){rule, dot, origin});
  AvInts sorted = av_ints_copy(here);
  av_sort(sorted.items, sorted.len, sizeof(int), compare_ints);
  const char *shown = "";
  for (int k = 0; k < sorted.len; k++) shown = av_format("%s%s%d", shown, shown[0] == '\0' ? "" : ",", sorted.items[k]);
  av_grid_set_text(p->chart, row, column, shown);
  if (column == current) {
    av_symbol_stack_push(p->agenda, name(p, rule, dot, origin));
    av_push(&p->pending, (Item){rule, dot, origin});
  }
}

// The dot is before a nonterminal: every rule for it may begin here.
static void predict(Parser *p, char symbol, int k) {
  for (int r = 0; r < p->rule_count; r++) {
    if (p->rules[r].head == symbol) add(p, r, 0, k, k, k);
  }
}

// The dot is before a terminal: if the next character is that terminal, step over it into the next column.
static void scan(Parser *p, int rule, int dot, int origin, int k) {
  if (av_text_get(p->words, k) == p->rules[rule].body[dot]) add(p, rule, dot + 1, origin, k + 1, k);
}

// A rule was read in full from `origin` to k: every item at `origin` waiting for its head steps over it.
static void complete(Parser *p, int rule, int origin, int k) {
  char head = p->rules[rule].head;
  Items waiting = {0};
  for (int j = 0; j < p->columns[origin].len; j++) av_push(&waiting, p->columns[origin].items[j]);
  for (int j = 0; j < waiting.len; j++) {
    Item item = waiting.items[j];
    const char *body = p->rules[item.rule].body;
    if (item.dot < (int)strlen(body) && body[item.dot] == head) {
      av_grid_get(p->chart, row_of(p, item.rule, item.dot), origin);
      add(p, item.rule, item.dot + 1, item.origin, k, k);
    }
  }
}

// Accepted if the last column holds a rule for the start symbol read in full from position 0.
static bool accept(Parser *p, char start) {
  bool accepted = false;
  for (int r = 0; r < p->rule_count; r++) {
    int row = row_of(p, r, body_length(p, r));
    const AvInts *last = &p->origins[row * (p->n + 1) + p->n];
    if (p->rules[r].head == start && av_ints_contains(last, 0)) {
      av_grid_mark(p->chart, row, p->n, "path");
      accepted = true;
    }
  }
  if (accepted) {
    av_notef(p->t, "Column %d holds a rule for %c read in full from position 0: the input is accepted", p->n, start);
  } else {
    av_notef(p->t, "Column %d holds no rule for %c read in full from position 0: the input is rejected", p->n, start);
  }
  return accepted;
}

static bool parse(Parser *p) {
  char start = p->rules[0].head;
  for (int r = 0; r < p->rule_count; r++) {
    if (p->rules[r].head == start) add(p, r, 0, 0, 0, 0);
  }
  for (int k = 0; k <= p->n; k++) {
    if (k > 0) {
      av_text_pointer(p->words, "k", k);
      for (int j = 0; j < p->columns[k].len; j++) {  // the items the scans put here wait their turn
        Item item = p->columns[k].items[j];
        av_symbol_stack_push(p->agenda, name(p, item.rule, item.dot, item.origin));
        av_push(&p->pending, item);
      }
    }
    while (!av_symbol_stack_empty(p->agenda)) {
      av_symbol_stack_pop(p->agenda);
      Item item = av_pop(&p->pending);
      int row = row_of(p, item.rule, item.dot);
      av_grid_mark(p->chart, row, k, "active");
      const char *body = p->rules[item.rule].body;
      if (item.dot == (int)strlen(body)) {
        complete(p, item.rule, item.origin, k);
      } else if (is_nonterminal(body[item.dot])) {
        predict(p, body[item.dot], k);
      } else if (k < p->n) {
        scan(p, item.rule, item.dot, item.origin, k);
      }
      av_grid_mark(p->chart, row, k, "visited");
    }
    if (k < p->n) {
      if (p->columns[k + 1].len == 0) {
        av_text_mark(p->words, k, "rejected");
        av_notef(p->t, "No item in column %d can read '%c': the input is rejected there", k, av_text_peek(p->words, k));
        return false;
      }
      av_text_mark(p->words, k, "done");
    }
  }
  return accept(p, start);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Being processed");
  av_legend(t, "visited", "Processed");
  av_legend(t, "path", "Accepting item");
  const AvJson *rule_list = av_get(input, "rules");
  int count = av_len(rule_list);
  Rule *rules = AV_NEW(Rule, count);
  for (int r = 0; r < count; r++) {
    const AvJson *rule = av_at(rule_list, r);
    rules[r] = (Rule){av_at_str(rule, 0)[0], av_at_str(rule, 1)};
  }
  AvText *words = av_text(t, "input", av_get_str(input, "input"));
  Parser parser;
  init_parser(&parser, rules, count, words, t);
  bool accepted = parse(&parser);
  av_set(t, "accepted", av_str(accepted ? "yes" : "no"));
}

ALGOVIZ_TOPIC("strings/earley-parser", run);
