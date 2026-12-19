// A bigram language model: count which token follows which, turn the counts into probabilities, and write text one token at a time.
#include "algoviz/topic.h"

static const char *const END = "END";  // the token that closes every sentence of the corpus, and stops generation when it is chosen

typedef AvStrs Tokens;

// The tokens of a text. Here a token is a word: a stretch between spaces.
static Tokens split_tokens(const char *text) {
  Tokens tokens = {0};
  const char *start = NULL;
  for (const char *p = text;; p++) {
    if (*p != ' ' && *p != '\0') {
      if (start == NULL) start = p;
    } else {
      if (start != NULL) {
        av_push(&tokens, av_format("%.*s", (int)(p - start), start));
        start = NULL;
      }
      if (*p == '\0') break;
    }
  }
  return tokens;
}

// Add one to counts[a][b] for every token b that directly follows a token a. The sentence ends with END.
static void count_bigrams(const Tokens *sentence, const Tokens *vocabulary, AvGrid *counts) {
  Tokens tokens = {0};
  for (int k = 0; k < sentence->len; k++) av_push(&tokens, sentence->items[k]);
  av_push(&tokens, END);
  for (int i = 0; i + 1 < tokens.len; i++) {
    const int row = av_strs_index(vocabulary, tokens.items[i]);
    const int col = av_strs_index(vocabulary, tokens.items[i + 1]);
    av_grid_set(counts, row, col, av_grid_value(counts, row, col) + 1);
  }
}

// Divide every count by the total of its row: row a becomes the chance of each token coming after a.
static void normalise(const AvGrid *counts, AvGrid *probabilities) {
  for (int row = 0; row < av_grid_rows(counts); row++) {
    int total = 0;
    for (int col = 0; col < av_grid_cols(counts); col++) total += av_grid_value(counts, row, col);
    for (int col = 0; col < av_grid_cols(counts); col++) {
      if (av_grid_value(counts, row, col) > 0) {
        av_grid_set_real(probabilities, row, col, (double)av_grid_value(counts, row, col) / (double)total);
      }
    }
  }
}

// Greedy choice: the token with the largest probability in the row; the earliest of several equal.
static int most_likely(AvGrid *probabilities, int row) {
  int best = -1;
  double best_p = 0.0;
  for (int col = 0; col < av_grid_cols(probabilities); col++) {
    if (av_grid_real_value(probabilities, row, col) == 0.0) continue;  // never seen after this token
    const double p = av_grid_get_real(probabilities, row, col);
    if (p > best_p) {
      best = col;
      best_p = p;
    }
  }
  return best;
}

// Sampled choice: walk along the row adding up probabilities, and stop where the total passes `draw`.
static int sample(AvGrid *probabilities, int row, double draw) {
  int chosen = -1;
  double cumulative = 0.0;
  for (int col = 0; col < av_grid_cols(probabilities); col++) {
    if (av_grid_real_value(probabilities, row, col) == 0.0) continue;
    cumulative += av_grid_get_real(probabilities, row, col);
    chosen = col;
    if (draw < cumulative) break;
  }
  return chosen;
}

// Extend the prompt one token at a time until END is chosen or `max_tokens` tokens have been written.
//
// Each choice looks at one row of the table, the row of the last token: that token is the whole
// context window of a bigram model.
static Tokens generate(const Tokens *prompt, const Tokens *vocabulary, AvGrid *probabilities, AvGrid *output,
                       int max_tokens, bool greedy, AvPrng *prng, AvTracer *t) {
  Tokens text = {0};
  for (int k = 0; k < prompt->len; k++) av_push(&text, prompt->items[k]);
  for (int i = 0; i < text.len; i++) {
    av_grid_set_text(output, 0, i, text.items[i]);
    av_grid_mark(output, 0, i, "visited");
  }
  for (int made = 0; made < max_tokens; made++) {
    const int last = text.len - 1;
    const int row = av_strs_index(vocabulary, text.items[last]);
    if (row < 0 || row >= av_grid_rows(probabilities)) {
      av_grid_mark(output, 0, last, "rejected");
      av_notef(t, "The corpus never used %s: the model has no counts to go on and stops", text.items[last]);
      return text;
    }
    av_grid_mark(output, 0, last, "active");
    int col;
    if (greedy) {
      col = most_likely(probabilities, row);
    } else {
      const double draw = av_prng_next_double(prng);
      av_set(t, "draw", av_real(draw));
      col = sample(probabilities, row, draw);
    }
    av_grid_mark(probabilities, row, col, "path");
    av_grid_mark(output, 0, last, last < prompt->len ? "visited" : "idle");
    av_push(&text, vocabulary->items[col]);
    av_grid_set_text(output, 0, last + 1, vocabulary->items[col]);
    av_set(t, "tokens written", av_int(made + 1));
    if (strcmp(vocabulary->items[col], END) == 0) {
      av_grid_mark(output, 0, last + 1, "done");
      return text;
    }
  }
  av_notef(t, "The limit of %d output tokens is reached: the text is cut off without an end token", max_tokens);
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Prompt");
  av_legend(t, "active", "Context: the last token");
  av_legend(t, "path", "Chosen");
  av_legend(t, "done", "End token");
  av_legend(t, "rejected", "Unknown token");
  const AvJson *corpus = av_get(input, "corpus");
  const int nsentences = av_len(corpus);
  Tokens *sentences = AV_NEW(Tokens, nsentences);
  for (int s = 0; s < nsentences; s++) sentences[s] = split_tokens(av_at_str(corpus, s));
  Tokens vocabulary = {0};  // every token of the corpus in the order first met, then END
  for (int s = 0; s < nsentences; s++) {
    for (int k = 0; k < sentences[s].len; k++) {
      if (av_strs_index(&vocabulary, sentences[s].items[k]) < 0) av_push(&vocabulary, sentences[s].items[k]);
    }
  }
  const int nwords = vocabulary.len;  // the words are the vocabulary without END
  av_push(&vocabulary, END);
  const Tokens prompt = split_tokens(av_get_str(input, "prompt"));
  const int max_tokens = (int)av_get_int(input, "max_tokens");

  AvGrid *counts = av_table(t, "counts", vocabulary.items, nwords, vocabulary.items, vocabulary.len);
  for (int s = 0; s < nsentences; s++) {
    const char *joined = "";
    for (int i = 0; i < sentences[s].len; i++) joined = av_format("%s%s%s", joined, i == 0 ? "" : " ", sentences[s].items[i]);
    av_notef(t, "Sentence %d: %s", s + 1, joined);
    count_bigrams(&sentences[s], &vocabulary, counts);
  }
  AvGrid *probabilities = av_table(t, "probabilities", vocabulary.items, nwords, vocabulary.items, vocabulary.len);
  normalise(counts, probabilities);

  const int nplaces = prompt.len + max_tokens;
  const char **places = AV_NEW(const char *, nplaces);
  for (int i = 0; i < nplaces; i++) places[i] = av_format("%d", i + 1);
  const char *rows[] = {"token"};
  AvGrid *output = av_table(t, "output", rows, 1, places, nplaces);
  av_set(t, "max output tokens", av_int(max_tokens));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  generate(&prompt, &vocabulary, probabilities, output, max_tokens, strcmp(av_get_str(input, "mode"), "greedy") == 0,
           &prng, t);
}

ALGOVIZ_TOPIC("language-models/n-gram-language-model", run);
