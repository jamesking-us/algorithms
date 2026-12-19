// Byte-pair encoding: build a vocabulary by merging the most frequent pair of neighbouring symbols, over and over, then split new text with the same merges.
#include "algoviz/topic.h"

enum { LEFT, RIGHT, COUNT };            // the rows of the pair table: one column for each pair
enum { TOKEN, FROM_LEFT, FROM_RIGHT };  // the rows of the vocabulary: one column for each token id
enum { UNKNOWN = -1 };                  // the id of a symbol the vocabulary does not have

typedef AvStrs Symbols;

typedef struct {
  const char *left;
  const char *right;
} Pair;
typedef AV_VEC(Pair) Pairs;
typedef AV_VEC(Symbols) Words;

static int pair_index(const Pairs *pairs, const char *left, const char *right) {
  for (int k = 0; k < pairs->len; k++) {
    if (strcmp(pairs->items[k].left, left) == 0 && strcmp(pairs->items[k].right, right) == 0) return k;
  }
  return -1;
}

// A table of short texts that rewrites only the cells whose content changes.
typedef struct {
  AvGrid *table;
  const char **shown;  // shown[r * cols + c]
} Sheet;

static Sheet sheet_new(AvGrid *table) {
  Sheet s = {table, AV_NEW(const char *, av_grid_rows(table) * av_grid_cols(table))};
  for (int k = 0; k < av_grid_rows(table) * av_grid_cols(table); k++) s.shown[k] = "";
  return s;
}

static void sheet_write(Sheet *s, int r, int c, const char *text) {
  const int k = r * av_grid_cols(s->table) + c;
  if (strcmp(s->shown[k], text) == 0) return;
  s->shown[k] = text;
  if (text[0] == '\0') {
    av_grid_clear(s->table, r, c);
  } else {
    av_grid_set_text(s->table, r, c, text);
  }
}

// Show `symbols` from the left of row `r` and empty the cells after them.
static void sheet_write_row(Sheet *s, int r, const Symbols *symbols) {
  for (int c = 0; c < av_grid_cols(s->table); c++) sheet_write(s, r, c, c < symbols->len ? symbols->items[c] : "");
}

// The words of a text: the stretches between spaces.
static Symbols split_words(const char *text) {
  Symbols words = {0};
  const char *start = NULL;
  for (const char *p = text;; p++) {
    if (*p != ' ' && *p != '\0') {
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

// A word as its characters, each a symbol of its own.
static Symbols characters(const char *word) {
  Symbols symbols = {0};
  for (const char *p = word; *p != '\0'; p++) av_push(&symbols, av_format("%c", *p));
  return symbols;
}

// Every pair of neighbouring symbols and how often it occurs in the corpus, in the order the pairs are first met.
//
// A word that occurs `counts[w]` times adds that much for each place the pair occurs in it.
static void count_pairs(const Words *words, const int *counts, Pairs *pairs, AvInts *totals) {
  pairs->len = 0;
  totals->len = 0;
  for (int w = 0; w < words->len; w++) {
    const Symbols *symbols = &words->items[w];
    for (int i = 0; i + 1 < symbols->len; i++) {
      if (pair_index(pairs, symbols->items[i], symbols->items[i + 1]) < 0) {
        av_push(pairs, (Pair){symbols->items[i], symbols->items[i + 1]});
        av_push(totals, 0);
      }
      totals->items[pair_index(pairs, symbols->items[i], symbols->items[i + 1])] += counts[w];
    }
  }
}

// Replace each `left` followed by `right` with the one symbol `left + right`, scanning from the left.
static Symbols merge(const Symbols *symbols, const char *left, const char *right) {
  Symbols merged = {0};
  int i = 0;
  while (i < symbols->len) {
    if (i + 1 < symbols->len && strcmp(symbols->items[i], left) == 0 && strcmp(symbols->items[i + 1], right) == 0) {
      av_push(&merged, av_format("%s%s", left, right));
      i += 2;
    } else {
      av_push(&merged, symbols->items[i]);
      i += 1;
    }
  }
  return merged;
}

// Merge the most frequent pair, at most `limit` times. Returns the merges in the order they were made.
//
// `words` holds each distinct word as its list of symbols and is rewritten in place; every merge
// adds its new symbol to `tokens`, so a token's id is its place in that list.
static Pairs train(Words *words, const int *counts, int limit, Symbols *tokens, Sheet *word_sheet, Sheet *pair_sheet,
                   AvGrid *vocabulary, AvTracer *t) {
  Pairs merges = {0};
  Pairs pairs = {0};
  AvInts totals = {0};
  while (merges.len < limit) {
    count_pairs(words, counts, &pairs, &totals);
    const int found = pairs.len;
    for (int k = 0; k < av_grid_cols(pair_sheet->table); k++) {
      sheet_write(pair_sheet, LEFT, k, k < found ? pairs.items[k].left : "");
      sheet_write(pair_sheet, RIGHT, k, k < found ? pairs.items[k].right : "");
      sheet_write(pair_sheet, COUNT, k, k < found ? av_format("%d", totals.items[k]) : "");
    }
    if (found == 0) {
      av_note(t, "Every word is one token: there is no pair left to merge");
      break;
    }
    int best = 0;  // the most frequent pair; of several equally frequent, the one met first
    for (int k = 1; k < found; k++) {
      if (totals.items[k] > totals.items[best]) best = k;
    }
    const char *left = pairs.items[best].left;
    const char *right = pairs.items[best].right;
    av_grid_mark(pair_sheet->table, COUNT, best, "pivot");
    av_push(&merges, (Pair){left, right});
    av_set(t, "merges", av_int(merges.len));
    const int token = tokens->len;
    const char *joined = av_format("%s%s", left, right);
    av_push(tokens, joined);
    av_grid_set_text(vocabulary, TOKEN, token, joined);
    av_grid_set_text(vocabulary, FROM_LEFT, token, left);
    av_grid_set_text(vocabulary, FROM_RIGHT, token, right);
    for (int w = 0; w < words->len; w++) {
      words->items[w] = merge(&words->items[w], left, right);
      sheet_write_row(word_sheet, w, &words->items[w]);
    }
    av_grid_mark(pair_sheet->table, COUNT, best, "idle");
  }
  return merges;
}

// Split each word into characters, then apply the merges in the order they were learned. Returns the token ids.
//
// `base` is the number of single characters in the vocabulary, so merge m made token `base + m`.
static AvInts encode(const Symbols *text, const Pairs *merges, const Symbols *tokens, int base, Sheet *sheet,
                     AvGrid *vocabulary, AvList *ids, AvTracer *t) {
  Words words = {0};
  for (int k = 0; k < text->len; k++) av_push(&words, characters(text->items[k]));
  for (int w = 0; w < words.len; w++) sheet_write_row(sheet, w, &words.items[w]);
  for (int m = 0; m < merges->len; m++) {
    const char *left = merges->items[m].left;
    const char *right = merges->items[m].right;
    av_grid_mark(vocabulary, TOKEN, base + m, "active");
    bool used = false;
    for (int w = 0; w < words.len; w++) {
      const Symbols merged = merge(&words.items[w], left, right);
      if (merged.len < words.items[w].len) {
        used = true;
        words.items[w] = merged;
        sheet_write_row(sheet, w, &merged);
      }
    }
    av_grid_mark(vocabulary, TOKEN, base + m, used ? "visited" : "idle");
  }
  AvInts encoded = {0};
  for (int w = 0; w < words.len; w++) {
    const char *parts = "";
    for (int c = 0; c < words.items[w].len; c++) {
      const int token = av_strs_index(tokens, words.items[w].items[c]);
      if (token == UNKNOWN) {
        av_grid_mark(sheet->table, w, c, "rejected");  // a character the training text never had
      }
      av_list_append(ids, token);
      av_push(&encoded, token);
      parts = av_format("%s%s%s", parts, c == 0 ? "" : " + ", words.items[w].items[c]);
    }
    av_notef(t, "%s = %s", text->items[w], parts);
  }
  return encoded;
}

// The labels first, first + 1, ... for the columns of a table.
static const char **numbered(int count, int first) {
  const char **labels = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) labels[k] = av_format("%d", k + first);
  return labels;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Most frequent pair");
  av_legend(t, "active", "Merge being applied");
  av_legend(t, "visited", "Merge used");
  av_legend(t, "rejected", "Not in the vocabulary");
  // The corpus as its distinct words, each with the number of times it occurs.
  Symbols distinct = {0};
  AvInts counts = {0};
  const Symbols corpus = split_words(av_get_str(input, "corpus"));
  for (int k = 0; k < corpus.len; k++) {
    const char *word = corpus.items[k];
    if (av_strs_index(&distinct, word) < 0) {
      av_push(&distinct, word);
      av_push(&counts, 0);
    }
    counts.items[av_strs_index(&distinct, word)] += 1;
  }
  Words words = {0};
  for (int k = 0; k < distinct.len; k++) av_push(&words, characters(distinct.items[k]));
  const int limit = (int)av_get_int(input, "merges");

  // The vocabulary starts as the single characters, in the order they first appear.
  Symbols tokens = {0};
  for (int w = 0; w < words.len; w++) {
    for (int k = 0; k < words.items[w].len; k++) {
      if (av_strs_index(&tokens, words.items[w].items[k]) < 0) av_push(&tokens, words.items[w].items[k]);
    }
  }
  const int base = tokens.len;

  int longest = 0;
  int places = 0;  // the number of neighbouring pairs in the corpus: no round can have more different pairs
  const char **labels = AV_NEW(const char *, distinct.len);
  for (int w = 0; w < distinct.len; w++) {
    const int size = (int)strlen(distinct.items[w]);
    if (longest < size) longest = size;
    places += size - 1;
    labels[w] = av_format("%s x%d", distinct.items[w], counts.items[w]);
  }
  AvGrid *word_table = av_table(t, "words", labels, distinct.len, numbered(longest, 1), longest);
  const char *pair_rows[] = {"left", "right", "count"};
  const int pair_cols = places > 1 ? places : 1;
  AvGrid *pair_table = av_table(t, "pair counts", pair_rows, 3, numbered(pair_cols, 1), pair_cols);
  const char *vocabulary_rows[] = {"token", "left", "right"};
  AvGrid *vocabulary = av_table(t, "vocabulary", vocabulary_rows, 3, numbered(base + limit, 0), base + limit);
  Sheet word_sheet = sheet_new(word_table);
  Sheet pair_sheet = sheet_new(pair_table);
  for (int w = 0; w < words.len; w++) sheet_write_row(&word_sheet, w, &words.items[w]);
  for (int k = 0; k < base; k++) av_grid_set_text(vocabulary, TOKEN, k, tokens.items[k]);
  const Pairs merges = train(&words, counts.items, limit, &tokens, &word_sheet, &pair_sheet, vocabulary, t);
  av_notef(t, "Training is over: %d characters and %d merges make %d tokens", base, merges.len, tokens.len);

  const Symbols text = split_words(av_get_str(input, "encode"));
  if (text.len == 0) return;
  int widest = 0;
  for (int k = 0; k < text.len; k++) {
    const int size = (int)strlen(text.items[k]);
    if (widest < size) widest = size;
  }
  AvGrid *encoding = av_table(t, "encoding", text.items, text.len, numbered(widest, 1), widest);
  AvList *ids = av_list(t, "token ids", NULL);
  Sheet sheet = sheet_new(encoding);
  encode(&text, &merges, &tokens, base, &sheet, vocabulary, ids, t);
}

ALGOVIZ_TOPIC("language-models/byte-pair-encoding", run);
