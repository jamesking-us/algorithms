// Arithmetic coding: narrow an interval once per symbol, in proportion to its probability; the bits name a point inside it.
//
// This is the integer coder of Witten, Neal and Cleary with 8-bit code values. Whenever the
// interval lies in one half of the code values, the leading bit of every number in it is
// known: that bit is sent and the interval is doubled, so it never gets too narrow to split.
#include "algoviz/topic.h"

enum { BITS = 8 };
enum { WHOLE = 1 << BITS };  // code values run from 0 to 255
enum { HALF = WHOLE / 2 };
enum { QUARTER = WHOLE / 4 };
enum { FROM = 0, TO = 1 };  // the rows of the model: each symbol owns the counts from..to-1 of the total
static const double LINE = 3.0, SPLIT = 2.0, LABELS = 1.3;  // heights in the picture of the number line

// A table of where each symbol's share of the counts starts and ends.
static AvGrid *build_model(const char *symbols, const int *counts, AvTracer *t) {
  int size = (int)strlen(symbols);
  const char **labels = AV_NEW(const char *, size);
  for (int k = 0; k < size; k++) labels[k] = av_format("%c", symbols[k]);
  AvGrid *model = av_table(t, "model", ((const char *[]){"from", "to"}), 2, labels, size);
  int below = 0;
  for (int column = 0; column < size; column++) {
    av_grid_set(model, FROM, column, below);
    below += counts[column];
    av_grid_set(model, TO, column, below);
  }
  return model;
}

// The interval of code values low..high that every number still possible lies in, drawn on a number line.
typedef struct {
  const char *symbols;
  AvGrid *model;
  int total;
  int low;
  int high;
  AvTracer *t;
  AvPlane *line;
} Interval;

// Draw the interval as a bar from low to high + 1, and show its ends.
static void show(Interval *interval) {
  double left = interval->low;
  double right = interval->high + 1;
  av_plane_path(interval->line, "interval",
                ((double[]){left, LINE - 0.2, right, LINE - 0.2, right, LINE + 0.2, left, LINE + 0.2}), 4, true,
                "active");
  av_set(interval->t, "interval", av_str(av_format("%d..%d", interval->low, interval->high)));
}

// Start again from the whole range of code values.
static void reset(Interval *interval) {
  interval->low = 0;
  interval->high = WHOLE - 1;
  show(interval);
}

static void init_interval(Interval *interval, const char *alphabet, AvGrid *table, AvTracer *t) {
  *interval = (Interval){.symbols = alphabet, .model = table, .low = 0, .high = WHOLE - 1, .t = t};
  interval->total = av_grid_value(table, TO, (int)strlen(alphabet) - 1);
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(WHOLE));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(4));
  av_json_put(spec, "x_label", av_str("code value"));
  interval->line = av_plane(t, "number line", spec);
  const char *names[] = {"quarter", "half", "three quarters"};
  const int xs[] = {QUARTER, HALF, HALF + QUARTER};
  for (int k = 0; k < 3; k++) {
    double x = xs[k];
    av_plane_path(interval->line, names[k], ((double[]){x, 0.0, x, 4.0}), 2, false, "rejected");
    av_plane_add_labelled(interval->line, xs[k], 0.4, av_format("%d", xs[k]), "dot");
  }
  reset(interval);
}

// Where the given number of counts ends within the interval, rounded down.
static int boundary(const Interval *interval, int count) {
  return interval->low + (interval->high - interval->low + 1) * count / interval->total;
}

// Keep the part of the interval that belongs to the symbol in the given column of the model.
static void narrow(Interval *interval, int column) {
  // Show how the interval divides among the symbols, each in proportion to its count.
  int size = (int)strlen(interval->symbols);
  AvReals comb = {0};
  av_push(&comb, (double)interval->low);
  av_push(&comb, SPLIT + 0.4);
  int *labels = AV_NEW(int, size);
  for (int k = 0; k < size; k++) {
    double left = boundary(interval, av_grid_value(interval->model, FROM, k));
    double right = boundary(interval, av_grid_value(interval->model, TO, k));
    const double more[] = {left, SPLIT, right, SPLIT, right, SPLIT + 0.4, right, SPLIT};
    for (int j = 0; j < 8; j++) av_push(&comb, more[j]);
    labels[k] = av_plane_add_labelled(interval->line, (left + right) / 2.0, LABELS, av_format("%c", interval->symbols[k]),
                                      "dot");
  }
  av_plane_path(interval->line, "split", comb.items, comb.len / 2, false, NULL);
  av_plane_mark(interval->line, labels[column], "path");
  int start = av_grid_get(interval->model, FROM, column);
  int end = av_grid_get(interval->model, TO, column);
  int new_high = boundary(interval, end) - 1;
  interval->low = boundary(interval, start);
  interval->high = new_high;
  show(interval);
  av_plane_path(interval->line, "split", NULL, 0, false, NULL);
  av_plane_remove_all(interval->line, labels, size);
}

// Send a bit, then the pending bits, each its opposite.
static void send_bit(AvText *bits, int *pending, AvTracer *t, int bit) {
  char *text = AV_NEW(char, *pending + 2);
  text[0] = (char)('0' + bit);
  memset(text + 1, '0' + 1 - bit, (size_t)*pending);
  av_text_append(bits, text);
  if (*pending > 0) {
    *pending = 0;
    av_set(t, "pending", av_int(*pending));
  }
}

// Narrow the interval for each symbol of the message; send a bit each time it falls in one half.
static const char *encode(AvText *message, Interval *interval, AvText *bits, AvTracer *t) {
  int pending = 0;  // bits whose value is not known yet: each will be the opposite of the next bit sent
  for (int i = 0; i < av_text_size(message); i++) {
    char ch = av_text_get(message, i);
    narrow(interval, (int)(strchr(interval->symbols, ch) - interval->symbols));
    av_text_mark(message, i, "done");
    while (true) {
      if (interval->high < HALF) {
        send_bit(bits, &pending, t, 0);  // every number in the interval starts with 0
      } else if (interval->low >= HALF) {
        send_bit(bits, &pending, t, 1);  // every number in the interval starts with 1
        interval->low -= HALF;
        interval->high -= HALF;
      } else if (interval->low >= QUARTER && interval->high < HALF + QUARTER) {
        // Astride the middle, and narrow: the first bit is not known yet, but the
        // second will be its opposite. Zoom in on the middle half and remember that.
        pending++;
        av_set(t, "pending", av_int(pending));
        interval->low -= QUARTER;
        interval->high -= QUARTER;
      } else {
        break;
      }
      interval->low = 2 * interval->low;
      interval->high = 2 * interval->high + 1;
      show(interval);
    }
  }
  // Two more bits pick a quarter that lies inside the interval, whatever bits come after them.
  pending++;
  send_bit(bits, &pending, t, interval->low < QUARTER ? 0 : 1);
  return av_text_str(bits);
}

// The next bit to read; past the end, the bits are taken to be 0.
static int next_bit(AvText *bits, int *position) {
  int bit = 0;
  if (*position < av_text_size(bits)) bit = av_text_get(bits, *position) - '0';
  (*position)++;
  return bit;
}

// Follow the encoder's intervals, choosing at each step the symbol whose part contains the received value.
static const char *decode(AvText *bits, Interval *interval, AvText *decoded, AvTracer *t) {
  int position = 0;  // the next bit to read; past the end, the bits are taken to be 0
  int value = 0;
  for (int k = 0; k < BITS; k++) value = 2 * value + next_bit(bits, &position);
  int point = av_plane_add_labelled(interval->line, value, LINE, "value", "diamond");
  char end = interval->symbols[strlen(interval->symbols) - 1];
  while (true) {
    // Which share of the counts does the value fall in? The same rounding as the encoder's.
    int scaled = ((value - interval->low + 1) * interval->total - 1) / (interval->high - interval->low + 1);
    av_set(t, "scaled", av_int(scaled));
    int column = 0;
    while (av_grid_get(interval->model, TO, column) <= scaled) column++;
    narrow(interval, column);
    av_text_append(decoded, av_format("%c", interval->symbols[column]));
    if (interval->symbols[column] == end) break;
    while (true) {
      if (interval->high < HALF) {
        // the lower half: nothing to take away before doubling
      } else if (interval->low >= HALF) {
        interval->low -= HALF;
        interval->high -= HALF;
        value -= HALF;
      } else if (interval->low >= QUARTER && interval->high < HALF + QUARTER) {
        interval->low -= QUARTER;
        interval->high -= QUARTER;
        value -= QUARTER;
      } else {
        break;
      }
      interval->low = 2 * interval->low;
      interval->high = 2 * interval->high + 1;
      value = 2 * value + next_bit(bits, &position);
      show(interval);
      av_plane_move(interval->line, point, value, LINE);
    }
  }
  av_set(t, "scaled", av_null());
  av_notef(t, "%c marks the end of the message: the decoder stops", end);
  return av_text_str(decoded);
}

static void run(const AvJson *input, AvTracer *t) {
  const char *symbols = av_get_str(input, "symbols");  // the last one marks the end of the message
  av_legend(t, "done", "Encoded");
  av_legend(t, "path", "Chosen symbol");
  AvGrid *model = build_model(symbols, av_as_ints(av_get(input, "counts")), t);
  AvText *message = av_text(t, "message", av_get_str(input, "message"));
  AvText *bits = av_text(t, "bits", "");
  Interval interval;
  init_interval(&interval, symbols, model, t);
  encode(message, &interval, bits, t);
  av_notef(t, "%d symbols became %d bits", av_text_size(message), av_text_size(bits));
  reset(&interval);
  AvText *decoded = av_text(t, "decoded", "");
  decode(bits, &interval, decoded, t);
}

ALGOVIZ_TOPIC("strings/arithmetic-coding", run);
