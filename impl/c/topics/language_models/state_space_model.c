// A state-space layer: a fixed-size state updated once per token by a linear recurrence, h = a*h + b*u, where
// a says how much of the old state is kept and b how much of the token's input u is written. With a and b fixed,
// every channel forgets at its own steady rate whatever arrives. In the selective version a and b are computed
// from the token itself through gates, so a marked token can be written and then kept, and another token can wipe
// the state. The task is scripted: remember the value of the token marked with a star and give it at the "?".
// Causal attention over the same tokens is run for comparison: it finds the value too, but it keeps every token
// and reads all of them for every new one, while the state's work per token never grows.
//
// The channels, gate weights and attention scores are set by hand in the input: the recurrence and the gates
// are the real mechanism, at toy size.
#include <ctype.h>
#include <math.h>
#include <stdlib.h>

#include "algoviz/topic.h"

enum { KEEP = 0, WRITE = 1, STATE = 2 };  // the columns of the state table

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

// A token: a digit, a starred digit to remember ("*7"), a wipe ("x") or the question ("?").
typedef struct {
  const char *text;
  bool star;
  bool wipe;
  bool query;
  int value;
} Token;

static Token make_token(const char *word) {
  Token token;
  token.text = word;
  token.star = word[0] == '*';
  token.wipe = strcmp(word, "x") == 0;
  token.query = strcmp(word, "?") == 0;
  token.value = token.star ? (int)strtol(word + 1, NULL, 10) : (token.wipe || token.query ? 0 : (int)strtol(word, NULL, 10));
  return token;
}

// A gate between 0 and 1: the sigmoid of a bias plus a weight for each feature the token has.
static double gate(const double *weights, const Token *token) {
  double total = weights[0];
  if (token->star) total += weights[1];
  if (token->wipe) total += weights[2];
  return av_sigmoid(total);
}

// What the question asks for: the value of the last starred token, or 0 if a wipe came after it.
static int recall_target(const Token *tokens, int n) {
  int target = 0;
  for (int i = 0; i < n; i++) {
    if (tokens[i].star) target = tokens[i].value;
    if (tokens[i].wipe) target = 0;
  }
  return target;
}

// Causal attention from position `upto` over every position up to it: the score of a starred token is
// `star_score`, of any other 0; the answer is the softmax-weighted sum of the values.
static double attend(const Token *tokens, int upto, double star_score) {
  double top = 0.0;
  for (int i = 0; i <= upto; i++) {
    if (tokens[i].star) top = star_score;
  }
  double total = 0.0;
  double mixed = 0.0;
  for (int i = 0; i <= upto; i++) {
    const Token *token = &tokens[i];
    const double weight = av_exp((token->star ? star_score : 0.0) - top);
    total += weight;
    mixed += weight * token->value;
  }
  return mixed / total;
}

// Fixed channels, each h = a*h + b*u with constant a and b, and optionally one selective channel whose
// a and b are gates computed from each token. The input u of every channel is the value of a starred token
// and 0 for any other: the projection that a real layer would learn, set by hand here.
typedef struct {
  const double *decays;
  int decay_count;
  bool selective;
  const double *keep;
  const double *write;
  const char **names;
  int name_count;
  AvGrid *table;
  double *h;
  const char *keep_mark;  // the marks the selective channel's gates show
  const char *write_mark;
} StateSpace;

static StateSpace *new_state_space(AvTracer *t, const double *decays, int decay_count, bool selective,
                                   const double *keep, const double *write) {
  StateSpace *s = AV_NEW(StateSpace, 1);
  s->decays = decays;
  s->decay_count = decay_count;
  s->selective = selective;
  s->keep = keep;
  s->write = write;
  s->name_count = decay_count + (selective ? 1 : 0);
  s->names = AV_NEW(const char *, s->name_count);
  for (int c = 0; c < decay_count; c++) s->names[c] = av_format("a=%s", decimal(decays[c]));
  if (selective) s->names[decay_count] = "selective";
  static const char *const columns[] = {"keep a", "write b", "h"};
  s->table = av_table(t, "state", s->names, s->name_count, columns, 3);
  s->h = AV_NEW(double, s->name_count);
  s->keep_mark = "idle";
  s->write_mark = "idle";
  for (int c = 0; c < decay_count; c++) {
    av_grid_set_real(s->table, c, KEEP, decays[c]);
    av_grid_set_real(s->table, c, WRITE, 1.0);
    av_grid_set_real(s->table, c, STATE, 0.0);
  }
  if (selective) av_grid_set_real(s->table, decay_count, STATE, 0.0);
  return s;
}

// Update every channel with one token.
static void step(StateSpace *s, const Token *token) {
  const double u = token->star ? (double)token->value : 0.0;
  for (int c = 0; c < s->decay_count; c++) {
    double *h = &s->h[c];
    *h = s->decays[c] * *h + u;
    av_grid_set_real(s->table, c, STATE, *h);
  }
  if (s->selective) {
    const int c = s->decay_count;
    const double a = gate(s->keep, token);
    const double b = gate(s->write, token);
    double *h = &s->h[c];
    *h = a * *h + b * token->value;
    av_grid_set_real(s->table, c, KEEP, a);
    av_grid_set_real(s->table, c, WRITE, b);
    av_grid_set_real(s->table, c, STATE, *h);
    const char *keep_mark = a < 0.5 ? "rejected" : "idle";  // a closed keep gate forgets
    const char *write_mark = b > 0.5 ? "active" : "idle";   // an open write gate stores the token
    if (strcmp(keep_mark, s->keep_mark) != 0) {
      av_grid_mark(s->table, c, KEEP, keep_mark);
      s->keep_mark = keep_mark;
    }
    if (strcmp(write_mark, s->write_mark) != 0) {
      av_grid_mark(s->table, c, WRITE, write_mark);
      s->write_mark = write_mark;
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Marked to remember");
  av_legend(t, "rejected", "Wipe / forget");
  av_legend(t, "active", "Write");
  typedef AV_VEC(Token) Tokens;
  Tokens tokens = {0};
  const char *p = av_get_str(input, "tokens");
  while (*p) {
    while (*p && isspace((unsigned char)*p)) p++;
    const char *begin = p;
    while (*p && !isspace((unsigned char)*p)) p++;
    if (p > begin) av_push(&tokens, make_token(av_format("%.*s", (int)(p - begin), begin)));
  }
  const int n = tokens.len;
  int *values = AV_NEW(int, n);
  const char **labels = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) {
    values[i] = tokens.items[i].value;
    labels[i] = tokens.items[i].text;
  }
  AvArray *strip = av_labelled_array(t, "tokens", values, n, labels);
  for (int i = 0; i < n; i++) {
    if (tokens.items[i].star) av_array_mark(strip, i, "target");
    if (tokens.items[i].wipe) av_array_mark(strip, i, "rejected");
  }
  const AvJson *decays = av_get(input, "decays");
  StateSpace *model = new_state_space(t, av_as_reals(decays), av_len(decays), av_get_bool(input, "selective"),
                                      av_as_reals(av_get(input, "keep_gate")), av_as_reals(av_get(input, "write_gate")));
  const char *const *names = model->names;
  const int name_count = model->name_count;
  AvPlot *memory = av_plot(t, "memory", names, name_count, "token", "state h");
  AvPlot *cost = NULL;
  static const char *const cost_series[] = {"state", "attention"};
  if (av_get_bool(input, "show_cost")) cost = av_plot(t, "work per token", cost_series, 2, "token", "multiply-adds");
  const int state_work = 2 * name_count;  // each channel: one multiply for a*h, one for b*u
  for (int i = 0; i < n; i++) {
    const Token *token = &tokens.items[i];
    av_array_pointer(strip, "t", i);
    if (token->query) break;
    step(model, token);
    for (int c = 0; c < name_count; c++) av_plot_add(memory, names[c], i + 1, model->h[c]);
    if (token->star || token->wipe) av_plot_reference(memory, "to recall", token->value);
    if (cost) {
      av_plot_add(cost, "state", i + 1, state_work);
      av_plot_add(cost, "attention", i + 1, 2 * (i + 1));  // a score and a weighted value for every token so far
    }
  }
  if (n == 0) av_fail("no tokens");
  const int end = av_last(&tokens).query ? n - 1 : n;
  av_array_pointer(strip, "t", -1);
  const int expected = recall_target(tokens.items, n);
  for (int c = 0; c < name_count; c++) {
    const double answer = model->h[c];
    const bool right = fabs(answer - expected) < 0.5;
    av_grid_mark(model->table, c, STATE, right ? "done" : "rejected");
    av_notef(t, "%s answers %s: %s, the value to recall is %d", names[c], decimal(answer), right ? "right" : "wrong",
             expected);
  }
  if (av_get_bool(input, "attention")) {
    const double answer = attend(tokens.items, end - 1, av_get_real(input, "star_score"));
    const bool right = fabs(answer - expected) < 0.5;
    av_notef(t, "Attention over all %d tokens answers %s: %s. It kept %d keys and values; the state kept %d number(s)",
             end, decimal(answer), right ? "right" : "wrong", end, name_count);
  }
}

ALGOVIZ_TOPIC("language-models/state-space-model", run);
