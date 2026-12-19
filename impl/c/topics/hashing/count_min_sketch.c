// A Count-Min sketch: a small table of counters that says how often each item of a stream
// has occurred, never too low and seldom much too high, without storing the items.
#include "algoviz/topic.h"

static const int64_t prime = 2147483647;  // 2^31 - 1
// Row r hashes with ((a[r] * code + b[r]) mod prime) mod columns: a different function for each row.
static const int64_t a[] = {742938285, 950706376, 1226874159, 62089911};
static const int64_t b[] = {11, 23, 37, 59};

// A number computed from every letter of the word, in order.
static int64_t code_of(const char *word) {
  int64_t h = 0;
  for (const char *letter = word; *letter != '\0'; letter++) {
    h = (h * 31 + (unsigned char)*letter) & 0x7FFFFFFF;  // keep 31 bits: the same in every language
  }
  return h;
}

// Counts of the items of a stream, in `rows` rows of `columns` counters. At most four rows.
typedef struct {
  AvTracer *t;
  int rows;
  int columns;
  AvGrid *counters;
  AvInts touched;  // the columns marked for the last item, one in each row
} CountMinSketch;

static CountMinSketch count_min_sketch(AvTracer *t, int rows, int columns) {
  const char **row_names = AV_NEW(const char *, rows);
  for (int row = 0; row < rows; ++row) {
    row_names[row] = av_format("h%d", row + 1);
  }
  const char **column_names = AV_NEW(const char *, columns);
  for (int column = 0; column < columns; ++column) {
    column_names[column] = av_format("%d", column);
  }
  // An empty cell is a counter at zero.
  CountMinSketch sketch = {t, rows, columns, av_table(t, "counters", row_names, rows, column_names, columns), {0}};
  return sketch;
}

// The hash function of a row: which of the row's counters belongs to the word.
static int column(const CountMinSketch *sketch, int row, const char *word) {
  return (int)(((a[row] * code_of(word) + b[row]) % prime) % sketch->columns);
}

// Hash the word once for each row and mark its counter in every row.
static const int *locate(CountMinSketch *sketch, const char *word) {
  for (int row = 0; row < sketch->touched.len; ++row) {
    av_grid_mark(sketch->counters, row, sketch->touched.items[row], "idle");
  }
  sketch->touched.len = 0;
  const char *listed = "";
  for (int row = 0; row < sketch->rows; ++row) {
    av_push(&sketch->touched, column(sketch, row, word));
    listed = av_format("%s%s%d", listed, row > 0 ? ", " : "", av_last(&sketch->touched));
  }
  av_set(sketch->t, "hash", av_str(av_format("%s: columns %s", word, listed)));
  for (int row = 0; row < sketch->rows; ++row) {
    av_grid_mark(sketch->counters, row, sketch->touched.items[row], "active");
  }
  return sketch->touched.items;
}

// Count one more occurrence of the word: add one to its counter in every row.
static void add(CountMinSketch *sketch, const char *word) {
  const int *columns = locate(sketch, word);
  for (int row = 0; row < sketch->rows; ++row) {
    av_grid_set(sketch->counters, row, columns[row], av_grid_value(sketch->counters, row, columns[row]) + 1);
  }
}

// How often the word was added: the smallest of its counters. Never less than the truth.
static int estimate(CountMinSketch *sketch, const char *word) {
  const int *columns = locate(sketch, word);
  int smallest = av_grid_get(sketch->counters, 0, columns[0]);
  const char *seen = av_format("%d", smallest);
  for (int row = 1; row < sketch->rows; ++row) {
    int count = av_grid_get(sketch->counters, row, columns[row]);
    seen = av_format("%s, %d", seen, count);
    if (count < smallest) {
      smallest = count;
    }
  }
  av_set(sketch->t, "estimate", av_str(av_format("min(%s) = %d", seen, smallest)));
  return smallest;
}

static void run(const AvJson *input, AvTracer *t) {
  CountMinSketch sketch = count_min_sketch(t, (int)av_get_int(input, "rows"), (int)av_get_int(input, "columns"));
  // The exact counts, which the sketch exists to avoid storing: truth.items[k] is the count of words.items[k].
  AvStrs words = {0};
  AvInts truth = {0};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    const char *word = av_at_str(operation, 1);
    if (strcmp(name, "add") == 0) {
      add(&sketch, word);
      int found = av_strs_index(&words, word);
      if (found == -1) {
        av_push(&words, word);
        av_push(&truth, 1);
      } else {
        truth.items[found] += 1;
      }
    } else if (strcmp(name, "estimate") == 0) {
      int guess = estimate(&sketch, word);
      int found = av_strs_index(&words, word);
      int count = found == -1 ? 0 : truth.items[found];
      const char *report = av_format("%s: the estimate is %d and the true count is %d", word, guess, count);
      if (guess == count) {
        av_notef(t, "%s: exact", report);
      } else {
        av_notef(t, "%s: %d too high", report, guess - count);
      }
    }
  }
}

ALGOVIZ_TOPIC("hashing/count-min-sketch", run);
