// Semantic cache: keep the answers to earlier questions, and answer a new question from the cache when
// it is close enough in meaning to a stored one. Closeness is the cosine similarity of the two questions'
// embedding vectors, compared with a threshold; an entry can also expire after a time to live. Here an
// embedding is a plain count of the question's words, and the model is a lookup table: each scripted
// request carries the answer a call would return at that moment. The cache logic is the real mechanism.
#include <stdint.h>

#include "algoviz/topic.h"

enum { NEVER = -1 };  // an entry with no time to live does not expire

// The words of a text, separated by spaces.
static AvStrs split_words(const char *text) {
  AvStrs words = {0};
  const char *begin = text;
  for (const char *p = text;; p++) {
    if (*p == ' ' || *p == '\0') {
      if (p > begin) av_push(&words, av_format("%.*s", (int)(p - begin), begin));
      if (*p == '\0') break;
      begin = p + 1;
    }
  }
  return words;
}

// A bag-of-words embedding: one dimension per word ever seen, holding how often the word occurs in the
// question. A stand-in for a model's embedding, which would also place different words with the same
// meaning close together.
static AvInts embed(const char *question, AvStrs *vocabulary) {
  AvInts vector = {0};
  for (int k = 0; k < vocabulary->len; k++) av_push(&vector, 0);
  const AvStrs words = split_words(question);
  for (int w = 0; w < words.len; w++) {
    const char *word = words.items[w];
    int at = 0;
    while (at < vocabulary->len && strcmp(vocabulary->items[at], word) != 0) at++;
    if (at == vocabulary->len) {
      av_push(vocabulary, word);
      av_push(&vector, 0);
    }
    vector.items[at]++;
  }
  return vector;
}

// The dot product. A vector made when fewer words were known is shorter: its missing entries are 0.
static int64_t dot(const AvInts *a, const AvInts *b) {
  int64_t total = 0;
  const int n = a->len < b->len ? a->len : b->len;
  for (int k = 0; k < n; k++) total += (int64_t)a->items[k] * b->items[k];
  return total;
}

// The cosine of the angle between two count vectors as a whole percentage, rounded down: the largest p
// with (p / 100)^2 * |a|^2 * |b|^2 <= (a . b)^2. Whole numbers only, so no rounding differences.
static int similarity(const AvInts *a, const AvInts *b) {
  const int64_t product = dot(a, b);
  const int64_t lengths = dot(a, a) * dot(b, b);
  if (lengths == 0) return 0;
  int percent = 0;
  while (percent < 100 && (percent + 1) * (percent + 1) * lengths <= 10000 * product * product) percent++;
  return percent;
}

// Is the question at a smaller angle to vector a than to vector b? Compares the two squared cosines by
// cross-multiplying, so that nothing is rounded. The question's own length is on both sides. Both
// vectors share a word with the question, so neither is empty.
static bool closer(const AvInts *question, const AvInts *a, const AvInts *b) {
  const int64_t dot_a = dot(question, a);
  const int64_t dot_b = dot(question, b);
  return dot_a * dot_a * dot(b, b) > dot_b * dot_b * dot(a, a);
}

typedef AV_VEC(AvInts) Vectors;

// Stored questions with their vectors and answers. Entry k was stored by request k + 1 and has column
// k of the table.
typedef struct {
  int threshold;
  int ttl;
  AvGrid *table;
  AvInts columns;  // the table column of each entry
  Vectors vectors;
  AvStrs answers;
  AvInts expires;
} SemanticCache;

// Compare the question with every live entry. Return the entry that is most similar, if its
// similarity reaches the threshold, else -1. Of two equally similar the older wins.
static int lookup(SemanticCache *cache, int row, const AvInts *vector, int now) {
  int best = -1;
  for (int k = 0; k < cache->vectors.len; k++) {
    if (cache->expires.items[k] != NEVER && cache->expires.items[k] <= now) {
      av_grid_set_text(cache->table, row, cache->columns.items[k], "old");
      av_grid_mark(cache->table, row, cache->columns.items[k], "frontier");
      continue;
    }
    av_grid_set(cache->table, row, cache->columns.items[k], similarity(vector, &cache->vectors.items[k]));
    if (dot(vector, &cache->vectors.items[k]) == 0) continue;  // no word in common: never a match, whatever the threshold
    if (best < 0 || closer(vector, &cache->vectors.items[k], &cache->vectors.items[best])) best = k;
  }
  if (best >= 0 && similarity(vector, &cache->vectors.items[best]) >= cache->threshold) return best;
  return -1;
}

static void store(SemanticCache *cache, int column, const AvInts *vector, const char *answer, int now) {
  av_push(&cache->columns, column);
  av_push(&cache->vectors, *vector);
  av_push(&cache->answers, answer);
  av_push(&cache->expires, cache->ttl > 0 ? now + cache->ttl : NEVER);
}

typedef struct {
  int calls;  // requests that reached the model
  int saved;  // requests answered from the cache
  int wrong;  // of those, the ones served a wrong answer
} Served;

// Answer every request, from the cache where it allows.
static Served serve(const AvJson *requests, int threshold, int ttl, AvGrid *table, AvTracer *t) {
  SemanticCache cache = {.threshold = threshold, .ttl = ttl, .table = table};
  AvStrs vocabulary = {0};
  const int served = av_len(requests);  // the column that says where each answer came from
  int calls = 0;
  int saved = 0;
  int wrong = 0;
  for (int i = 0; i < served; i++) {
    const AvJson *request = av_at(requests, i);
    const char *question = av_get_str(request, "question");
    const char *fresh = av_get_str(request, "answer");  // what the model stand-in says if it is called now
    const int now = (int)av_get_int(request, "at");
    av_set(t, "minute", av_int(now));
    const AvInts vector = embed(question, &vocabulary);
    const int hit = lookup(&cache, i, &vector, now);
    if (hit < 0) {
      calls++;
      store(&cache, i, &vector, fresh, now);
      av_grid_set_text(table, i, served, "call");
      av_grid_mark(table, i, served, "active");
      av_set(t, "model calls", av_int(calls));
      continue;
    }
    saved++;
    const int column = cache.columns.items[hit];
    av_grid_set_text(table, i, served, av_format("#%d", column + 1));
    av_set(t, "calls saved", av_int(saved));
    if (strcmp(cache.answers.items[hit], fresh) == 0) {
      av_grid_mark(table, i, column, "done");
      av_grid_mark(table, i, served, "done");
      if (saved == 1) {
        av_notef(t,
                 "\"%s\" is %d%% similar to stored question %d, at or above the threshold of %d%%: its answer is served "
                 "and the model is not called",
                 question, similarity(&vector, &cache.vectors.items[hit]), column + 1, threshold);
      }
    } else {
      wrong++;
      av_grid_mark(table, i, column, "target");
      av_grid_mark(table, i, served, "target");
      av_set(t, "wrong answers served", av_int(wrong));
      av_notef(t, "\"%s\" is served the answer stored for question %d, \"%s\". A call would have said \"%s\"", question,
               column + 1, cache.answers.items[hit], fresh);
    }
  }
  return (Served){calls, saved, wrong};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Model called, answer stored");
  av_legend(t, "done", "Served from the cache");
  av_legend(t, "target", "Wrong answer served from the cache");
  av_legend(t, "frontier", "Expired entry");
  const AvJson *requests = av_get(input, "requests");
  const int threshold = (int)av_get_int(input, "threshold");
  const int ttl = (int)av_get_int(input, "ttl");
  const int count = av_len(requests);
  const char **rows = AV_NEW(const char *, count);
  const char **cols = AV_NEW(const char *, count + 1);
  for (int i = 0; i < count; i++) {
    rows[i] = av_format("%d %s", i + 1, av_get_str(av_at(requests, i), "question"));
    cols[i] = av_format("%d", i + 1);
  }
  cols[count] = "answer from";
  AvGrid *table = av_table(t, "similarity", rows, count, cols, count + 1);
  av_note(t,
          "Row i is request i. Column j holds its similarity, in percent, to the question stored by request j, "
          "if that request reached the model and its answer was stored");
  av_set(t, "threshold (%)", av_int(threshold));
  if (ttl > 0) av_set(t, "time to live (minutes)", av_int(ttl));
  av_set(t, "model calls", av_int(0));
  av_set(t, "calls saved", av_int(0));
  av_set(t, "wrong answers served", av_int(0));
  const Served s = serve(requests, threshold, ttl, table, t);
  if (s.saved == 0) {
    av_notef(t, "Nothing reaches %d%%: all %d requests go to the model and the cache saves nothing", threshold, s.calls);
  } else {
    av_notef(t, "%d of %d requests reached the model and %d were answered from the cache, %d of them wrongly", s.calls,
             count, s.saved, s.wrong);
  }
}

ALGOVIZ_TOPIC("language-models/semantic-cache", run);
