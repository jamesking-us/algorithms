// Chunking text for retrieval: cut a document into pieces small enough to index and retrieve one at
// a time, either every fixed number of tokens with an overlap, or at paragraph and sentence ends up to a
// size limit. A token here is a whitespace-separated word.
#include "algoviz/topic.h"

enum { ENDS = 0, FACT = 1 };  // the two rows above the chunks

// A first and a last token.
typedef struct {
  int first;
  int last;
} Span;
typedef AV_VEC(Span) Spans;

// The whitespace-separated words of a text.
static AvStrs split_words(const char *text) {
  AvStrs found = {0};
  const char *start = NULL;
  for (const char *p = text;; p++) {
    if (*p != ' ' && *p != '\0') {
      if (start == NULL) start = p;
    } else {
      if (start != NULL) {
        av_push(&found, av_format("%.*s", (int)(p - start), start));
        start = NULL;
      }
      if (*p == '\0') break;
    }
  }
  return found;
}

// Chunks of `size` tokens, each starting `size - overlap` tokens after the one before.
//
// A chunk is returned as its first and last token. The last chunk may be shorter.
static Spans fixed_chunks(AvGrid *table, int count, int size, int overlap) {
  Spans chunks = {0};
  const int step = size - overlap;
  int start = 0;
  while (start < count) {
    const int end = (start + size < count ? start + size : count) - 1;
    const int row = av_grid_add_row(table, av_format("fixed %d", chunks.len + 1));
    for (int k = start; k <= end; k++) av_grid_set(table, row, k, k - start + 1);  // the chunk takes one more token
    av_push(&chunks, (Span){start, end});
    if (end == count - 1) break;
    start += step;
  }
  return chunks;
}

// The best token to end a chunk on, among tokens start..reach.
//
// That is the last one that ends a paragraph; failing that, the last one that ends a sentence;
// failing that, `reach` itself, which cuts a sentence in two.
static int last_break(const bool *sentence_end, const bool *paragraph_end, int count, int start, int reach) {
  if (reach == count - 1) return reach;  // the rest of the document fits
  for (int k = reach; k >= start; k--) {
    if (paragraph_end[k]) return k;
  }
  for (int k = reach; k >= start; k--) {
    if (sentence_end[k]) return k;
  }
  return reach;
}

// Chunks of at most `limit` tokens that end at a paragraph or sentence end wherever one is in reach.
static Spans boundary_chunks(AvGrid *table, const bool *sentence_end, const bool *paragraph_end, int count,
                             int limit) {
  Spans chunks = {0};
  int start = 0;
  while (start < count) {
    const int reach = (start + limit < count ? start + limit : count) - 1;
    const int row = av_grid_add_row(table, av_format("boundary %d", chunks.len + 1));
    for (int k = start; k <= reach; k++) av_grid_set(table, row, k, k - start + 1);  // take as many tokens as the limit allows
    const int end = last_break(sentence_end, paragraph_end, count, start, reach);
    for (int k = reach; k > end; k--) av_grid_clear(table, row, k);  // then give back the tokens after the break
    av_push(&chunks, (Span){start, end});
    start = end + 1;
  }
  return chunks;
}

// The first and last token of the first place the phrase's words occur in a row, or (-1, -1).
static Span find_phrase(const AvStrs *words, const AvStrs *phrase) {
  const int length = phrase->len;
  for (int first = 0; first + length <= words->len; first++) {
    int matched = 0;
    while (matched < length && strcmp(words->items[first + matched], phrase->items[matched]) == 0) matched++;
    if (matched == length && matched > 0) return (Span){first, first + matched - 1};
  }
  return (Span){-1, -1};
}

// The first chunk that contains tokens first..last entirely, or -1 if every chunk misses some.
static int holder(const Spans *chunks, int first, int last) {
  for (int c = 0; c < chunks->len; c++) {
    if (chunks->items[c].first <= first && last <= chunks->items[c].last) return c;
  }
  return -1;
}

// Say which chunks hold the fact, whole or in part. The chunks' rows start at row `top`.
static void report(AvTracer *t, AvGrid *table, const char *method, int top, const Spans *chunks, Span fact) {
  if (fact.first < 0) return;
  const int held = av_grid_cols(table) - 1;
  for (int c = 0; c < chunks->len; c++) {
    const int first = chunks->items[c].first;
    const int last = chunks->items[c].last;
    if (first <= fact.first && fact.last <= last) {
      av_grid_set_text(table, top + c, held, "all");
      av_grid_mark(table, top + c, held, "done");
    } else if (first <= fact.last && fact.first <= last) {
      av_grid_set_text(table, top + c, held, "part");
      av_grid_mark(table, top + c, held, "rejected");
    }
  }
  const int whole = holder(chunks, fact.first, fact.last);
  if (whole >= 0) {
    av_notef(t, "The chunk %s %d holds the whole fact", method, whole + 1);
  } else {
    av_notef(t, "The fact is cut: no %s chunk holds all of it", method);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvStrs words = {0};
  AV_VEC(bool) paragraph_end = {0};
  const AvJson *paragraphs = av_get(input, "paragraphs");
  for (int p = 0; p < av_len(paragraphs); p++) {
    const AvStrs found = split_words(av_at_str(paragraphs, p));
    for (int k = 0; k < found.len; k++) {
      av_push(&words, found.items[k]);
      av_push(&paragraph_end, false);
    }
    if (words.len > 0) av_last(&paragraph_end) = true;
  }
  const int count = words.len;
  bool *sentence_end = AV_NEW(bool, count);
  for (int k = 0; k < count; k++) {
    const char *word = words.items[k];
    const char back = word[strlen(word) - 1];
    sentence_end[k] = back == '.' || back == '!' || back == '?';
  }
  const AvStrs phrase = split_words(av_get_str(input, "fact"));
  const Span fact = find_phrase(&words, &phrase);

  const char **columns = AV_NEW(const char *, count + 1);
  for (int k = 0; k < count; k++) columns[k] = words.items[k];
  columns[count] = "fact held";
  const char *rows[] = {"ends", "fact"};
  AvGrid *table = av_table(t, "chunks", rows, 2, columns, count + 1);
  av_legend(t, "target", "The fact");
  av_legend(t, "done", "Holds the whole fact");
  av_legend(t, "rejected", "Holds part of the fact");
  av_set(t, "tokens", av_int(count));
  for (int k = 0; k < count; k++) {
    if (paragraph_end.items[k]) {
      av_grid_set_text(table, ENDS, k, "P");
    } else if (sentence_end[k]) {
      av_grid_set_text(table, ENDS, k, "S");
    }
  }
  if (fact.first >= 0) {
    for (int k = fact.first; k <= fact.last; k++) av_grid_mark(table, FACT, k, "target");
  }

  const int size = (int)av_get_int(input, "size");
  const int overlap = (int)av_get_int(input, "overlap");
  av_set(t, "size", av_int(size));
  av_set(t, "overlap", av_int(overlap));
  Spans chunks = fixed_chunks(table, count, size, overlap);
  report(t, table, "fixed", 2, &chunks, fact);

  const int limit = (int)av_get_int(input, "limit");
  av_set(t, "limit", av_int(limit));
  const int top = av_grid_rows(table);
  chunks = boundary_chunks(table, sentence_end, paragraph_end.items, count, limit);
  report(t, table, "boundary", top, &chunks, fact);
}

ALGOVIZ_TOPIC("language-models/text-chunking", run);
