// Asymmetric numeral systems (rANS): the whole message lives in one integer, the state. Coding a
// symbol of frequency f out of a total M multiplies the state by about M / f, so it gains about
// log2(M / f) bits; renormalising shifts low bits out to a stream so the state stays small.
//
// The encoder works through the message backwards and the decoder pops the symbols off forwards,
// reading the shifted-out bits back in the opposite order, like a stack. Everything is integer
// arithmetic: frequencies out of a small total, a state below 2 * LOWER.
#include "algoviz/topic.h"

enum { FREQ = 0, START = 1, HUFFMAN = 2 };  // the rows of the model
enum { SCALE = 2 };  // the state is kept in [LOWER, 2 * LOWER) with LOWER = SCALE * total

// The value in binary digits, most significant first.
static const char *binary(int value) {
  const char *digits = "";
  while (value > 0) {
    digits = av_format("%c%s", (char)('0' + value % 2), digits);
    value /= 2;
  }
  return digits[0] == '\0' ? "0" : digits;
}

// The code length of each symbol in a Huffman code for these frequencies, for comparison.
//
// Merge the two lightest groups until one is left; every merge adds a bit to each symbol in
// them. Ties go to the group that comes first.
static int *huffman_lengths(const int *freqs, int n) {
  AV_VEC(AvInts) groups = {0};
  for (int s = 0; s < n; s++) {
    AvInts group = {0};
    av_push(&group, s);
    av_push(&groups, group);
  }
  AvInts weights = {0};
  for (int s = 0; s < n; s++) av_push(&weights, freqs[s]);
  int *lengths = AV_NEW(int, n);
  while (groups.len > 1) {
    int a = 0;
    for (int g = 1; g < groups.len; g++) {
      if (weights.items[g] < weights.items[a]) a = g;
    }
    int b = a == 0 ? 1 : 0;
    for (int g = 0; g < groups.len; g++) {
      if (g != a && weights.items[g] < weights.items[b]) b = g;
    }
    int first = a < b ? a : b, second = a > b ? a : b;
    for (int k = 0; k < groups.items[a].len; k++) lengths[groups.items[a].items[k]]++;
    for (int k = 0; k < groups.items[b].len; k++) lengths[groups.items[b].items[k]]++;
    AvInts merged = groups.items[second];
    for (int k = 0; k < merged.len; k++) av_push(&groups.items[first], merged.items[k]);
    weights.items[first] += weights.items[second];
    av_remove(&groups, second);
    av_remove(&weights, second);
  }
  for (int s = 0; s < n; s++) lengths[s] = lengths[s] > 1 ? lengths[s] : 1;
  return lengths;
}

// Each symbol's frequency, where its slots start, and its Huffman code length.
static AvGrid *build_model(const char *symbols, const int *freqs, AvTracer *t) {
  int size = (int)strlen(symbols);
  const char **labels = AV_NEW(const char *, size);
  for (int k = 0; k < size; k++) labels[k] = av_format("%c", symbols[k]);
  AvGrid *model = av_table(t, "model", ((const char *[]){"freq", "start", "Huffman bits"}), 3, labels, size);
  int *lengths = huffman_lengths(freqs, size);
  int below = 0;
  for (int column = 0; column < size; column++) {
    av_grid_set(model, FREQ, column, freqs[column]);
    av_grid_set(model, START, column, below);
    av_grid_set(model, HUFFMAN, column, lengths[column]);
    below += freqs[column];
  }
  return model;
}

static int column_of(const char *symbols, char ch) { return (int)(strchr(symbols, ch) - symbols); }

// Push the symbols onto the state, last symbol first. Returns the final state.
static int encode(AvText *message, const char *symbols, AvGrid *model, int total, AvText *slots, AvText *state,
                  AvText *bits, AvTracer *t) {
  int lower = SCALE * total;
  int x = lower;
  for (int i = av_text_size(message) - 1; i >= 0; i--) {
    int column = column_of(symbols, av_text_get(message, i));
    int f = av_grid_get(model, FREQ, column);
    int start = av_grid_get(model, START, column);
    // Renormalise: shift bits out until coding the symbol will land in [lower, 2 * lower).
    while (x >= 2 * SCALE * f) {
      int bit = x % 2;
      x /= 2;
      av_text_remove(state, av_text_size(state) - 1, 1);
      av_text_append(bits, av_format("%d", bit));
    }
    // The symbol's x-th slot: x / f full rounds of the total, then slot x % f of its own.
    x = (x / f) * total + start + x % f;
    av_text_splice(state, 0, av_text_size(state), binary(x));
    av_text_pointer(slots, "slot", x % total);
    av_set(t, "state", av_int(x));
    av_text_mark(message, i, "done");
  }
  return x;
}

// Pop the symbols off the state, first symbol first, reading bits back in from the end of the stream.
static int decode(int x, int count, const char *symbols, AvGrid *model, int total, AvText *slots, AvText *state,
                  AvText *bits, AvText *decoded, AvTracer *t) {
  int lower = SCALE * total;
  for (int k = 0; k < count; k++) {
    int slot = x % total;
    av_text_pointer(slots, "slot", slot);
    char symbol = av_text_get(slots, slot);  // the slot says which symbol was pushed last
    int column = column_of(symbols, symbol);
    int f = av_grid_get(model, FREQ, column);
    int start = av_grid_get(model, START, column);
    x = f * (x / total) + slot - start;
    av_text_splice(state, 0, av_text_size(state), binary(x));
    av_text_append(decoded, av_format("%c", symbol));
    while (x < lower) {
      int bit = av_text_peek(bits, av_text_size(bits) - 1) - '0';
      av_text_remove(bits, av_text_size(bits) - 1, 1);
      x = 2 * x + bit;
      av_text_append(state, av_format("%d", bit));
    }
    av_set(t, "state", av_int(x));
  }
  return x;
}

// The number to two decimal places, written the same way in every language.
static const char *decimal(double value) {
  int hundredths = (int)(value * 100.0 + 0.5);
  return av_format("%d.%d%d", hundredths / 100, hundredths % 100 / 10, hundredths % 10);
}

static void run(const AvJson *input, AvTracer *t) {
  const char *symbols = av_get_str(input, "symbols");
  const int *freqs = av_as_ints(av_get(input, "freqs"));
  int size = (int)strlen(symbols);
  av_legend(t, "done", "Coded");
  AvGrid *model = build_model(symbols, freqs, t);
  int total = 0;
  for (int s = 0; s < av_len(av_get(input, "freqs")); s++) total += freqs[s];
  const char *all_slots = "";
  for (int s = 0; s < size; s++) {
    for (int k = 0; k < freqs[s]; k++) all_slots = av_format("%s%c", all_slots, symbols[s]);
  }
  AvText *slots = av_text(t, "slots", all_slots);
  AvText *message = av_text(t, "message", av_get_str(input, "message"));
  AvText *state = av_text(t, "state", binary(SCALE * total));
  AvText *bits = av_text(t, "bits", "");
  av_set(t, "state", av_int(SCALE * total));
  int x = encode(message, symbols, model, total, slots, state, bits, t);

  // Sizes: the bits shifted out, plus the final state without its leading 1, which is always there.
  int state_bits = (int)strlen(binary(SCALE * total)) - 1;
  int ans = av_text_size(bits) + state_bits;
  int huffman = 0;
  double entropy = 0.0;
  for (const char *p = av_text_str(message); *p != '\0'; p++) {
    int column = column_of(symbols, *p);
    huffman += av_grid_value(model, HUFFMAN, column);
    entropy += (av_log(total) - av_log(freqs[column])) / av_log(2.0);
  }
  av_set(t, "rANS bits", av_int(ans));
  av_set(t, "Huffman bits", av_int(huffman));
  av_set(t, "entropy", av_str(decimal(entropy)));
  av_notef(t, "%d symbols: %d bits shifted out and %d for the state, %d in all; Huffman needs %d, the entropy is %s",
           av_text_size(message), av_text_size(bits), state_bits, ans, huffman, decimal(entropy));

  AvText *decoded = av_text(t, "decoded", "");
  x = decode(x, av_text_size(message), symbols, model, total, slots, state, bits, decoded, t);
  av_notef(t, "The state is back at %d, where encoding began, and every bit has been read back", x);
}

ALGOVIZ_TOPIC("strings/asymmetric-numeral-systems", run);
