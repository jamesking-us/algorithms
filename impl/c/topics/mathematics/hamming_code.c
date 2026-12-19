// Hamming code: four data bits protected by three parity bits, so that any single flipped bit can be
// found and put right. The parity bits sit at positions 1, 2 and 4; parity bit p covers every position
// whose number has p in its binary form. The checks that fail on arrival add up to the position of the
// flipped bit. An eighth bit, the parity of all the others, tells one flipped bit from two.
#include <stdbool.h>
#include <string.h>

#include "algoviz/topic.h"

static const int PARITY[] = {1, 2, 4};   // positions of the parity bits: the powers of two
static const int DATA[] = {3, 5, 6, 7};  // positions of the data bits: all the others
enum { OVERALL = 8 };                    // position of the extra parity bit of the extended code
enum { BINARY, SENT, RECEIVED, DECODED };  // rows of the codeword table

// One codeword on its way from sender to receiver. Positions count from 1; column c is position c + 1.
typedef struct {
  bool extended;
  AvTracer *t;
  int length;
  AvGrid *word;
  AvGrid *checks;
} Hamming;

static Hamming hamming_new(bool extended, AvTracer *t) {
  const char *positions[] = {"1 p1", "2 p2", "3 d1", "4 p4", "5 d2", "6 d3", "7 d4", "8 p8"};
  const char *check_names[] = {"check 1", "check 2", "check 4", "check all"};
  Hamming code;
  code.extended = extended;
  code.t = t;
  code.length = extended ? 8 : 7;
  code.word = av_table(t, "codeword", ((const char *[]){"binary", "sent", "received", "decoded"}), 4, positions,
                       extended ? 8 : 7);
  code.checks = av_table(t, "checks", check_names, extended ? 4 : 3, ((const char *[]){"fails"}), 1);
  for (int position = 1; position < 8; position++) {
    char digits[4] = {0};
    const int bits[] = {4, 2, 1};
    for (int k = 0; k < 3; k++) digits[k] = (position & bits[k]) ? '1' : '0';
    av_grid_set_text(code.word, BINARY, position - 1, digits);
  }
  return code;
}

// 1 if an odd number of the given positions hold a 1.
static int parity(Hamming *code, int row, const int *positions, int n) {
  int odd = 0;
  for (int k = 0; k < n; k++) {
    odd ^= av_grid_get(code->word, row, positions[k] - 1);
  }
  return odd;
}

// Place the data bits, then set each parity bit so that the positions it covers hold an even number of 1s.
static AvInts encode(Hamming *code, const int *data) {
  for (int k = 0; k < 4; k++) {
    av_grid_set(code->word, SENT, DATA[k] - 1, data[k]);
  }
  for (int i = 0; i < 3; i++) {
    const int p = PARITY[i];
    AvInts covered = {0};
    for (int position = 1; position < 8; position++) {
      if ((position & p) && position != p) av_push(&covered, position);
    }
    const int bit = parity(code, SENT, covered.items, covered.len);
    av_grid_set(code->word, SENT, p - 1, bit);
  }
  if (code->extended) {
    const int bit = parity(code, SENT, ((const int[]){1, 2, 3, 4, 5, 6, 7}), 7);
    av_grid_set(code->word, SENT, OVERALL - 1, bit);
  }
  AvInts sent = {0};
  for (int c = 0; c < code->length; c++) av_push(&sent, av_grid_value(code->word, SENT, c));
  return sent;
}

// Copy the codeword to the receiver, flipping the bits at the given positions on the way.
static void transmit(Hamming *code, const int *flips, int nflips) {
  for (int c = 0; c < code->length; c++) {
    av_grid_set(code->word, RECEIVED, c, av_grid_value(code->word, SENT, c));
  }
  for (int k = 0; k < nflips; k++) {
    const int position = flips[k];
    av_grid_set(code->word, RECEIVED, position - 1, 1 - av_grid_value(code->word, RECEIVED, position - 1));
    av_grid_mark(code->word, RECEIVED, position - 1, "target");
  }
}

// Run the three checks on the received word. The numbers of the checks that fail, added up.
static int syndrome_of(Hamming *code) {
  int total = 0;
  for (int i = 0; i < 3; i++) {
    const int p = PARITY[i];
    AvInts covered = {0};
    for (int position = 1; position < 8; position++) {
      if (position & p) av_push(&covered, position);
    }
    const int fails = parity(code, RECEIVED, covered.items, covered.len);
    av_grid_set(code->checks, i, 0, fails);
    if (fails) {
      av_grid_mark(code->checks, i, 0, "target");
      total += p;
    }
  }
  av_set(code->t, "syndrome", av_int(total));
  return total;
}

// Put the data bits the receiver settles on in data and return true, or return false if it can tell that it
// cannot correct the word.
static bool decode(Hamming *code, int data[4]) {
  const int syndrome = syndrome_of(code);
  int wrong = syndrome;  // the position the decoder will flip back; 0 for none
  if (code->extended) {
    const int odd = parity(code, RECEIVED, ((const int[]){1, 2, 3, 4, 5, 6, 7, 8}), 8);
    av_grid_set(code->checks, 3, 0, odd);
    if (odd) {
      av_grid_mark(code->checks, 3, 0, "target");
      if (syndrome == 0) wrong = OVERALL;  // the three checks pass: the extra parity bit itself was hit
    } else if (syndrome != 0) {
      av_notef(code->t,
               "The checks point at position %d, but the parity of all eight bits is even: two bits were flipped. "
               "Detected, not corrected",
               syndrome);
      return false;
    }
  }
  if (wrong == 0) {
    av_note(code->t, "Every check passes: the word is accepted as it is");
  } else if (wrong == OVERALL) {
    av_note(code->t, "Only the parity of all eight bits is odd: bit 8 itself was flipped");
  } else {
    AvStrs failed = {0};
    for (int i = 0; i < 3; i++) {
      if (syndrome & PARITY[i]) av_push(&failed, av_format("%d", PARITY[i]));
    }
    if (failed.len == 1) {
      av_notef(code->t, "Only check %d fails: flip bit %d back", syndrome, syndrome);
    } else {
      const char *sum = failed.items[0];
      for (int k = 1; k < failed.len; k++) sum = av_format("%s + %s", sum, failed.items[k]);
      av_notef(code->t, "The failing checks add up to %s = %d: flip bit %d back", sum, syndrome, syndrome);
    }
  }
  for (int c = 0; c < code->length; c++) {
    const int bit = av_grid_value(code->word, RECEIVED, c);
    av_grid_set(code->word, DECODED, c, c == wrong - 1 ? 1 - bit : bit);
  }
  if (wrong != 0) av_grid_mark(code->word, DECODED, wrong - 1, "done");
  for (int k = 0; k < 4; k++) data[k] = av_grid_value(code->word, DECODED, DATA[k] - 1);
  return true;
}

static const char *bits(const int *values, int n) {
  char *text = AV_NEW(char, n + 1);
  for (int k = 0; k < n; k++) text[k] = (char)('0' + values[k]);
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Flipped, or a failing check");
  av_legend(t, "done", "Corrected");
  const int *data = av_as_ints(av_get(input, "data"));
  const int *flips = av_as_ints(av_get(input, "flips"));
  const int nflips = av_len(av_get(input, "flips"));
  Hamming code = hamming_new(av_get_bool(input, "extended"), t);
  av_set(t, "data", av_str(bits(data, 4)));
  av_note(t,
          "Data bits go to positions 3, 5, 6 and 7. Each parity bit makes the positions it covers hold an even number "
          "of 1s");
  encode(&code, data);
  if (nflips > 0) {
    const char *which = av_format("bit %d", flips[0]);
    for (int k = 1; k < nflips; k++) which = av_format("%s and bit %d", which, flips[k]);
    av_notef(t, "In transit, noise flips %s", which);
  } else {
    av_note(t, "The word arrives as it was sent");
  }
  transmit(&code, flips, nflips);
  int decoded[4];
  if (decode(&code, decoded)) {
    av_set(t, "decoded data", av_str(bits(decoded, 4)));
    if (memcmp(decoded, data, sizeof decoded) != 0) {
      av_notef(t, "Decoded %s, but %s was sent: with two flips the checks point at a third bit, and the decoder cannot know",
               bits(decoded, 4), bits(data, 4));
    }
  }
}

ALGOVIZ_TOPIC("mathematics/hamming-code", run);
