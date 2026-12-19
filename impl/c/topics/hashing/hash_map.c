// A hash map with separate chaining, used to count how often each word of a text occurs.
#include <ctype.h>

#include "algoviz/topic.h"

// A number computed from every letter of the word, in order.
static int hash_of(const char *word) {
  long long h = 0;
  for (const char *letter = word; *letter != '\0'; letter++) {
    // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
    h = (h * 31 + (unsigned char)*letter) & 0x7fffffff;
  }
  return (int)h;
}

// A map from words to counts.
//
// An entry stores the word's hash code as its key and the count as its value. The word
// itself is only the label shown on screen, so entries are compared by hash code.
typedef struct {
  AvTracer *t;
  AvBuckets *table;
  int count;
} ChainedHashMap;

// Reduce the hash code to a bucket number and go to that bucket.
static int find_bucket(ChainedHashMap *map, const char *word, int code) {
  int bucket = code % av_buckets_count(map->table);
  const char *reduced = av_format("%d mod %d", code, av_buckets_count(map->table));
  av_set(map->t, "hash", av_str(av_format("%s: %s = %d", word, reduced, bucket)));
  av_buckets_probe(map->table, bucket);
  return bucket;
}

// Where the entry with this hash code is in the bucket's chain, or -1.
static int position(ChainedHashMap *map, int bucket, int code) {
  for (int i = 0; i < av_buckets_size(map->table, bucket); i++) {
    if (av_buckets_key(map->table, bucket, i) == code) {
      return i;
    }
  }
  return -1;
}

// The count stored for a word, stored in *out; false if the word has no entry.
static bool get(ChainedHashMap *map, const char *word, int *out) {
  int code = hash_of(word);
  int bucket = find_bucket(map, word, code);
  int i = position(map, bucket, code);
  if (i == -1) {
    av_notef(map->t, "No entry for %s", word);
    return false;
  }
  *out = av_buckets_value(map->table, bucket, i);
  return true;
}

// Add one to a word's count, starting a new entry at 1. Returns the new count.
static int increment(ChainedHashMap *map, const char *word) {
  int code = hash_of(word);
  int bucket = find_bucket(map, word, code);
  int i = position(map, bucket, code);
  if (i == -1) {
    av_buckets_put_value_label(map->table, bucket, code, 1, word);
    map->count++;
    return 1;
  }
  int value = av_buckets_value(map->table, bucket, i) + 1;
  av_buckets_set_value(map->table, bucket, i, value);
  return value;
}

static void run(const AvJson *input, AvTracer *t) {
  ChainedHashMap counts = {t, av_buckets(t, "table", (int)av_get_int(input, "buckets")), 0};
  // The words of the text: the runs of characters between whitespace.
  const char *text = av_get_str(input, "text");
  int start = 0;
  while (text[start] != '\0') {
    while (text[start] != '\0' && isspace((unsigned char)text[start])) start++;
    int end = start;
    while (text[end] != '\0' && !isspace((unsigned char)text[end])) end++;
    if (end > start) {
      increment(&counts, av_format("%.*s", end - start, text + start));
    }
    start = end;
  }
  const AvJson *lookups = av_get(input, "lookups");
  for (int k = 0; k < av_len(lookups); k++) {
    int count;
    get(&counts, av_at_str(lookups, k), &count);
  }
}

ALGOVIZ_TOPIC("hashing/hash-map", run);
