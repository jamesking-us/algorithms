// A quotient filter: a compact table of hash fingerprints that answers "was this word added?"
// with "definitely not" or "probably yes". Each fingerprint is split into a quotient, which picks
// a slot, and a remainder, which is stored; three bits per slot say where each remainder belongs.
#include "algoviz/topic.h"

enum {
  OCCUPIED = 0,  // the rows of the table
  CONTINUATION = 1,
  SHIFTED = 2,
  REMAINDER = 3,
};

// A number computed from every letter of the word.
static int64_t hash_of(const char *word) {
  int64_t h = 0;
  for (const char *letter = word; *letter != '\0'; letter++) {
    h = (h * 31 + (unsigned char)*letter) & 0x7FFFFFFF;  // keep 31 bits: the same in every language
  }
  return h;
}

// The top `bits` bits of the word's hash, multiplied by a constant to mix the letters together.
static int fingerprint_of(const char *word, int bits) {
  uint64_t mixed = (uint64_t)hash_of(word) * 2654435761ULL % 4294967296ULL;
  return (int)(mixed >> (32 - bits));
}

// x written in `width` binary digits.
static const char *binary(int x, int width) {
  char *digits = AV_NEW(char, width + 1);
  for (int k = width - 1; k >= 0; k--) {
    digits[width - 1 - k] = ((x >> k) & 1) == 1 ? '1' : '0';
  }
  return digits;
}

// A set of words kept as fingerprints of q + r bits in 2^q slots.
//
// The top q bits of a fingerprint, its quotient, name its home slot; the slot stores only
// the low r bits, its remainder. Remainders with the same quotient sit together in a run, runs
// sit in order of quotient, and a run is pushed right when the slots it wants are taken. In each
// slot, `occupied` says some fingerprint has this slot as its home, `continuation` that the
// remainder here is not the first of its run, and `shifted` that it is not in its home slot.
typedef struct {
  AvTracer *t;
  int q;
  int r;
  int size;
  AvGrid *slots;
  int count;
  AvInts marked;  // cells the last operation marked, as row * size + slot
  bool walked;    // whether the last operation showed where a cluster and a run start
} QuotientFilter;

static QuotientFilter quotient_filter(AvTracer *t, int quotient_bits, int remainder_bits) {
  int size = 1 << quotient_bits;
  const char **labels = AV_NEW(const char *, size);
  for (int slot = 0; slot < size; slot++) {
    labels[slot] = av_format("%d", slot);
  }
  QuotientFilter filter = {t, quotient_bits, remainder_bits, size, NULL, 0, {0}, false};
  filter.slots = av_table(t, "slots", ((const char *const[]){"occupied", "continuation", "shifted", "remainder"}), 4,
                          labels, size);
  av_legend(t, "target", "Home slot");
  av_legend(t, "path", "Run");
  av_legend(t, "done", "Match");
  return filter;
}

// The word's quotient and remainder, shown in binary.
static void split(QuotientFilter *filter, const char *word, int *quotient, int *remainder) {
  int fingerprint = fingerprint_of(word, filter->q + filter->r);
  *quotient = fingerprint >> filter->r;
  *remainder = fingerprint & ((1 << filter->r) - 1);
  av_set(filter->t, "fingerprint",
         av_str(av_format("%s: %s %s, quotient %d, remainder %d", word, binary(*quotient, filter->q),
                          binary(*remainder, filter->r), *quotient, *remainder)));
}

static bool bit(QuotientFilter *filter, int row, int slot) { return av_grid_get(filter->slots, row, slot) == 1; }

// Set or clear one bit, writing only if it changes. A clear bit is shown empty.
static void write_bit(QuotientFilter *filter, int row, int slot, bool on) {
  if (on && av_grid_value(filter->slots, row, slot) == 0) {
    av_grid_set(filter->slots, row, slot, 1);
  } else if (!on && av_grid_value(filter->slots, row, slot) == 1) {
    av_grid_clear(filter->slots, row, slot);
  }
}

// A slot holds no remainder exactly when all three of its bits are clear.
static bool is_empty(QuotientFilter *filter, int slot) {
  return !bit(filter, OCCUPIED, slot) && !bit(filter, CONTINUATION, slot) && !bit(filter, SHIFTED, slot);
}

static int next(const QuotientFilter *filter, int slot) { return (slot + 1) % filter->size; }

// The slot where the run of `quotient` starts, or would start. Its occupied bit must be set.
//
// Walk back to the start of the cluster, the nearest slot whose remainder is not shifted.
// From there, runs come in order of quotient: skip one run for each occupied slot passed
// on the way forward to the home slot.
static int run_start(QuotientFilter *filter, int quotient) {
  int b = quotient;
  while (bit(filter, SHIFTED, b)) {
    b = (b + filter->size - 1) % filter->size;
  }
  av_set(filter->t, "cluster start", av_int(b));
  int s = b;
  while (b != quotient) {
    s = next(filter, s);  // skip the rest of the run that starts at s
    while (bit(filter, CONTINUATION, s)) {
      s = next(filter, s);
    }
    b = next(filter, b);  // and go on to the next home slot that has a run
    while (!bit(filter, OCCUPIED, b)) {
      b = next(filter, b);
    }
  }
  av_set(filter->t, "run start", av_int(s));
  filter->walked = true;
  return s;
}

// Put a remainder in slot s, first moving everything from s up to the next empty slot one to the right.
static void insert_at(QuotientFilter *filter, int s, int remainder, bool continuation, bool shifted) {
  int e = s;
  while (!is_empty(filter, e)) {
    e = next(filter, e);
  }
  int last = (e + filter->size - 1) % filter->size;
  if (last == s) {
    av_notef(filter->t, "Make room: move the remainder in slot %d one slot right", s);
  } else if (e != s) {
    av_notef(filter->t, "Make room: move the remainders in slots %d to %d one slot right", s, last);
  }
  int j = e;
  while (j != s) {
    int i = (j + filter->size - 1) % filter->size;
    int moved = av_grid_get(filter->slots, REMAINDER, i);
    av_grid_set(filter->slots, REMAINDER, j, moved);
    write_bit(filter, CONTINUATION, j, av_grid_value(filter->slots, CONTINUATION, i) == 1);
    write_bit(filter, SHIFTED, j, true);  // one slot further from its home than before
    j = i;
  }
  av_grid_set(filter->slots, REMAINDER, s, remainder);
  write_bit(filter, CONTINUATION, s, continuation);
  write_bit(filter, SHIFTED, s, shifted);
}

static void mark(QuotientFilter *filter, int row, int slot, const char *state) {
  av_grid_mark(filter->slots, row, slot, state);
  int cell = row * filter->size + slot;
  if (!av_ints_contains(&filter->marked, cell)) {
    av_push(&filter->marked, cell);
  }
}

// Clear what the last operation marked and showed.
static void clear_marks(QuotientFilter *filter) {
  for (int k = 0; k < filter->marked.len; k++) {
    int cell = filter->marked.items[k];
    av_grid_mark(filter->slots, cell / filter->size, cell % filter->size, "idle");
  }
  filter->marked.len = 0;
  if (filter->walked) {
    av_set(filter->t, "cluster start", av_null());
    av_set(filter->t, "run start", av_null());
    filter->walked = false;
  }
}

// False means the word was never added. True means it probably was.
static bool might_contain(QuotientFilter *filter, const char *word) {
  clear_marks(filter);
  int quotient;
  int remainder;
  split(filter, word, &quotient, &remainder);
  mark(filter, OCCUPIED, quotient, "target");
  if (!bit(filter, OCCUPIED, quotient)) {
    av_notef(filter->t, "%s: definitely not added, because no fingerprint has slot %d as its home", word, quotient);
    return false;
  }
  int s = run_start(filter, quotient);
  while (true) {
    mark(filter, REMAINDER, s, "path");
    if (av_grid_get(filter->slots, REMAINDER, s) == remainder) {
      mark(filter, REMAINDER, s, "done");
      av_notef(filter->t, "%s: probably added, because its run holds remainder %d", word, remainder);
      return true;
    }
    s = next(filter, s);
    if (!bit(filter, CONTINUATION, s)) {
      break;
    }
  }
  av_notef(filter->t, "%s: definitely not added, because its run has no remainder %d", word, remainder);
  return false;
}

// Store the word's fingerprint. Returns false if it is already there or no slot is free.
static bool add(QuotientFilter *filter, const char *word) {
  clear_marks(filter);
  int quotient;
  int remainder;
  split(filter, word, &quotient, &remainder);
  mark(filter, OCCUPIED, quotient, "target");
  if (filter->count == filter->size) {
    av_note(filter->t, "Every slot is taken: the filter is full");
    return false;
  }
  if (is_empty(filter, quotient)) {
    av_grid_set(filter->slots, REMAINDER, quotient, remainder);
    write_bit(filter, OCCUPIED, quotient, true);
    filter->count++;
    av_notef(filter->t, "Slot %d is empty: the remainder goes straight into its home", quotient);
    return true;
  }
  bool has_run = bit(filter, OCCUPIED, quotient);
  write_bit(filter, OCCUPIED, quotient, true);  // set first, so the walk below stops at this slot
  int s = run_start(filter, quotient);
  if (has_run) {
    av_notef(filter->t, "Slot %d already has a run, starting at slot %d: the remainder joins its end", quotient, s);
    // Look along the run for the remainder, and add it after the run's last remainder.
    while (true) {
      mark(filter, REMAINDER, s, "path");
      if (av_grid_get(filter->slots, REMAINDER, s) == remainder) {
        av_notef(filter->t, "Remainder %d is already in the run: nothing to add", remainder);
        return false;
      }
      s = next(filter, s);
      if (!bit(filter, CONTINUATION, s)) {
        break;
      }
    }
  } else {
    av_notef(filter->t, "Slot %d gets a new run, at slot %d: after the runs of the home slots before it", quotient, s);
  }
  insert_at(filter, s, remainder, has_run, s != quotient);
  filter->count++;
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  int quotient_bits = (int)av_get_int(input, "quotient_bits");
  int remainder_bits = (int)av_get_int(input, "remainder_bits");
  QuotientFilter words = quotient_filter(t, quotient_bits, remainder_bits);
  AvStrs added = {0};
  int width = quotient_bits + remainder_bits;
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    const char *word = av_at_str(operation, 1);
    if (strcmp(name, "add") == 0) {
      add(&words, word);
      av_push(&added, word);
    } else if (strcmp(name, "query") == 0) {
      if (might_contain(&words, word) && !av_strs_contains(&added, word)) {
        for (int j = 0; j < added.len; j++) {
          if (fingerprint_of(added.items[j], width) == fingerprint_of(word, width)) {
            av_notef(t, "A false positive: %s was never added, but %s has the same fingerprint", word, added.items[j]);
            break;
          }
        }
      }
    }
  }
}

ALGOVIZ_TOPIC("hashing/quotient-filter", run);
