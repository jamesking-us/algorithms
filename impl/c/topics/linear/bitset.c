// Bitset: a set of small integers kept as the bits of a few machine words. Adding, removing and
// testing touch one bit; union, intersection and difference combine a whole word at a time.
#include "algoviz/topic.h"

enum {
  WORD = 8,      // bits per word: 64 on a real machine, 8 here so that every bit fits on screen
  VALUE = WORD,  // the table's last column holds each word as a number
};
static const char *const names[] = {"A", "B", "C"};

// A cell of the table that was marked, to be cleared before the next operation.
typedef struct {
  int row;
  int column;
} Cell;

typedef AV_VEC(Cell) Cells;

// Three sets of the integers 0 to universe-1: A, B and C, the result of combining A and B.
//
// Each set is `words` rows of the table, one per word. Element x lives in word x / WORD, at bit
// x % WORD; the row shows the word's bits, the highest on the left, and then the word as a number.
typedef struct {
  AvTracer *t;
  int words;
  AvGrid *table;
  Cells marked;
} Bitsets;

static int row_of(const Bitsets *sets, int s, int w) { return s * sets->words + w; }
static int column(int bit) { return WORD - 1 - bit; }

// The table as it starts: A and B from their members, C empty.
static AvJson *spec(const Bitsets *sets, const AvJson *a, const AvJson *b) {
  int *words = AV_NEW(int, 3 * sets->words);
  for (int k = 0; k < av_len(a); k++) {
    int x = (int)av_at_int(a, k);
    words[row_of(sets, 0, x / WORD)] |= 1 << (x % WORD);
  }
  for (int k = 0; k < av_len(b); k++) {
    int x = (int)av_at_int(b, k);
    words[row_of(sets, 1, x / WORD)] |= 1 << (x % WORD);
  }
  AvJson *result = av_json_object();
  AvJson *values = av_json_put(result, "values", av_json(av_json_array()));
  for (int r = 0; r < 3 * sets->words; r++) {
    int word = words[r];
    AvJson *cells = av_json_push(values, av_json(av_json_array()));
    for (int bit = WORD - 1; bit >= 0; bit--) {
      if (((word >> bit) & 1) != 0) {
        av_json_push(cells, av_int(1));
      } else {
        av_json_push(cells, av_null());  // a 0 bit is shown as an empty cell
      }
    }
    av_json_push(cells, av_int(word));
  }
  AvStrs rows = {0};
  for (int s = 0; s < 3; s++) {
    for (int w = 0; w < sets->words; w++) av_push(&rows, av_format("%s word %d", names[s], w));
  }
  AvStrs columns = {0};
  for (int bit = WORD - 1; bit >= 0; bit--) av_push(&columns, av_format("%d", bit));
  av_push(&columns, "value");
  av_json_put(result, "row_labels", av_str_list(rows.items, rows.len));
  av_json_put(result, "col_labels", av_str_list(columns.items, columns.len));
  return result;
}

static Bitsets bitsets(AvTracer *t, int universe, const AvJson *a, const AvJson *b) {
  Bitsets sets = {t, (universe + WORD - 1) / WORD, NULL, {0}};
  sets.table = av_grid(t, "bits", spec(&sets, a, b));
  return sets;
}

// Write a word back, and show each bit that changed.
static void store(Bitsets *sets, int row, int word) {
  int old = av_grid_value(sets->table, row, VALUE);
  av_grid_set(sets->table, row, VALUE, word);
  for (int bit = 0; bit < WORD; bit++) {
    int mask = 1 << bit;
    if ((old & mask) != (word & mask)) {
      if ((word & mask) != 0) {
        av_grid_set(sets->table, row, column(bit), 1);
      } else {
        av_grid_clear(sets->table, row, column(bit));
      }
    }
  }
}

static void mark(Bitsets *sets, int row, int bit, const char *state) {
  av_grid_mark(sets->table, row, column(bit), state);
  av_push(&sets->marked, (Cell){row, column(bit)});
}

// Set bit x % WORD of word x / WORD.
static void add(Bitsets *sets, int s, int x) {
  int row = row_of(sets, s, x / WORD);
  int word = av_grid_get(sets->table, row, VALUE);
  store(sets, row, word | (1 << (x % WORD)));
  mark(sets, row, x % WORD, "active");
}

// Clear bit x % WORD of word x / WORD: AND with a mask that has every other bit set.
static void remove_element(Bitsets *sets, int s, int x) {
  int row = row_of(sets, s, x / WORD);
  int word = av_grid_get(sets->table, row, VALUE);
  store(sets, row, word & ~(1 << (x % WORD)));
  mark(sets, row, x % WORD, "active");
}

// Test bit x % WORD of word x / WORD.
static bool contains(Bitsets *sets, int s, int x) {
  int row = row_of(sets, s, x / WORD);
  int word = av_grid_get(sets->table, row, VALUE);
  bool found = ((word >> (x % WORD)) & 1) == 1;
  mark(sets, row, x % WORD, found ? "path" : "rejected");
  return found;
}

// C = A | B, A & B or A & ~B, one word at a time: a single instruction covers WORD elements.
static void combine(Bitsets *sets, const char *operation) {
  for (int w = 0; w < sets->words; w++) {
    int a = av_grid_get(sets->table, row_of(sets, 0, w), VALUE);
    int b = av_grid_get(sets->table, row_of(sets, 1, w), VALUE);
    int word;
    if (strcmp(operation, "union") == 0) {
      word = a | b;
    } else if (strcmp(operation, "intersection") == 0) {
      word = a & b;
    } else {
      word = a & ~b;
    }
    store(sets, row_of(sets, 2, w), word);
  }
}

// The number of elements: in each word, clear the lowest set bit until none is left.
static int count(Bitsets *sets, int s) {
  int total = 0;
  for (int w = 0; w < sets->words; w++) {
    int row = row_of(sets, s, w);
    int word = av_grid_get(sets->table, row, VALUE);
    while (word != 0) {
      int bit = 0;  // the number of zeros below the lowest set bit
      while (((word >> bit) & 1) == 0) bit++;
      mark(sets, row, bit, "done");
      word &= word - 1;  // subtracting 1 turns the lowest set bit off and the zeros below it on
      total++;
      av_set(sets->t, "count", av_int(total));
    }
  }
  return total;
}

static void clear_marks(Bitsets *sets) {
  for (int k = 0; k < sets->marked.len; k++) {
    av_grid_mark(sets->table, sets->marked.items[k].row, sets->marked.items[k].column, "idle");
  }
  sets->marked.len = 0;
}

static int index_of(const char *name) {
  for (int s = 0; s < 3; s++) {
    if (strcmp(names[s], name) == 0) return s;
  }
  return -1;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Changed");
  av_legend(t, "path", "Present");
  av_legend(t, "rejected", "Absent");
  av_legend(t, "done", "Counted");
  Bitsets sets = bitsets(t, (int)av_get_int(input, "universe"), av_get(input, "a"), av_get(input, "b"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    clear_marks(&sets);
    const char *name = av_at_str(operation, 0);
    if (strcmp(name, "union") == 0 || strcmp(name, "intersection") == 0 || strcmp(name, "difference") == 0) {
      const char *symbol = strcmp(name, "union") == 0 ? "A | B" : strcmp(name, "intersection") == 0 ? "A & B" : "A & ~B";
      av_notef(t, "C = %s: %d word operations", symbol, sets.words);
      combine(&sets, name);
      continue;
    }
    const char *set_name = av_at_str(operation, 1);
    int s = index_of(set_name);
    if (strcmp(name, "add") == 0) {
      add(&sets, s, (int)av_at_int(operation, 2));
    } else if (strcmp(name, "remove") == 0) {
      remove_element(&sets, s, (int)av_at_int(operation, 2));
    } else if (strcmp(name, "contains") == 0) {
      int x = (int)av_at_int(operation, 2);
      bool found = contains(&sets, s, x);
      av_notef(t, "%d is %sin %s", x, found ? "" : "not ", set_name);
    } else {
      int total = count(&sets, s);
      av_notef(t, "%s has %d elements", set_name, total);
    }
  }
}

ALGOVIZ_TOPIC("linear/bitset", run);
