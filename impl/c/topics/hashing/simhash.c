// SimHash: a short fingerprint of a document in which similar documents get fingerprints that
// differ in few bits. Every word votes on every bit, by its hash and its weight, and the sign of
// each total is the bit.
#include "algoviz/topic.h"

static const char names[] = "ABCDEFGH";

static const char *name_of(int d) { return av_format("%c", names[d]); }

// A number computed from every letter of the word.
static int64_t hash_of(const char *word) {
  int64_t h = 0;
  for (const char *letter = word; *letter != '\0'; letter++) {
    h = (h * 31 + (unsigned char)*letter) & 0x7FFFFFFF;  // keep 31 bits: the same in every language
  }
  return h;
}

// The word's hash cut to `bits` bits: the top bits after multiplying by a constant to mix the letters.
static int word_hash(const char *word, int bits) {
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

// A word of a document, where it first appears, and how often it appears: its weight.
typedef struct {
  const char *word;
  int start;
  int weight;
} Feature;

typedef AV_VEC(Feature) Features;

// Each different word of the document, in order of first appearance.
static Features features(const char *document) {
  Features found = {0};
  int size = (int)strlen(document);
  int start = 0;
  while (start <= size) {
    const char *space = strchr(document + start, ' ');
    int end = space == NULL ? size : (int)(space - document);
    const char *word = av_format("%.*s", end - start, document + start);
    if (word[0] != '\0') {
      bool seen = false;
      for (int k = 0; k < found.len; k++) {
        if (strcmp(found.items[k].word, word) == 0) {
          found.items[k].weight++;
          seen = true;
        }
      }
      if (!seen) {
        av_push(&found, (Feature){word, start, 1});
      }
    }
    start = end + 1;
  }
  return found;
}

// Fingerprints of several documents. Each has two rows in the table: the running total
// for every bit, and the fingerprint read off from the signs. Column c is bit bits - 1 - c,
// so a row reads like the binary number.
typedef struct {
  AvTracer *t;
  int bits;
  AvText **texts;
  AvGrid *table;
} SimHash;

static SimHash sim_hash(AvTracer *t, const char *const *documents, int count, int bits) {
  SimHash simhash = {t, bits, AV_NEW(AvText *, count), NULL};
  for (int d = 0; d < count; d++) {
    simhash.texts[d] = av_text(t, av_format("document %s", name_of(d)), documents[d]);
  }
  const char **rows = AV_NEW(const char *, 2 * count);
  for (int d = 0; d < count; d++) {
    rows[2 * d] = av_format("%s totals", name_of(d));
    rows[2 * d + 1] = name_of(d);
  }
  const char **columns = AV_NEW(const char *, bits);
  for (int bit = bits - 1; bit >= 0; bit--) {
    columns[bits - 1 - bit] = av_format("%d", bit);
  }
  simhash.table = av_table(t, "bits", rows, 2 * count, columns, bits);
  av_legend(t, "rejected", "Differ");
  return simhash;
}

// Add up the words' votes on every bit, then keep the bits whose total is positive.
static int fingerprint(SimHash *simhash, int d) {
  AvText *text = simhash->texts[d];
  int bits = simhash->bits;
  int totals = 2 * d;
  bool first = true;
  Features found = features(av_text_str(text));
  for (int k = 0; k < found.len; k++) {
    const Feature feature = found.items[k];
    av_text_range(text, "word", feature.start, feature.start + (int)strlen(feature.word) - 1);
    int h = word_hash(feature.word, bits);
    av_set(simhash->t, "hash", av_str(av_format("%s: %s, weight %d", feature.word, binary(h, bits), feature.weight)));
    for (int c = 0; c < bits; c++) {
      int vote = ((h >> (bits - 1 - c)) & 1) == 1 ? feature.weight : -feature.weight;
      if (first) {
        av_grid_set(simhash->table, totals, c, vote);
      } else {
        av_grid_set(simhash->table, totals, c, av_grid_value(simhash->table, totals, c) + vote);
      }
    }
    first = false;
  }
  av_text_range(text, "word", 1, 0);
  av_set(simhash->t, "hash", av_null());
  int result = 0;
  for (int c = 0; c < bits; c++) {
    int bit = av_grid_value(simhash->table, totals, c) > 0 ? 1 : 0;
    av_grid_set(simhash->table, totals + 1, c, bit);
    result = result * 2 + bit;
  }
  av_set(simhash->t, name_of(d), av_str(binary(result, bits)));
  return result;
}

// The Hamming distance: in how many bits the two fingerprints differ. Marks those bits.
static int distance(SimHash *simhash, int first, int second) {
  int differ = 0;
  for (int c = 0; c < simhash->bits; c++) {
    int a = av_grid_get(simhash->table, 2 * first + 1, c);
    int b = av_grid_get(simhash->table, 2 * second + 1, c);
    if (a != b) {
      av_grid_mark(simhash->table, 2 * first + 1, c, "rejected");
      av_grid_mark(simhash->table, 2 * second + 1, c, "rejected");
      differ++;
    }
  }
  return differ;
}

static void clear_marks(SimHash *simhash, int first, int second) {
  for (int c = 0; c < simhash->bits; c++) {
    if (av_grid_value(simhash->table, 2 * first + 1, c) != av_grid_value(simhash->table, 2 * second + 1, c)) {
      av_grid_mark(simhash->table, 2 * first + 1, c, "idle");
      av_grid_mark(simhash->table, 2 * second + 1, c, "idle");
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *list = av_get(input, "documents");
  int count = av_len(list);
  int bits = (int)av_get_int(input, "bits");
  SimHash simhash = sim_hash(t, av_as_strs(list), count, bits);
  for (int d = 0; d < count; d++) {
    fingerprint(&simhash, d);
  }
  int previous_first = -1;
  int previous_second = -1;
  for (int first = 0; first < count; first++) {
    for (int second = first + 1; second < count; second++) {
      if (previous_first != -1) {
        clear_marks(&simhash, previous_first, previous_second);
      }
      int differ = distance(&simhash, first, second);
      const char *pair = av_format("%s and %s", name_of(first), name_of(second));
      av_set(t, pair, av_str(av_format("%d of %d bits differ", differ, bits)));
      av_notef(t, "%s: the fingerprints differ in %d of %d bits", pair, differ, bits);
      previous_first = first;
      previous_second = second;
    }
  }
}

ALGOVIZ_TOPIC("hashing/simhash", run);
