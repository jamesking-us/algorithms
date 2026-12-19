// Word embeddings by skip-gram with negative sampling: words that appear in the same contexts end up near each other.
//
// Every word has two short vectors: an embedding v, drawn on the plane, used when the word is in the centre,
// and a context vector u, used when it is a neighbour. For each word in the corpus and each neighbour within
// the window, training raises sigmoid(u_neighbour . v_word) towards 1, and for a few words drawn at random from
// the corpus (negative samples) lowers sigmoid(u_sample . v_word) towards 0. Two words that keep the same
// company are pulled towards the same context vectors, so their embeddings move together.
#include "algoviz/topic.h"

typedef struct {
  double x, y;
} Pair;

// An embedding and a context vector, each two numbers, for every word of the vocabulary.
typedef struct {
  Pair *vectors;
  Pair *contexts;
} Embeddings;

static Embeddings new_embeddings(int words, AvPrng *prng) {
  Embeddings model = {AV_NEW(Pair, words), AV_NEW(Pair, words)};
  // Small random starting vectors: identical vectors would get identical updates for ever.
  for (int w = 0; w < words; w++) {
    const double x = av_prng_next_double(prng) - 0.5;
    const double y = av_prng_next_double(prng) - 0.5;
    model.vectors[w] = (Pair){x, y};
  }
  for (int w = 0; w < words; w++) {
    const double x = av_prng_next_double(prng) - 0.5;
    const double y = av_prng_next_double(prng) - 0.5;
    model.contexts[w] = (Pair){x, y};
  }
  return model;
}

// sigmoid(u_context . v_word): the model's belief that `context` appears near `word`.
static double score(const Embeddings *model, int word, int context) {
  const Pair *v = &model->vectors[word];
  const Pair *u = &model->contexts[context];
  return av_sigmoid(u->x * v->x + u->y * v->y);
}

// One logistic-regression step on the pair: label 1 for a true neighbour, 0 for a negative sample.
// Moves the context vector now and adds the embedding's share to `step`. Returns the pair's loss.
static double update(Embeddings *model, int word, int context, double label, double rate, Pair *step) {
  const double p = score(model, word, context);
  const double error = p - label;  // the slope of the cross-entropy with respect to u . v
  const Pair *v = &model->vectors[word];
  Pair *u = &model->contexts[context];
  step->x -= rate * error * u->x;
  step->y -= rate * error * u->y;
  u->x -= rate * error * v->x;
  u->y -= rate * error * v->y;
  if (label == 1.0) return -av_log(fmax(p, 1e-12));
  return -av_log(fmax(1.0 - p, 1e-12));
}

typedef struct {
  int word, context;
} WordPair;
typedef AV_VEC(WordPair) WordPairs;

// Every (centre, neighbour) pair within `window` places of each other in the same sentence, in reading order.
static WordPairs pairs(const AvInts *sentences, int count, int window) {
  WordPairs result = {0};
  for (int s = 0; s < count; s++) {
    const int *sentence = sentences[s].items;
    const int length = sentences[s].len;
    for (int i = 0; i < length; i++) {
      for (int j = i - window; j <= i + window; j++) {
        if (j != i && j >= 0 && j < length) av_push(&result, (WordPair){sentence[i], sentence[j]});
      }
    }
  }
  return result;
}

// One pass over every pair. Returns the average loss per pair.
static double epoch(Embeddings *model, const WordPairs *training, const AvInts *corpus, int negatives, double rate,
                    AvPlane *plane, const int *points, AvPrng *prng) {
  double total = 0.0;
  for (int k = 0; k < training->len; k++) {
    const int word = training->items[k].word;
    const int context = training->items[k].context;
    av_plane_pair(plane, points[word], points[context]);
    Pair step = {0.0, 0.0};
    total += update(model, word, context, 1.0, rate, &step);
    for (int n = 0; n < negatives; n++) {
      // A negative sample is a word drawn from the corpus, so frequent words are drawn more often.
      const int sample = corpus->items[av_prng_next_int(prng, corpus->len)];
      if (sample != context) total += update(model, word, sample, 0.0, rate, &step);
    }
    Pair *v = &model->vectors[word];
    v->x += step.x;
    v->y += step.y;
    av_plane_move(plane, points[word], v->x, v->y);
  }
  return total / (double)training->len;
}

static void run(const AvJson *input, AvTracer *t) {
  AvStrs vocabulary = {0};
  const AvJson *texts = av_get(input, "sentences");
  const int count = av_len(texts);
  AvInts *sentences = AV_NEW(AvInts, count);
  for (int s = 0; s < count; s++) {
    AvInts sentence = {0};
    const char *words = av_at_str(texts, s);
    const int size = (int)strlen(words);
    int start = 0;
    while (start <= size) {
      int end = start;
      while (end < size && words[end] != ' ') end++;
      const char *token = av_format("%.*s", end - start, words + start);
      int found = av_strs_index(&vocabulary, token);
      if (found < 0) {
        av_push(&vocabulary, token);
        found = vocabulary.len - 1;
      }
      av_push(&sentence, found);
      start = end + 1;
    }
    sentences[s] = sentence;
  }
  AvInts corpus = {0};
  for (int s = 0; s < count; s++) {
    for (int k = 0; k < sentences[s].len; k++) av_push(&corpus, sentences[s].items[k]);
  }
  const WordPairs training = pairs(sentences, count, (int)av_get_int(input, "window"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int words = vocabulary.len;
  Embeddings model = new_embeddings(words, &prng);

  AvPlane *plane = av_plane(t, "embeddings", av_get(input, "plane"));
  int *points = AV_NEW(int, words);
  const AvJson *groups = av_get(input, "groups");
  for (int w = 0; w < words; w++) {
    const int point = av_plane_add_labelled(plane, model.vectors[w].x, model.vectors[w].y, vocabulary.items[w], "dot");
    av_plane_group(plane, point, (int)av_at_int(groups, w));
    points[w] = point;
  }
  const char *series[] = {"loss"};
  AvPlot *chart = av_plot(t, "loss", series, 1, "epoch", "loss per pair");
  av_set(t, "pairs", av_int(training.len));
  const int negatives = (int)av_get_int(input, "negatives");
  const double rate = av_get_real(input, "rate");
  const int epochs = (int)av_get_int(input, "epochs");
  const int every = (int)av_get_int(input, "every");
  for (int e = 1; e <= epochs; e++) {
    const double loss = epoch(&model, &training, &corpus, negatives, rate, plane, points, &prng);
    if (e == 1) {
      av_note(t, "Later epochs repeat exactly these steps. From here on the words are redrawn every few epochs");
      av_pause(t);  // training goes on, but its steps are no longer recorded
    }
    if (e % every == 0 || e == epochs) {
      av_resume(t);
      av_set(t, "epoch", av_int(e));
      for (int w = 0; w < words; w++) av_plane_move(plane, points[w], model.vectors[w].x, model.vectors[w].y);
      av_plot_add(chart, "loss", e, loss);
      av_pause(t);
    }
  }
  av_resume(t);
}

ALGOVIZ_TOPIC("machine-learning/word2vec", run);
