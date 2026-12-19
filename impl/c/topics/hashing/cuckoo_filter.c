// A cuckoo filter: a few bits per word answer "was this word added?" with "definitely not"
// or "probably yes". It keeps a short fingerprint of each word in one of two buckets, and unlike
// a Bloom filter it can remove a word again.
#include "algoviz/topic.h"

enum {
  FINGERPRINTS = 15,  // fingerprints run from 1 to 15: four bits, with 0 kept for "empty"
  MAX_KICKS = 8,      // fingerprints one insert may push out before the filter counts as full
};

// A number computed from every letter of the word. Each multiplier gives a different function.
static int hash_of(const char *word, int multiplier) {
  int64_t h = 0;
  for (const char *letter = word; *letter != '\0'; letter++) {
    h = (h * multiplier + (unsigned char)*letter) & 0x7FFFFFFF;  // keep 31 bits: the same in every language
  }
  return (int)h;
}

// A hash of the fingerprint alone, so that either bucket can be found from the other.
static int fingerprint_hash(int fingerprint) {
  return (int)((int64_t)fingerprint * 2654435761LL % 4294967296LL / 65536);
}

// A multiset of words stored as fingerprints in buckets of `slots` entries each.
//
// The number of buckets must be a power of two, at least 2, so that `i xor offset(f)` always
// names another bucket and applying it twice leads back to `i`.
typedef struct {
  AvTracer *t;
  int slots;
  AvPrng prng;
  AvBuckets *table;
  int stash;  // a fingerprint with no bucket after a failed insert; 0 when there is none
  int stash_bucket;
} CuckooFilter;

// A word's fingerprint and its two buckets.
typedef struct {
  int fingerprint;
  int first;
  int second;
} Located;

static int fingerprint_of(const char *word) { return hash_of(word, 37) % FINGERPRINTS + 1; }

static int first_bucket(const CuckooFilter *filter, const char *word) {
  return hash_of(word, 31) % av_buckets_count(filter->table);
}

// What to xor a bucket number with to reach the other bucket: from 1 to buckets - 1, never 0.
static int offset(const CuckooFilter *filter, int fingerprint) {
  return 1 + fingerprint_hash(fingerprint) % (av_buckets_count(filter->table) - 1);
}

// The fingerprint's other bucket, worked out from this one and the fingerprint alone.
static int other_bucket(const CuckooFilter *filter, int bucket, int fingerprint) {
  return bucket ^ offset(filter, fingerprint);
}

// The word's fingerprint and its two buckets, shown in the variables panel.
static Located locate(CuckooFilter *filter, const char *word) {
  int fingerprint = fingerprint_of(word);
  int first = first_bucket(filter, word);
  int second = other_bucket(filter, first, fingerprint);
  av_set(filter->t, "fingerprint", av_str(av_format("%s: %d", word, fingerprint)));
  av_set(filter->t, "buckets",
         av_str(av_format("i1 = %d, i2 = %d xor %d = %d", first, first, offset(filter, fingerprint), second)));
  return (Located){fingerprint, first, second};
}

// Where the fingerprint is in the bucket, or -1.
static int find(CuckooFilter *filter, int bucket, int fingerprint) {
  av_buckets_probe(filter->table, bucket);
  for (int i = 0; i < av_buckets_size(filter->table, bucket); i++) {
    if (av_buckets_key(filter->table, bucket, i) == fingerprint) {
      return i;
    }
  }
  return -1;
}

static bool in_stash(const CuckooFilter *filter, Located at) {
  return filter->stash == at.fingerprint && (filter->stash_bucket == at.first || filter->stash_bucket == at.second);
}

// Store the word's fingerprint. Returns false if the filter is already full.
static bool add(CuckooFilter *filter, const char *word) {
  if (filter->stash != 0) {
    av_note(filter->t, "The filter is full: a fingerprint is already waiting in the stash");
    return false;
  }
  Located at = locate(filter, word);
  int fingerprint = at.fingerprint;
  const int homes[] = {at.first, at.second};
  for (int k = 0; k < 2; k++) {
    int bucket = homes[k];
    av_buckets_probe(filter->table, bucket);
    if (av_buckets_size(filter->table, bucket) < filter->slots) {
      av_buckets_put(filter->table, bucket, fingerprint);
      return true;
    }
  }
  // Both buckets are full: push a fingerprint out and send it to its other bucket.
  int bucket = av_prng_next_int(&filter->prng, 2) == 0 ? at.first : at.second;
  for (int kick = 0; kick < MAX_KICKS; kick++) {
    int victim_slot = av_prng_next_int(&filter->prng, filter->slots);
    int victim = av_buckets_key(filter->table, bucket, victim_slot);
    av_buckets_remove(filter->table, bucket, victim_slot);
    av_buckets_put(filter->table, bucket, fingerprint);
    fingerprint = victim;
    bucket = other_bucket(filter, bucket, fingerprint);
    av_notef(filter->t, "Fingerprint %d is pushed out and goes to its other bucket, %d", fingerprint, bucket);
    av_buckets_probe(filter->table, bucket);
    if (av_buckets_size(filter->table, bucket) < filter->slots) {
      av_buckets_put(filter->table, bucket, fingerprint);
      return true;
    }
  }
  av_notef(filter->t, "%d fingerprints moved and %d still has no room: keep it in the stash", MAX_KICKS, fingerprint);
  filter->stash = fingerprint;
  filter->stash_bucket = bucket;
  av_set(filter->t, "stash", av_str(av_format("%d (bucket %d)", fingerprint, bucket)));
  return true;
}

// False means the word was never added. True means it probably was.
static bool might_contain(CuckooFilter *filter, const char *word) {
  Located at = locate(filter, word);
  if (find(filter, at.first, at.fingerprint) != -1 || find(filter, at.second, at.fingerprint) != -1) {
    av_notef(filter->t, "%s: probably added, because fingerprint %d is in one of its buckets", word, at.fingerprint);
    return true;
  }
  if (in_stash(filter, at)) {
    av_notef(filter->t, "%s: probably added, because fingerprint %d is in the stash", word, at.fingerprint);
    return true;
  }
  av_notef(filter->t, "%s: definitely not added, because neither bucket holds fingerprint %d", word, at.fingerprint);
  return false;
}

// Remove one copy of the word's fingerprint. Only remove words that were added.
static bool remove_word(CuckooFilter *filter, const char *word) {
  Located at = locate(filter, word);
  const int homes[] = {at.first, at.second};
  for (int k = 0; k < 2; k++) {
    int bucket = homes[k];
    int i = find(filter, bucket, at.fingerprint);
    if (i != -1) {
      av_buckets_remove(filter->table, bucket, i);
      return true;
    }
  }
  if (in_stash(filter, at)) {
    filter->stash = 0;
    av_set(filter->t, "stash", av_null());
    return true;
  }
  return false;
}

static void run(const AvJson *input, AvTracer *t) {
  CuckooFilter words = {t, (int)av_get_int(input, "slots"), av_prng((uint64_t)av_get_int(input, "seed")), NULL, 0, 0};
  words.table = av_buckets(t, "filter", (int)av_get_int(input, "buckets"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    const AvJson *operation = av_at(operations, k);
    const char *name = av_at_str(operation, 0);
    const char *word = av_at_str(operation, 1);
    if (strcmp(name, "add") == 0) {
      add(&words, word);
    } else if (strcmp(name, "query") == 0) {
      might_contain(&words, word);
    } else if (strcmp(name, "remove") == 0) {
      remove_word(&words, word);
    }
  }
}

ALGOVIZ_TOPIC("hashing/cuckoo-filter", run);
