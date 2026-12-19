// L-systems: rewrite every symbol of a word by its rule, generation after generation, then draw the word with a turtle.
//
// The rules are applied to all symbols at once; a symbol with no rule is copied. The turtle reads
// the final word: F and G draw a step forward, + and - turn left and right by a fixed angle,
// [ saves the turtle's position and heading on a stack and ] returns to the saved state, which
// is how a word draws branches. Other symbols only steer the rewriting.
#include <math.h>

#include "algoviz/topic.h"

enum { LONGEST_SHOWN = 20 };  // longer words are rewritten without being shown

typedef struct {
  char from;
  const char *to;
} Rule;

typedef struct {
  const Rule *items;
  int count;
} Rules;

// Round to nine decimals, so that 16.000000000000004 is 16 and the dust of cos(90°) does not pile up.
static double snap(double v) { return floor(v * 1e9 + 0.5) / 1e9; }

static const char *replacement(const Rules *rules, char symbol) {
  for (int k = 0; k < rules->count; k++) {
    if (rules->items[k].from == symbol) {
      return rules->items[k].to;
    }
  }
  return av_format("%c", symbol);
}

// One generation: every symbol replaced by its rule, all at once.
static char *rewrite(const char *word, const Rules *rules) {
  size_t length = 0;
  for (const char *p = word; *p != '\0'; p++) length += strlen(replacement(rules, *p));
  char *out = AV_NEW(char, length + 1);
  size_t at = 0;
  for (const char *p = word; *p != '\0'; p++) {
    const char *to = replacement(rules, *p);
    const size_t n = strlen(to);
    memcpy(out + at, to, n);
    at += n;
  }
  return out;
}

// The same, symbol by symbol, on texts that are shown.
static void rewrite_shown(AvText *before, AvText *after, const Rules *rules) {
  for (int i = 0; i < av_text_size(before); i++) {
    const char symbol = av_text_get(before, i);
    av_text_append(after, replacement(rules, symbol));
  }
}

// Rewrite the axiom `generations` times. Returns the word; `*shown` is left pointing at its text if
// it is short enough to be shown, or at nothing.
static const char *grow(AvTracer *t, AvText **shown, const char *axiom, const Rules *rules, int generations) {
  AvText *first = av_text(t, "generation 0", axiom);
  *shown = first;
  const char *word = axiom;
  for (int generation = 1; generation <= generations; generation++) {
    const char *after = rewrite(word, rules);
    if (*shown != NULL && (int)strlen(after) <= LONGEST_SHOWN) {
      AvText *text = av_text(t, av_format("generation %d", generation), "");
      av_text_align(text, first, 0);
      rewrite_shown(*shown, text, rules);
      *shown = text;
    } else if (*shown != NULL) {
      av_notef(t, "Generation %d has %zu symbols: too long to show, so it is rewritten off screen.", generation,
               strlen(after));
      *shown = NULL;
    }
    word = after;
    av_set(t, "generation", av_int(generation));
    av_set(t, "symbols", av_int((long long)strlen(word)));
  }
  return word;
}

typedef struct {
  double x;
  double y;
  double direction;
} TurtleState;

// Walk the turtle along the word, one unit per step. Returns the number of steps drawn.
static int draw(AvPlane *plane, AvStack *saved, const char *word, AvText *text, double angle, double heading) {
  const double turn = angle * AV_PI / 180.0;
  double direction = heading * AV_PI / 180.0;
  double x = 0.0;  // the turtle is at the end of the line being drawn
  double y = 0.0;
  int stroke = 0;
  av_plane_extend(plane, "stroke 0", x, y);
  AV_VEC(TurtleState) states = {0};  // what each point on the saved stack stands for
  int steps = 0;
  const int length = (int)strlen(word);
  for (int i = 0; i < length; i++) {
    const char symbol = word[i];
    if (text != NULL) {
      av_text_pointer(text, "turtle", i);
    }
    if (symbol == 'F' || symbol == 'G') {
      x = snap(x + av_cos(direction));
      y = snap(y + av_sin(direction));
      av_plane_extend(plane, av_format("stroke %d", stroke), x, y);
      steps++;
    } else if (symbol == '+') {
      direction += turn;  // turn left
    } else if (symbol == '-') {
      direction -= turn;  // turn right
    } else if (symbol == '[') {
      av_push(&states, (TurtleState){x, y, direction});
      av_stack_push(saved, av_plane_add(plane, x, y));  // a dot marks the saved position
    } else if (symbol == ']') {
      const TurtleState back = av_pop(&states);
      x = back.x;
      y = back.y;
      direction = back.direction;
      av_plane_remove(plane, av_stack_pop(saved));
      stroke++;  // the turtle jumped back: the next steps start a new line
      av_plane_extend(plane, av_format("stroke %d", stroke), x, y);
    }
  }
  if (text != NULL) {
    av_text_pointer(text, "turtle", -1);
  }
  return steps;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *list = av_get(input, "rules");
  Rule *items = AV_NEW(Rule, av_len(list));
  for (int k = 0; k < av_len(list); k++) {
    items[k] = (Rule){av_at_str(av_at(list, k), 0)[0], av_at_str(av_at(list, k), 1)};
  }
  const Rules rules = {items, av_len(list)};
  AvText *shown = NULL;
  const char *word = grow(t, &shown, av_get_str(input, "axiom"), &rules, (int)av_get_int(input, "generations"));
  AvPlane *plane = av_plane(t, "drawing", av_get(input, "plane"));
  AvStack *saved = av_stack(t, "saved", NULL);
  const int steps = draw(plane, saved, word, shown, av_get_real(input, "angle"), av_get_real(input, "heading"));
  av_set(t, "steps drawn", av_int(steps));
}

ALGOVIZ_TOPIC("simulation/l-system", run);
