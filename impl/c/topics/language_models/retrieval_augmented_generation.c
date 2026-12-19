// Retrieval-augmented generation: split a small corpus into chunks, find the chunks that best match
// a question, put them in the prompt within a token budget, and answer from the prompt. The "model" is
// a scripted stand-in that can only copy a sentence it was given. A token is a whitespace-separated word.
#include "algoviz/topic.h"

enum { OVERLAP = 0, RANK = 1, TOKENS = 2, PROMPT = 3 };
enum { PIECE_TOKENS = 0, TOTAL = 1 };
enum { SOURCE = 0, CORRECT = 1 };
static const char *const STOPWORD_LIST[] = {"a",  "an", "the", "is",  "are", "do",  "does", "i",    "my",  "you", "your", "to",
                                            "of", "in", "on",  "for", "and", "how", "what", "when", "can", "it",  "be",   "get"};
static const AvStrs STOPWORDS = {(const char **)STOPWORD_LIST, 24, 24};
static const char *const NO_ANSWER = "I do not know.";

// The words of a text in lower case, with punctuation taken off.
static AvStrs words(const char *text) {
  AvStrs found = {0};
  const size_t length = strlen(text);
  char *word = AV_NEW(char, length + 1);
  int size = 0;
  for (size_t k = 0; k < length; k++) {
    const char ch = text[k];
    if (ch >= 'A' && ch <= 'Z') {
      word[size++] = (char)(ch + 32);
    } else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
      word[size++] = ch;
    } else if (ch == ' ' && size > 0) {
      av_push(&found, av_format("%.*s", size, word));
      size = 0;
    }
  }
  if (size > 0) av_push(&found, av_format("%.*s", size, word));
  return found;
}

// How many whitespace-separated words the text has.
static int token_count(const char *text) {
  int count = 0;
  bool inside = false;
  for (const char *p = text; *p != '\0'; p++) {
    if (*p != ' ' && !inside) count++;
    inside = *p != ' ';
  }
  return count;
}

// One chunk per sentence: the text up to and including each full stop, question mark or exclamation mark.
static AvStrs split_into_chunks(const char *const *documents, int count) {
  AvStrs chunks = {0};
  for (int d = 0; d < count; d++) {
    const char *document = documents[d];
    char *sentence = AV_NEW(char, strlen(document) + 1);
    int size = 0;
    for (const char *p = document; *p != '\0'; p++) {
      const char ch = *p;
      if (ch == ' ' && size == 0) continue;
      sentence[size++] = ch;
      if (ch == '.' || ch == '?' || ch == '!') {
        av_push(&chunks, av_format("%.*s", size, sentence));
        size = 0;
      }
    }
    if (size > 0) av_push(&chunks, av_format("%.*s", size, sentence));
  }
  return chunks;
}

// How many different words of the question, stopwords aside, occur in the text.
static int overlap(const AvStrs *question, const char *text) {
  const AvStrs text_words = words(text);
  AvStrs counted = {0};
  for (int k = 0; k < question->len; k++) {
    const char *word = question->items[k];
    if (!av_strs_contains(&STOPWORDS, word) && !av_strs_contains(&counted, word) &&
        av_strs_contains(&text_words, word)) {
      av_push(&counted, word);
    }
  }
  return counted.len;
}

// Do the words of the phrase occur in the text, in a row?
static bool contains(const char *text, const char *phrase) {
  const AvStrs haystack = words(text);
  const AvStrs needle = words(phrase);
  if (needle.len == 0) return false;
  for (int start = 0; start + needle.len <= haystack.len; start++) {
    bool equal = true;
    for (int k = 0; k < needle.len && equal; k++) equal = strcmp(needle.items[k], haystack.items[start + k]) == 0;
    if (equal) return true;
  }
  return false;
}

// The k chunks that share most words with the question, best first. Chunks that share none are left out.
static AvInts retrieve(AvGrid *table, const AvStrs *question, const AvStrs *chunks, int k) {
  int *scores = AV_NEW(int, chunks->len);
  AvInts ranked = {0};
  for (int c = 0; c < chunks->len; c++) {
    scores[c] = overlap(question, chunks->items[c]);
    av_grid_set(table, c, OVERLAP, scores[c]);
    if (scores[c] == 0) continue;
    int place = ranked.len;
    while (place > 0 && scores[c] > scores[ranked.items[place - 1]]) place--;
    if (place < k) {
      av_insert(&ranked, place, c);
      if (ranked.len > k) ranked.len--;
    }
  }
  for (int position = 0; position < ranked.len; position++) {
    av_grid_set(table, ranked.items[position], RANK, position + 1);
    av_grid_mark(table, ranked.items[position], RANK, "frontier");
  }
  return ranked;
}

// Build the prompt: instructions, then retrieved chunks best first while they fit, then the question.
//
// The instructions and the question always go in, so their tokens are set aside first. A chunk
// goes in whole or not at all. Returns the chunks that went in.
static AvInts assemble(AvTracer *t, AvGrid *table, AvGrid *prompt, const char *instructions, const char *question,
                       const AvStrs *chunks, const AvInts *ranked, int budget) {
  int used = token_count(instructions);
  int row = av_grid_add_row(prompt, "instructions");
  av_grid_set(prompt, row, PIECE_TOKENS, used);
  av_grid_set(prompt, row, TOTAL, used);
  int room = budget - used - token_count(question);
  av_set(t, "room for chunks", av_int(room));
  AvInts included = {0};
  for (int k = 0; k < ranked->len; k++) {
    const int c = ranked->items[k];
    const int cost = token_count(chunks->items[c]);
    av_grid_set(table, c, TOKENS, cost);
    if (cost > room) {
      av_grid_set_text(table, c, PROMPT, "out");
      av_grid_mark(table, c, PROMPT, "rejected");
      continue;
    }
    room -= cost;
    used += cost;
    av_push(&included, c);
    av_grid_set_text(table, c, PROMPT, "in");
    av_grid_mark(table, c, PROMPT, "done");
    row = av_grid_add_row(prompt, av_format("C%d", c + 1));
    av_grid_set(prompt, row, PIECE_TOKENS, cost);
    av_grid_set(prompt, row, TOTAL, used);
    av_set(t, "room for chunks", av_int(room));
  }
  used += token_count(question);
  row = av_grid_add_row(prompt, "question");
  av_grid_set(prompt, row, PIECE_TOKENS, token_count(question));
  av_grid_set(prompt, row, TOTAL, used);
  return included;
}

// The stand-in for a language model. It knows nothing of its own: it picks the context sentence
// that shares most words with the question, to copy out as its answer. Returns -1 if no sentence shares any.
static int scripted_model(const AvStrs *context, const char *question) {
  const AvStrs asked = words(question);
  int best = -1;
  int best_score = 0;
  for (int i = 0; i < context->len; i++) {
    const int score = overlap(&asked, context->items[i]);
    if (score > best_score) {
      best = i;
      best_score = score;
    }
  }
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  const char *question = av_get_str(input, "question");
  const char *expected = av_get_str(input, "expected");
  const AvJson *document_list = av_get(input, "documents");
  const AvStrs chunks = split_into_chunks(av_as_strs(document_list), av_len(document_list));
  const int count = chunks.len;
  av_legend(t, "target", "Holds the answer");
  av_legend(t, "frontier", "Retrieved");
  av_legend(t, "done", "In the prompt");
  av_legend(t, "rejected", "Left out: no room");
  av_legend(t, "path", "Copied as the reply");
  const char **rows = AV_NEW(const char *, count);
  for (int c = 0; c < count; c++) rows[c] = av_format("C%d: %s", c + 1, chunks.items[c]);
  const char *chunk_cols[] = {"overlap", "rank", "tokens", "prompt"};
  AvGrid *table = av_table(t, "chunks", rows, count, chunk_cols, 4);
  const char *no_rows[1] = {NULL};
  const char *prompt_cols[] = {"tokens", "total"};
  AvGrid *prompt = av_table(t, "prompt", no_rows, 0, prompt_cols, 2);
  const int k = (int)av_get_int(input, "k");
  const int budget = (int)av_get_int(input, "budget");
  av_set(t, "question", av_str(question));
  av_set(t, "k", av_int(k));
  av_set(t, "token budget", av_int(budget));

  // Only the checker knows where the answer is; retrieval and the stand-in do not.
  int needed = -1;
  for (int c = 0; c < count; c++) {
    if (needed < 0 && contains(chunks.items[c], expected)) {
      needed = c;
      av_grid_mark(table, c, OVERLAP, "target");
    }
  }

  const AvStrs question_words = words(question);
  const AvInts ranked = retrieve(table, &question_words, &chunks, k);
  const AvInts included =
      assemble(t, table, prompt, av_get_str(input, "instructions"), question, &chunks, &ranked, budget);

  AvStrs context = {0};
  for (int i = 0; i < included.len; i++) av_push(&context, chunks.items[included.items[i]]);
  const int choice = scripted_model(&context, question);
  const char *reply = choice < 0 ? NO_ANSWER : chunks.items[included.items[choice]];
  const char *reply_cols[] = {"source", "correct"};
  AvGrid *answer = av_table(t, "reply", no_rows, 0, reply_cols, 2);
  const int row = av_grid_add_row(answer, reply);
  if (choice >= 0) {
    av_grid_set_text(answer, row, SOURCE, av_format("C%d", included.items[choice] + 1));
    av_grid_mark(table, included.items[choice], PROMPT, "path");
  } else {
    av_grid_set_text(answer, row, SOURCE, "-");
  }
  const bool correct = choice >= 0 && contains(reply, expected);
  av_grid_set_text(answer, row, CORRECT, correct ? "yes" : "no");
  if (correct) av_grid_mark(answer, row, CORRECT, "target");

  const char *name = av_format("C%d", needed + 1);
  if (correct) {
    av_notef(t, "Grounded: the reply is copied from C%d, which is in the prompt and holds the fact",
             included.items[choice] + 1);
  } else if (needed < 0) {
    av_note(t, "No chunk of the corpus holds the fact, so nothing retrieved could ground the reply");
  } else if (!av_ints_contains(&ranked, needed)) {
    av_notef(t, "%s holds the fact but was not retrieved, so the reply has nothing to ground it", name);
  } else if (!av_ints_contains(&included, needed)) {
    av_notef(t, "%s was retrieved but did not fit the token budget, so the reply has nothing to ground it", name);
  } else {
    av_notef(t, "%s was in the prompt, but the stand-in copied another sentence that matches the question at least as well",
             name);
  }
}

ALGOVIZ_TOPIC("language-models/retrieval-augmented-generation", run);
