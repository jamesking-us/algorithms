// Contamination check: find benchmark items that also appear in a training corpus. Hash every run of
// n consecutive words (n-gram) of the corpus into a set; score each benchmark item by the share of its
// own n-grams found there; flag the items above a threshold; then compare the pass rate on flagged items
// with the rate on the rest. A canary string, an unlikely marker published with the benchmark, is looked
// for as well. The corpus is a handful of invented sentences, and whether an item was passed comes from a
// lookup table that stands in for a model.
#include <string.h>

#include "algoviz/topic.h"

static const uint32_t FNV_OFFSET = 2166136261u;
static const uint32_t FNV_PRIME = 16777619u;
enum { NGRAMS = 0, FOUND = 1, SHARE = 2, FLAGGED = 3, PASSED = 4 };  // the columns of the benchmark table

// The words of a text, separated by spaces.
static AvStrs split_words(const char *text) {
  AvStrs words = {0};
  const int size = (int)strlen(text);
  int i = 0;
  while (i < size) {
    if (text[i] == ' ') {
      i++;
      continue;
    }
    int j = i;
    while (j < size && text[j] != ' ') j++;
    av_push(&words, av_format("%.*s", j - i, text + i));
    i = j;
  }
  return words;
}

// Words first .. first + n - 1 with a space between each two: the n-gram as it is shown.
static const char *run_of_words(const AvStrs *words, int first, int n) {
  const char *shown = words->items[first];
  for (int k = first + 1; k < first + n; k++) shown = av_format("%s %s", shown, words->items[k]);
  return shown;
}

// The 32-bit FNV-1a hash of words first .. first + n - 1 joined by spaces, less its top bit.
static int ngram_key(const AvStrs *words, int first, int n) {
  uint32_t h = FNV_OFFSET;
  for (int k = first; k < first + n; k++) {
    if (k > first) h = (h ^ 32u) * FNV_PRIME;  // the space between two words
    for (const char *ch = words->items[k]; *ch != '\0'; ch++) h = (h ^ (unsigned char)*ch) * FNV_PRIME;
  }
  return (int)(h & 0x7FFFFFFFu);
}

// The last four hexadecimal digits of a key, to show in the table.
static const char *short_form(int key) {
  static const char digits[] = "0123456789abcdef";
  char text[5];
  int at = 0;
  for (int shift = 12; shift >= 0; shift -= 4) text[at++] = digits[(key >> shift) & 15];
  text[at] = '\0';
  return av_strdup(text);
}

// Where the key is in its bucket, or -1.
static int position(const AvBuckets *seen, int key) {
  const int bucket = key % av_buckets_count(seen);
  for (int i = 0; i < av_buckets_size(seen, bucket); i++) {
    if (av_buckets_peek_key(seen, bucket, i) == key) return i;
  }
  return -1;
}

// Put the hash of every n-gram of every document into the set. Return how many distinct ones.
static int index_corpus(const char **corpus, int documents, int n, AvBuckets *seen, AvTracer *t) {
  int stored = 0;
  for (int d = 0; d < documents; d++) {
    av_set(t, "reading", av_str(av_format("corpus document %d", d + 1)));
    const AvStrs words = split_words(corpus[d]);
    for (int first = 0; first + n <= words.len; first++) {
      const int key = ngram_key(&words, first, n);
      if (position(seen, key) < 0) {
        av_set(t, "n-gram", av_str(run_of_words(&words, first, n)));
        av_buckets_put_label(seen, key % av_buckets_count(seen), key, short_form(key));
        stored++;
      }
    }
  }
  return stored;
}

typedef struct {
  int total;  // the n-grams the item has
  int found;  // how many of them are in the set
} Overlap;

// Slide a window of n words along the item and look each n-gram up.
static Overlap overlap(const char *text, int n, AvBuckets *seen, AvTracer *t) {
  const AvStrs words = split_words(text);
  const int total = words.len - n + 1;
  int found = 0;
  for (int first = 0; first < total; first++) {
    const int key = ngram_key(&words, first, n);
    av_set(t, "n-gram", av_str(run_of_words(&words, first, n)));
    av_buckets_probe(seen, key % av_buckets_count(seen));
    const int i = position(seen, key);
    if (i >= 0) {
      av_buckets_key(seen, key % av_buckets_count(seen), i);
      found++;
    }
  }
  return (Overlap){total > 0 ? total : 0, found};
}

// The number of the first document that contains the canary string as a word, or 0.
static int find_canary(const char **corpus, int documents, const char *canary) {
  for (int d = 0; d < documents; d++) {
    const AvStrs words = split_words(corpus[d]);
    for (int w = 0; w < words.len; w++) {
      if (strcmp(words.items[w], canary) == 0) return d + 1;
    }
  }
  return 0;
}

// Score every item and flag those whose share of n-grams found is at least `threshold` percent.
static bool *check(const AvJson *items, int n, int threshold, AvBuckets *seen, AvGrid *table, AvTracer *t) {
  const int count = av_len(items);
  bool *flagged = AV_NEW(bool, count > 0 ? count : 1);
  for (int i = 0; i < count; i++) {
    av_set(t, "reading", av_str(av_format("benchmark item %d", i + 1)));
    const Overlap o = overlap(av_get_str(av_at(items, i), "text"), n, seen, t);
    av_grid_set(table, i, NGRAMS, o.total);
    av_grid_set(table, i, FOUND, o.found);
    const int share = o.total > 0 ? 100 * o.found / o.total : 0;
    av_grid_set(table, i, SHARE, share);
    const bool flag = o.total > 0 && 100 * o.found >= threshold * o.total;
    if (flag) {
      av_grid_set_text(table, i, FLAGGED, "flag");
      av_grid_mark(table, i, FLAGGED, "target");
    }
    flagged[i] = flag;
  }
  return flagged;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Flagged: overlaps the corpus");
  av_legend(t, "done", "Passed");
  av_legend(t, "frontier", "The check got this item wrong");
  const int n = (int)av_get_int(input, "n");
  const int threshold = (int)av_get_int(input, "threshold");
  const char **corpus = av_as_strs(av_get(input, "corpus"));
  const int documents = av_len(av_get(input, "corpus"));
  const AvJson *items = av_get(input, "items");
  const int count = av_len(items);
  av_set(t, "n", av_int(n));
  AvBuckets *seen = av_buckets(t, "corpus n-grams", (int)av_get_int(input, "buckets"));
  const int stored = index_corpus(corpus, documents, n, seen, t);
  av_notef(t,
           "The corpus of %d documents has %d distinct runs of %d words. Only their hashes are kept: four digits of "
           "each are shown",
           documents, stored, n);
  const char **rows = AV_NEW(const char *, count > 0 ? count : 1);
  for (int i = 0; i < count; i++) rows[i] = av_format("item %d, %s", i + 1, av_get_str(av_at(items, i), "origin"));
  static const char *const columns[] = {"n-grams", "found", "share %", "flagged", "passed"};
  AvGrid *table = av_table(t, "benchmark", rows, count, columns, 5);
  const bool *flagged = check(items, n, threshold, seen, table, t);

  // The stand-in's results on the items the check flagged and on the ones it calls clean.
  int flagged_count = 0;
  int flagged_passed = 0;
  int clean_passed = 0;
  int missed = 0;
  int false_flags = 0;
  for (int i = 0; i < count; i++) {
    const bool passed = av_get_int(av_at(items, i), "passed") == 1;
    const bool flag = flagged[i];
    const bool is_new = strcmp(av_get_str(av_at(items, i), "origin"), "new") == 0;
    av_grid_set_text(table, i, PASSED, passed ? "yes" : "no");
    if (passed) av_grid_mark(table, i, PASSED, "done");
    if (flag) {
      flagged_count++;
      flagged_passed += passed ? 1 : 0;
    } else {
      clean_passed += passed ? 1 : 0;
    }
    if (flag && is_new) {
      false_flags++;
      av_grid_mark(table, i, FLAGGED, "frontier");
    }
    if (!flag && !is_new) {
      missed++;
      av_grid_set_text(table, i, FLAGGED, "miss");
      av_grid_mark(table, i, FLAGGED, "frontier");
    }
  }
  const int clean_count = count - flagged_count;
  av_set(t, "passed, flagged items", av_str(av_format("%d of %d", flagged_passed, flagged_count)));
  av_set(t, "passed, other items", av_str(av_format("%d of %d", clean_passed, clean_count)));
  av_set(t, "leaked items missed", av_int(missed));
  av_set(t, "new items flagged", av_int(false_flags));
  const char *canary = av_get_str(input, "canary");
  if (canary[0] != '\0') {
    const int document = find_canary(corpus, documents, canary);
    av_set(t, "canary string", av_str(document > 0 ? av_format("in document %d", document) : "not in the corpus"));
    if (document > 0) {
      av_notef(t,
               "The benchmark's canary string %s is in document %d: the benchmark file itself was collected, whatever "
               "the overlap scores say",
               canary, document);
    }
  }
  if (flagged_count == 0) {
    av_notef(t, "No item shares %d%% of its %d-word runs with the corpus. The stand-in passes %d of %d items", threshold,
             n, clean_passed, clean_count);
  } else {
    av_notef(t,
             "Flagged items: the stand-in passes %d of %d. Other items: %d of %d. The second figure is the one to "
             "report, as far as the check can be trusted",
             flagged_passed, flagged_count, clean_passed, clean_count);
  }
}

ALGOVIZ_TOPIC("agents/contamination-check", run);
