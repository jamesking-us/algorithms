// A Bloom filter: a few bits per key answer "was this key added?" with "definitely not"
// or "probably yes", without storing the keys.
#include "algoviz/topic.h"

enum { HASHES = 3 };
static const int multipliers[HASHES] = {31, 37, 41};  // one hash function for each multiplier

// A number computed from every letter of the word. Each multiplier gives a different function.
static int hash_of(const char *word, int multiplier) {
  long long h = 0;
  for (const char *letter = word; *letter != '\0'; letter++) {
    // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
    h = (h * multiplier + (unsigned char)*letter) & 0x7fffffff;
  }
  return (int)h;
}

// The three bits that belong to a word.
typedef struct {
  int at[HASHES];
} Positions;

// A set of words that can be added to and asked about, but never listed or removed from.
typedef struct {
  AvTracer *t;
  AvArray *bits;
} BloomFilter;

// The three bits that belong to a word: one from each hash function.
static Positions positions(const BloomFilter *filter, const char *word) {
  Positions where;
  for (int k = 0; k < HASHES; k++) {
    where.at[k] = hash_of(word, multipliers[k]) % av_array_size(filter->bits);
  }
  return where;
}

// Hash the word three ways and point at its three bits.
static Positions locate(BloomFilter *filter, const char *word) {
  Positions where = positions(filter, word);
  const char *listed = av_format("%d, %d, %d", where.at[0], where.at[1], where.at[2]);
  av_set(filter->t, "hash", av_str(av_format("%s: bits %s", word, listed)));
  for (int k = 0; k < HASHES; k++) {
    av_array_pointer(filter->bits, av_format("h%d", k + 1), where.at[k]);
  }
  return where;
}

// Set the word's three bits.
static void add(BloomFilter *filter, const char *word) {
  Positions where = locate(filter, word);
  for (int k = 0; k < HASHES; k++) {
    av_array_set(filter->bits, where.at[k], 1);
  }
}

// False means the word was never added. True means it probably was.
static bool might_contain(BloomFilter *filter, const char *word) {
  Positions where = locate(filter, word);
  for (int k = 0; k < HASHES; k++) {
    if (av_array_get(filter->bits, where.at[k]) == 0) {
      av_notef(filter->t, "%s: definitely not added, because bit %d is 0", word, where.at[k]);
      return false;
    }
  }
  av_notef(filter->t, "%s: probably added, because all three bits are 1", word);
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  int size = (int)av_get_int(input, "bits");
  BloomFilter words = {t, av_array(t, "bits", AV_NEW(int, size), size)};
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    const char *word = av_at_str(operation, 1);
    if (strcmp(name, "add") == 0) {
      add(&words, word);
    } else if (strcmp(name, "query") == 0) {
      might_contain(&words, word);
    }
  }
}

ALGOVIZ_TOPIC("hashing/bloom-filter", run);
