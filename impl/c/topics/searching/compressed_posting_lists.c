// Compressed posting lists: the sorted ids of the documents that contain a word, stored as the
// gaps between them, and those gaps written with variable-byte or Elias-gamma codes. Two lists are
// intersected by merging, or by galloping through the long one when the other is short. Last, the
// first list is split into blocks of 2^b ids and each block stored the cheaper way, as a sorted
// array of offsets or as a bitmap, as Roaring bitmaps do.
#include "algoviz/topic.h"

enum { ID = 0, GAP = 1, VBYTE = 2, GAMMA = 3 };  // the rows of a posting list's table
enum { KIND = 0, BITS = 1 };  // the first columns of the containers table; offsets or bitmap bits follow
enum { WINDOW = 24 };  // the stream shows only its last bits, so that a long list stays readable

static int min_int(int a, int b) { return a < b ? a : b; }

// Variable-byte: seven bits of the number per byte, the eighth says whether another byte follows.
static int vbyte_bits(int gap) {
  int size = 8;
  while (gap >= 128) {
    gap /= 128;
    size += 8;
  }
  return size;
}

// Elias gamma: the number in binary, after as many 0s as it has digits after the first.
static char *gamma_code(int gap) {
  char digits[64];
  int n = 0;
  while (gap > 0) {
    digits[n++] = (char)('0' + gap % 2);
    gap /= 2;
  }
  char *code = AV_NEW(char, 2 * n + 1);
  int at = 0;
  for (int k = 0; k < n - 1; k++) code[at++] = '0';
  for (int k = n - 1; k >= 0; k--) code[at++] = digits[k];
  code[at] = '\0';
  return code;
}

// A table with the ids in its first row; the gaps and their code sizes are filled in by `encode`.
static AvGrid *posting_table(const char *word, const int *ids, int n, AvTracer *t) {
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  av_json_push(values, av_int_list(ids, n));
  for (int row = 0; row < 3; row++) {
    AvJson *empty = av_json_push(values, av_json(av_json_array()));
    for (int i = 0; i < n; i++) av_json_push(empty, av_null());
  }
  av_json_put(spec, "row_labels", av_str_list(((const char *[]){"id", "gap", "vbyte bits", "gamma bits"}), 4));
  AvJson *columns = av_json_put(spec, "col_labels", av_json(av_json_array()));
  for (int i = 0; i < n; i++) av_json_push(columns, av_str(av_format("%d", i)));
  return av_grid(t, word, spec);
}

// Write each id as its gap from the one before, and size the gap in both codes.
static void encode(const char *word, AvGrid *table, AvText *stream, AvTracer *t) {
  av_text_clear(stream);
  int previous = 0;
  int vbyte = 0;
  int gamma = 0;
  for (int i = 0; i < av_grid_cols(table); i++) {
    int doc = av_grid_get(table, ID, i);
    int gap = doc - previous;
    previous = doc;
    av_grid_set(table, GAP, i, gap);
    av_grid_set(table, VBYTE, i, vbyte_bits(gap));
    const char *code = gamma_code(gap);
    int length = (int)strlen(code);
    av_grid_set(table, GAMMA, i, length);
    int overflow = min_int(av_text_size(stream), av_text_size(stream) + length - WINDOW);
    if (overflow > 0) av_text_remove(stream, 0, overflow);  // the oldest bits scroll off the front
    av_text_append(stream, code);
    vbyte += vbyte_bits(gap);
    gamma += length;
  }
  int cols = av_grid_cols(table);
  av_notef(t, "%s: %d ids take %d bits as 32-bit numbers, %d as variable bytes, %d in Elias gamma", word, cols,
           32 * cols, vbyte, gamma);
}

// Walk both lists together, always advancing the one with the smaller id.
static AvInts merge(AvGrid *a, AvGrid *b, AvTracer *t) {
  AvInts found = {0};
  int comparisons = 0;
  int i = 0;
  int j = 0;
  while (i < av_grid_cols(a) && j < av_grid_cols(b)) {
    int x = av_grid_get(a, ID, i);
    int y = av_grid_get(b, ID, j);
    comparisons++;
    av_set(t, "comparisons", av_int(comparisons));
    if (x == y) {
      av_grid_mark(a, ID, i, "target");
      av_grid_mark(b, ID, j, "target");
      av_push(&found, x);
      i++;
      j++;
    } else if (x < y) {
      i++;
    } else {
      j++;
    }
  }
  av_notef(t, "Merging: %d comparisons, at most one per id of the two lists", comparisons);
  return found;
}

// For each id of the short list, look ahead in the long one 1, 2, 4, 8 ... places, then binary search.
static AvInts gallop(AvGrid *long_list, AvGrid *short_list, AvTracer *t) {
  AvInts found = {0};
  int probes = 0;
  int lo = 0;  // everything in the long list before lo is smaller than the ids still to find
  int n = av_grid_cols(long_list);
  for (int j = 0; j < av_grid_cols(short_list); j++) {
    int y = av_grid_get(short_list, ID, j);
    int below = lo - 1;  // the last position known to hold an id smaller than y
    int step = 1;
    int high = n;  // the first position known to hold an id of at least y, or n
    while (lo + step - 1 < n) {
      int probe = lo + step - 1;
      probes++;
      av_grid_mark(long_list, ID, probe, "visited");
      if (av_grid_get(long_list, ID, probe) >= y) {
        high = probe;
        break;
      }
      below = probe;
      step *= 2;
    }
    int left = below + 1;
    int right = high;
    while (left < right) {
      int middle = (left + right) / 2;
      probes++;
      av_grid_mark(long_list, ID, middle, "visited");
      if (av_grid_get(long_list, ID, middle) >= y) {
        right = middle;
      } else {
        left = middle + 1;
      }
    }
    av_set(t, "probes", av_int(probes));
    if (left < n && av_grid_value(long_list, ID, left) == y) {
      av_grid_mark(long_list, ID, left, "target");
      av_push(&found, y);
      lo = left + 1;
    } else {
      lo = left;
    }
  }
  av_notef(t, "Galloping: %d probes of the long list", probes);
  return found;
}

// Split the ids into blocks of 2^b and store each block as an array of offsets or as a bitmap.
static void containers(const char *word, AvGrid *table, int block_bits, AvTracer *t) {
  int size = 1 << block_bits;
  const char **columns = AV_NEW(const char *, size + 2);
  columns[0] = "kind";
  columns[1] = "bits";
  for (int offset = 0; offset < size; offset++) columns[2 + offset] = av_format("%d", offset);
  static const char *const no_rows[] = {""};
  AvGrid *store = av_table(t, av_format("%s containers", word), no_rows, 0, columns, size + 2);
  int total = 0;
  int i = 0;
  AvInts members = {0};
  while (i < av_grid_cols(table)) {
    int block = av_grid_value(table, ID, i) / size;
    members.len = 0;
    while (i < av_grid_cols(table) && av_grid_value(table, ID, i) / size == block) {
      av_push(&members, av_grid_value(table, ID, i) % size);
      i++;
    }
    int row = av_grid_add_row(store, av_format("%d-%d", block * size, block * size + size - 1));
    // An array costs b bits per id, a bitmap one bit per possible id: take the smaller.
    int count = members.len;
    if (count * block_bits <= size) {
      av_grid_set_text(store, row, KIND, "array");
      av_grid_set(store, row, BITS, count * block_bits);
      for (int k = 0; k < count; k++) av_grid_set(store, row, BITS + 1 + k, members.items[k]);
      total += count * block_bits;
    } else {
      av_grid_set_text(store, row, KIND, "bitmap");
      av_grid_set(store, row, BITS, size);
      for (int k = 0; k < count; k++) av_grid_set(store, row, BITS + 1 + members.items[k], 1);
      total += size;
    }
  }
  av_notef(t, "%d containers hold the %d ids of %s in %d bits", av_grid_rows(store), av_grid_cols(table), word, total);
}

static const char *join(const AvInts *values) {
  const char *out = "";
  for (int i = 0; i < values->len; i++) out = av_format("%s%s%d", out, i > 0 ? ", " : "", values->items[i]);
  return out;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "In both");
  av_legend(t, "visited", "Probed");
  const AvJson *first = av_at(av_get(input, "lists"), 0);
  const AvJson *second = av_at(av_get(input, "lists"), 1);
  const AvJson *first_ids = av_get(first, "ids");
  const AvJson *second_ids = av_get(second, "ids");
  AvGrid *a = posting_table(av_get_str(first, "word"), av_as_ints(first_ids), av_len(first_ids), t);
  AvGrid *b = posting_table(av_get_str(second, "word"), av_as_ints(second_ids), av_len(second_ids), t);
  AvText *stream = av_text(t, "gamma stream", "");
  encode(av_get_str(first, "word"), a, stream, t);
  encode(av_get_str(second, "word"), b, stream, t);
  AvInts found = merge(a, b, t);
  AvGrid *long_list = av_grid_cols(a) >= av_grid_cols(b) ? a : b;
  AvGrid *short_list = av_grid_cols(a) >= av_grid_cols(b) ? b : a;
  AvInts again = gallop(long_list, short_list, t);
  bool same = again.len == found.len;
  for (int k = 0; same && k < found.len; k++) same = again.items[k] == found.items[k];
  if (!same) av_fail("galloping and merging disagree");
  av_set(t, "in both", av_str(found.len == 0 ? "none" : join(&found)));
  containers(av_get_str(first, "word"), a, (int)av_get_int(input, "block_bits"), t);
}

ALGOVIZ_TOPIC("searching/compressed-posting-lists", run);
