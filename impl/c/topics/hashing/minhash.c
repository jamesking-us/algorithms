// MinHash: estimate how alike two documents are from a short signature of each. For every
// hash function a signature keeps the smallest hash of the document's shingles, and two
// documents agree on it with probability equal to their Jaccard similarity.
#include "algoviz/topic.h"

static const int64_t prime = 1009;  // hash values run from 0 to 1008
static const char names[] = "ABCDEFGH";

static const char *name_of(int d) { return av_format("%c", names[d]); }

// A distinct number for every shingle: its characters as digits in base 128.
static int64_t shingle_code(const char *text) {
  int64_t code = 0;
  for (const char *letter = text; *letter != '\0'; letter++) {
    code = code * 128 + (unsigned char)*letter;
  }
  return code;
}

// Hash function number `row`: (a * code + b) mod 1009, with a and b fixed by a formula.
static int hash_value(int row, int64_t code) {
  int64_t a = 211 * (row + 1) % prime;
  int64_t b = (97 * (row + 1) + 13) % prime;
  return (int)((a * (code % prime) + b) % prime);  // code reduced first, so the product fits in 64 bits
}

// Every run of `width` consecutive characters, each once, in order of first appearance.
static AvStrs shingle_set(const char *text, int width) {
  AvStrs found = {0};
  for (int start = 0; start + width <= (int)strlen(text); start++) {
    const char *shingle = av_format("%.*s", width, text + start);
    if (!av_strs_contains(&found, shingle)) {
      av_push(&found, shingle);
    }
  }
  return found;
}

// The exact Jaccard similarity of two documents' shingle sets: the shingles shared, and those in either.
static void jaccard(const char *first, const char *second, int width, int *shared, int *together) {
  AvStrs a = shingle_set(first, width);
  AvStrs b = shingle_set(second, width);
  *shared = 0;
  for (int k = 0; k < a.len; k++) {
    if (av_strs_contains(&b, a.items[k])) {
      (*shared)++;
    }
  }
  *together = a.len + b.len - *shared;
}

// numerator / denominator as a whole percentage, rounded half up, in integer arithmetic.
static int percent(int numerator, int denominator) { return (200 * numerator + denominator) / (2 * denominator); }

// Signatures of several documents: column d of the table is the signature of document d.
typedef struct {
  AvTracer *t;
  int width;
  int hashes;
  AvText **texts;
  AvGrid *signatures;
} MinHash;

static MinHash min_hash(AvTracer *t, const char *const *documents, int count, int width, int hashes) {
  MinHash minhash = {t, width, hashes, AV_NEW(AvText *, count), NULL};
  // One text on the stage for each document, named A, B, C...
  for (int d = 0; d < count; d++) {
    minhash.texts[d] = av_text(t, av_format("document %s", name_of(d)), documents[d]);
  }
  const char **rows = AV_NEW(const char *, hashes);
  for (int row = 0; row < hashes; row++) {
    rows[row] = av_format("h%d", row + 1);
  }
  const char **columns = AV_NEW(const char *, count);
  for (int d = 0; d < count; d++) {
    columns[d] = name_of(d);
  }
  minhash.signatures = av_table(t, "signatures", rows, hashes, columns, count);
  av_legend(t, "done", "Agree");
  av_legend(t, "rejected", "Differ");
  return minhash;
}

// Fill column d: for each hash function, the smallest hash over the document's shingles.
static void sign(MinHash *minhash, int d) {
  AvText *text = minhash->texts[d];
  AvGrid *signatures = minhash->signatures;
  int width = minhash->width;
  int *hashes = AV_NEW(int, minhash->hashes);
  for (int start = 0; start < av_text_size(text) - width + 1; start++) {
    av_text_range(text, "shingle", start, start + width - 1);
    const char *shingle = av_format("%.*s", width, av_text_str(text) + start);
    const char *shown = av_format("\"%s\": ", shingle);
    for (int row = 0; row < minhash->hashes; row++) {
      hashes[row] = hash_value(row, shingle_code(shingle));
      shown = av_format("%s%s%d", shown, row > 0 ? ", " : "", hashes[row]);
    }
    av_set(minhash->t, "hashes", av_str(shown));
    for (int row = 0; row < minhash->hashes; row++) {
      int h = hashes[row];
      if (start == 0) {
        av_grid_set(signatures, row, d, h);
      } else if (h < av_grid_get(signatures, row, d)) {
        av_grid_set(signatures, row, d, h);
      }
    }
  }
  av_text_range(text, "shingle", 1, 0);
}

// In how many rows the two signatures agree. Marks each pair of cells.
static int compare(MinHash *minhash, int first, int second) {
  AvGrid *signatures = minhash->signatures;
  int agree = 0;
  for (int row = 0; row < minhash->hashes; row++) {
    int left = av_grid_get(signatures, row, first);
    int right = av_grid_get(signatures, row, second);
    const char *state = left == right ? "done" : "rejected";
    av_grid_mark(signatures, row, first, state);
    av_grid_mark(signatures, row, second, state);
    if (left == right) {
      agree++;
    }
  }
  return agree;
}

static void clear_marks(MinHash *minhash, int first, int second) {
  for (int row = 0; row < minhash->hashes; row++) {
    av_grid_mark(minhash->signatures, row, first, "idle");
    av_grid_mark(minhash->signatures, row, second, "idle");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *list = av_get(input, "documents");
  const char **documents = av_as_strs(list);
  int count = av_len(list);
  int width = (int)av_get_int(input, "shingle");
  int hashes = (int)av_get_int(input, "hashes");
  MinHash minhash = min_hash(t, documents, count, width, hashes);
  for (int d = 0; d < count; d++) {
    sign(&minhash, d);
  }
  int previous_first = -1;
  int previous_second = -1;
  for (int first = 0; first < count; first++) {
    for (int second = first + 1; second < count; second++) {
      if (previous_first != -1) {
        clear_marks(&minhash, previous_first, previous_second);
      }
      int agree = compare(&minhash, first, second);
      int shared;
      int together;
      jaccard(documents[first], documents[second], width, &shared, &together);
      const char *pair = av_format("%s and %s", name_of(first), name_of(second));
      const char *estimate = av_format("%d/%d = %d%%", agree, hashes, percent(agree, hashes));
      const char *truth = av_format("%d/%d = %d%%", shared, together, percent(shared, together));
      av_set(t, pair, av_str(av_format("estimate %s, true %s", estimate, truth)));
      av_notef(t, "%s: the signatures agree in %s of rows; the shingle sets share %s", pair, estimate, truth);
      previous_first = first;
      previous_second = second;
    }
  }
}

ALGOVIZ_TOPIC("hashing/minhash", run);
