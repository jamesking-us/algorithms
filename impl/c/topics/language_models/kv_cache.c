// The key-value cache: a model writes one token at a time, and every new token attends to all the
// tokens before it through their keys and values. Without a cache each step computes the keys and
// values of the whole prefix again; with it, each step computes one new row and reuses the rest.
// A request that shares only the start of an earlier one keeps the rows up to the first difference.
//
// The "model" is one attention head with hand-set weights and a made-up vocabulary: the mechanism of
// the cache is real, the text it writes means nothing.
#include <string.h>

#include "algoviz/topic.h"

// The columns of both tables; the colour of a row's token cell is the row's state.
enum { TOKEN = 0, K1 = 1, K2 = 2, V1 = 3, V2 = 4 };
static const char *const COLUMNS[] = {"token", "k1", "k2", "v1", "v2"};
static const char *const NO_ROWS[] = {""};

typedef AvInts Vec;
typedef AV_VEC(Vec) Vecs;

typedef struct {
  int rows;
  int cols;
  int **items;  // items[r][c]
} Matrix;

// A matrix times a vector.
static Vec times(const Matrix *matrix, const Vec *vector) {
  Vec out = {0};
  for (int r = 0; r < matrix->rows; r++) {
    const int *row = matrix->items[r];
    int total = 0;
    for (int c = 0; c < vector->len; c++) total += row[c] * vector->items[c];
    av_push(&out, total);
  }
  return out;
}

// One attention head. A position's input is the sum of the embeddings up to it: a stand-in for
// the layers below, in which every position has already taken in the tokens before it.
typedef struct {
  AvStrs tokens;
  Matrix embedding;  // one vector per token
  Matrix query;
  Matrix key;
  Matrix value;
  Matrix unembedding;  // one vector per token
} Model;

// The input vector of a position: the one before it (empty at the start) plus this token's embedding.
static Vec model_state(const Model *model, const Vec *before, const char *token) {
  const int index = av_strs_index(&model->tokens, token);
  if (index < 0 || index >= model->embedding.rows) av_fail("unknown token %s", token);
  Vec e = {0};
  for (int c = 0; c < model->embedding.cols; c++) av_push(&e, model->embedding.items[index][c]);
  for (int c = 0; c < before->len; c++) e.items[c] += before->items[c];
  return e;
}

// Attend from the last position over every key, mix the values and pick the best-scoring token.
static const char *next_token(const Model *model, const Vec *state, const Vecs *keys, const Vecs *values) {
  const Vec q = times(&model->query, state);
  AvInts scores = {0};
  for (int j = 0; j < keys->len; j++) {
    const Vec *k = &keys->items[j];
    av_push(&scores, q.items[0] * k->items[0] + q.items[1] * k->items[1]);
  }
  int largest = scores.items[0];
  for (int j = 0; j < scores.len; j++) {
    if (scores.items[j] > largest) largest = scores.items[j];
  }
  AvReals weights = {0};
  double total = 0.0;
  for (int j = 0; j < scores.len; j++) av_push(&weights, av_exp((double)(scores.items[j] - largest)));
  for (int j = 0; j < weights.len; j++) total += weights.items[j];
  double mixed0 = 0.0;
  double mixed1 = 0.0;
  for (int j = 0; j < values->len; j++) {
    mixed0 += weights.items[j] / total * values->items[j].items[0];
    mixed1 += weights.items[j] / total * values->items[j].items[1];
  }
  int best = 0;
  double best_score = 0.0;
  for (int i = 0; i < model->tokens.len; i++) {
    const double score = model->unembedding.items[i][0] * mixed0 + model->unembedding.items[i][1] * mixed1;
    if (i == 0 || score > best_score) {
      best = i;
      best_score = score;
    }
  }
  return model->tokens.items[best];
}

// Counts the key-value rows one way of generating computes: per step on the chart, and in all.
typedef struct {
  const char *name;
  AvPlot *chart;
  AvTracer *t;
  int steps;
  int total;
} Meter;

static void meter_step(Meter *meter, int rows) {
  meter->steps++;
  meter->total += rows;
  av_plot_add(meter->chart, meter->name, meter->steps, rows);
  av_set(meter->t, av_format("rows computed %s", meter->name), av_int(meter->total));
}

// Show a freshly computed key and value.
static void write_row(AvGrid *table, int row, const Vec *key, const Vec *value) {
  av_grid_set(table, row, K1, key->items[0]);
  av_grid_set(table, row, K2, key->items[1]);
  av_grid_set(table, row, V1, value->items[0]);
  av_grid_set(table, row, V2, value->items[1]);
}

static AvStrs copy_strs(const AvStrs *words) {
  AvStrs copy = {0};
  for (int i = 0; i < words->len; i++) av_push(&copy, words->items[i]);
  return copy;
}

// Write `count` tokens after the prompt, running the model over the whole text again at every step.
// `table` may be null: then the run is only counted, not drawn.
static AvStrs generate_uncached(const Model *model, const AvStrs *prompt, int count, AvGrid *table, Meter *meter) {
  AvStrs text = copy_strs(prompt);
  int marked = 0;  // rows already coloured as computed: here every row is computed again at every step
  if (table != NULL) {
    for (int i = 0; i < text.len; i++) {
      const int row = av_grid_add_row(table, av_format("%d", av_grid_rows(table) + 1));
      av_grid_set_text(table, row, TOKEN, text.items[i]);
    }
  }
  for (int step = 0; step < count; step++) {
    Vec state = {0};
    Vecs keys = {0};
    Vecs values = {0};
    for (int j = 0; j < text.len; j++) {
      state = model_state(model, &state, text.items[j]);
      av_push(&keys, times(&model->key, &state));
      av_push(&values, times(&model->value, &state));
      if (table != NULL) {
        write_row(table, j, &av_last(&keys), &av_last(&values));
        if (j >= marked) {
          av_grid_mark(table, j, TOKEN, "frontier");
          marked = j + 1;
        }
      }
    }
    meter_step(meter, text.len);
    const char *token = next_token(model, &state, &keys, &values);
    av_push(&text, token);
    if (table != NULL) {
      const int row = av_grid_add_row(table, av_format("%d", av_grid_rows(table) + 1));
      av_grid_set_text(table, row, TOKEN, token);
    }
  }
  return text;
}

// The keys and values of the text so far, one row per token, kept between steps and between requests.
typedef struct {
  AvGrid *table;
  AvStrs text;  // the tokens the rows belong to
  Vecs states;  // each position's input vector: what the layers below would cache
  Vecs keys;
  Vecs values;
  AvInts fresh;  // the rows computed in the latest step
  int filled;    // how many rows of the table show a key and a value
} KVCache;

static int cache_size(const KVCache *cache) { return cache->text.len; }

// The rows computed in the latest step are from now on rows that are reused.
static void cache_settle(KVCache *cache) {
  for (int i = 0; i < cache->fresh.len; i++) av_grid_mark(cache->table, cache->fresh.items[i], TOKEN, "done");
  cache->fresh.len = 0;
}

// Keep the rows of the longest prefix shared with the new prompt and throw the rest away: every
// later row was computed from a token that is no longer there. Returns the number of rows kept.
static int cache_keep_prefix(KVCache *cache, const AvStrs *prompt) {
  int kept = 0;
  while (kept < prompt->len && kept < cache->text.len && strcmp(prompt->items[kept], cache->text.items[kept]) == 0) {
    kept++;
  }
  cache_settle(cache);
  for (int row = kept; row < av_grid_rows(cache->table); row++) {
    const bool computed = row < cache->filled;
    // A row with nothing computed that the prompt overwrites needs no mark.
    if (computed || row >= prompt->len) av_grid_mark(cache->table, row, TOKEN, "rejected");
    if (computed) {
      static const int CLEARED[] = {K1, K2, V1, V2};
      for (int i = 0; i < 4; i++) av_grid_clear(cache->table, row, CLEARED[i]);
    }
  }
  if (kept < cache->filled) cache->filled = kept;
  cache->text.len = kept;
  cache->states.len = kept;
  cache->keys.len = kept;
  cache->values.len = kept;
  return kept;
}

// Put a token in the table, in a new row or in a row that was thrown away. Its key and value are not computed yet.
static void cache_show(KVCache *cache, int row, const char *token) {
  if (row == av_grid_rows(cache->table)) {
    av_grid_add_row(cache->table, av_format("%d", row + 1));
  } else {
    av_grid_mark(cache->table, row, TOKEN, "idle");
  }
  av_grid_set_text(cache->table, row, TOKEN, token);
}

// Compute the key and value of one more token. Nothing already stored is touched.
static void cache_append(KVCache *cache, const Model *model, const char *token) {
  const int row = cache_size(cache);
  const Vec empty = {0};
  const Vec state = model_state(model, row > 0 ? &av_last(&cache->states) : &empty, token);
  av_push(&cache->text, token);
  av_push(&cache->states, state);
  av_push(&cache->keys, times(&model->key, &state));
  av_push(&cache->values, times(&model->value, &state));
  write_row(cache->table, row, &av_last(&cache->keys), &av_last(&cache->values));
  cache->filled = row + 1;
  av_grid_mark(cache->table, row, TOKEN, "frontier");
  av_push(&cache->fresh, row);
}

// Write `count` tokens after the prompt, computing only the rows the cache does not hold.
static AvStrs generate_cached(const Model *model, const AvStrs *prompt, int count, KVCache *cache, Meter *meter) {
  const int kept = cache_keep_prefix(cache, prompt);
  AvStrs text = copy_strs(prompt);
  for (int row = kept; row < text.len; row++) cache_show(cache, row, text.items[row]);
  for (int step = 0; step < count; step++) {
    cache_settle(cache);
    int computed = 0;
    while (cache_size(cache) < text.len) {
      cache_append(cache, model, text.items[cache_size(cache)]);
      computed++;
    }
    meter_step(meter, computed);
    const char *token = next_token(model, &av_last(&cache->states), &cache->keys, &cache->values);
    av_push(&text, token);
    cache_show(cache, text.len - 1, token);
  }
  return text;
}

static Matrix matrix_of(const AvJson *rows) {
  Matrix matrix = {0};
  matrix.rows = av_len(rows);
  matrix.items = AV_NEW(int *, matrix.rows > 0 ? matrix.rows : 1);
  for (int r = 0; r < matrix.rows; r++) {
    matrix.items[r] = av_as_ints(av_at(rows, r));
    matrix.cols = av_len(av_at(rows, r));
  }
  return matrix;
}

static AvStrs words_of(const char *text) {
  AvStrs words = {0};
  const char *start = NULL;
  for (const char *p = text;; p++) {
    const bool space = *p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\v' || *p == '\f';
    if (!space && *p != '\0') {
      if (start == NULL) start = p;
    } else {
      if (start != NULL) {
        av_push(&words, av_format("%.*s", (int)(p - start), start));
        start = NULL;
      }
      if (*p == '\0') break;
    }
  }
  return words;
}

static const char *joined(const AvStrs *words, int from) {
  const char *text = "";
  for (int i = from; i < words->len; i++) {
    text = i > from ? av_format("%s %s", text, words->items[i]) : words->items[i];
  }
  return text;
}

static bool same_words(const AvStrs *a, const AvStrs *b) {
  if (a->len != b->len) return false;
  for (int i = 0; i < a->len; i++) {
    if (strcmp(a->items[i], b->items[i]) != 0) return false;
  }
  return true;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Computed in this step");
  av_legend(t, "done", "Reused from the cache");
  av_legend(t, "rejected", "Thrown away");
  Model model = {0};
  const AvJson *spec = av_get(input, "model");
  const AvJson *vocabulary = av_get(spec, "vocabulary");
  for (int i = 0; i < av_len(vocabulary); i++) av_push(&model.tokens, av_at_str(vocabulary, i));
  model.embedding = matrix_of(av_get(spec, "embedding"));
  model.query = matrix_of(av_get(spec, "query"));
  model.key = matrix_of(av_get(spec, "key"));
  model.value = matrix_of(av_get(spec, "value"));
  model.unembedding = matrix_of(av_get(spec, "unembedding"));
  static const char *const SERIES[] = {"without cache", "with cache"};
  AvPlot *chart = av_plot(t, "work per step", SERIES, 2, "step", "rows computed");
  AvGrid *recomputed = NULL;  // null when the uncached run is not drawn
  if (av_get_bool(input, "show_uncached")) recomputed = av_table(t, "recomputed", NO_ROWS, 0, COLUMNS, 5);
  KVCache cache = {0};
  cache.table = av_table(t, "cache", NO_ROWS, 0, COLUMNS, 5);
  Meter plain = {"without cache", chart, t, 0, 0};
  Meter cached = {"with cache", chart, t, 0, 0};
  const AvJson *requests = av_get(input, "requests");
  for (int r = 0; r < av_len(requests); r++) {
    const AvStrs prompt = words_of(av_get_str(av_at(requests, r), "prompt"));
    const int count = (int)av_get_int(av_at(requests, r), "generate");
    if (av_len(requests) > 1) av_set(t, "request", av_int(r + 1));
    // Only the first request's uncached run is drawn; later ones are run just to count their work.
    const int plain_before = plain.total;
    const int cached_before = cached.total;
    AvGrid *drawn = r == 0 ? recomputed : NULL;
    const AvStrs expected = generate_uncached(&model, &prompt, count, drawn, &plain);
    const AvStrs text = generate_cached(&model, &prompt, count, &cache, &cached);
    const char *same = same_words(&text, &expected) ? "the same text" : "a different text";
    av_notef(t, "Request %d: \"%s\" after \"%s\". With the cache: %s, %d rows computed instead of %d", r + 1,
             joined(&text, prompt.len), joined(&prompt, 0), same, cached.total - cached_before,
             plain.total - plain_before);
  }
}

ALGOVIZ_TOPIC("language-models/kv-cache", run);
