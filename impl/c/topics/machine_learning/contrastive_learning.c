// Contrastive learning: pull the two views of each item together and push every other item away.
//
// Every view has an embedding, a point on the unit circle, and the similarity of two views is the dot
// product of their embeddings. For each view the loss is a softmax over all the other views, at a
// temperature, that wants the partner view to win (InfoNCE). Gradient descent moves the points along the
// circle. Here each embedding is its own free parameter; a real system trains a network that produces them.
#include "algoviz/topic.h"

typedef struct {
  double x, y;
} Vec;

// Newton's method for the square root, written out so every language rounds the same way.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int k = 0; k < 60; k++) guess = 0.5 * (guess + x / guess);
  return guess;
}

// The unit vector in the direction of v.
static Vec onto_circle(Vec v) {
  const double length = square_root(v.x * v.x + v.y * v.y);
  return (Vec){v.x / length, v.y / length};
}

// The dot product of two unit vectors: the cosine of the angle between them.
static double similarity(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }

// Views 2k and 2k+1 are the two views of item k.
static int partner(int view) { return view % 2 == 0 ? view + 1 : view - 1; }

// The softmax over every view but i itself of similarity / temperature: how hard i looks at each.
static double *attention(const Vec *u, int n, int i, double temperature) {
  double *scores = AV_NEW(double, n);
  for (int k = 0; k < n; k++) scores[k] = similarity(u[i], u[k]) / temperature;
  double top = scores[partner(i)];
  for (int k = 0; k < n; k++) {
    if (k != i && scores[k] > top) top = scores[k];
  }
  double *weights = AV_NEW(double, n);
  for (int k = 0; k < n; k++) weights[k] = k == i ? 0.0 : av_exp(scores[k] - top);
  double total = 0.0;
  for (int k = 0; k < n; k++) total += weights[k];
  for (int k = 0; k < n; k++) weights[k] = weights[k] / total;
  return weights;
}

// The mean over views of -log(share of the softmax the partner gets); without the push, just -similarity / T.
static double loss(const Vec *u, int n, double temperature, bool push) {
  double total = 0.0;
  for (int i = 0; i < n; i++) {
    if (push) {
      total -= av_log(attention(u, n, i, temperature)[partner(i)]);
    } else {
      total -= similarity(u[i], u[partner(i)]) / temperature;
    }
  }
  return total / (double)n;
}

// The slope of the loss with respect to each embedding.
// The loss of view i changes with the similarity s(i, k) at the rate (p(i, k) - [k is i's partner]) / T:
// negative for the partner (raise that similarity), positive for everyone else (lower it).
static Vec *slopes(const Vec *u, int n, double temperature, bool push) {
  Vec *result = AV_NEW(Vec, n);
  for (int i = 0; i < n; i++) {
    const double *p = push ? attention(u, n, i, temperature) : AV_NEW(double, n);
    for (int k = 0; k < n; k++) {
      if (k == i) continue;
      const double rate = (p[k] - (k == partner(i) ? 1.0 : 0.0)) / (temperature * (double)n);
      // s(i, k) = u[i] . u[k] depends on both ends.
      result[i].x += rate * u[k].x;
      result[i].y += rate * u[k].y;
      result[k].x += rate * u[i].x;
      result[k].y += rate * u[i].y;
    }
  }
  return result;
}

// One step of gradient descent, then every embedding is put back on the circle.
static void step(Vec *u, int n, double temperature, bool push, double rate) {
  const Vec *g = slopes(u, n, temperature, push);
  for (int i = 0; i < n; i++) u[i] = onto_circle((Vec){u[i].x - rate * g[i].x, u[i].y - rate * g[i].y});
}

// The mean similarity of a view and its partner: 1 when every pair has met.
static double own_pair(const Vec *u, int n) {
  double total = 0.0;
  for (int i = 0; i < n; i++) total += similarity(u[i], u[partner(i)]);
  return total / (double)n;
}

// The mean, over views, of the similarity to the closest view of a different item.
static double nearest_other(const Vec *u, int n) {
  double total = 0.0;
  for (int i = 0; i < n; i++) {
    double best = -1.0;
    for (int k = 0; k < n; k++) {
      if (k != i && k != partner(i)) {
        const double s = similarity(u[i], u[k]);
        if (best < s) best = s;
      }
    }
    total += best;
  }
  return total / (double)n;
}

// Points around the unit circle, for the picture only, as x0, y0, x1, y1, ...
static double *circle(int segments) {
  double *points = AV_NEW(double, 2 * segments);
  for (int k = 0; k < segments; k++) {
    const double angle = 2.0 * AV_PI * k / segments;
    points[2 * k] = av_cos(angle);
    points[2 * k + 1] = av_sin(angle);
  }
  return points;
}

static void run(const AvJson *input, AvTracer *t) {
  const int items = av_len(av_get(input, "items"));
  const char **names = av_as_strs(av_get(input, "items"));
  const double temperature = av_get_real(input, "temperature");
  const bool push = av_get_bool(input, "push");
  const double start_spread = av_get_real(input, "start_spread");
  const double rate = av_get_real(input, "rate");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  // An untrained start: every embedding is the same direction plus a little noise.
  const int n = 2 * items;
  Vec *u = AV_NEW(Vec, n);
  for (int i = 0; i < n; i++) {
    const double dx = av_prng_next_gaussian(&prng) * start_spread;
    const double dy = av_prng_next_gaussian(&prng) * start_spread;
    u[i] = onto_circle((Vec){1.0 + dx, dy});
  }

  AvPlane *plane = av_plane(t, "embeddings", av_get(input, "plane"));
  av_plane_path(plane, "unit circle", circle(48), 48, true, NULL);
  int *points = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    const int point = av_plane_add_labelled(plane, u[i].x, u[i].y, av_format("%s%d", names[i / 2], i % 2 + 1), "dot");
    av_plane_group(plane, point, i / 2);
    points[i] = point;
  }
  AvPlot *chart = av_plot(t, "similarity", ((const char *[]){"own pair", "nearest other item"}), 2, "epoch", "similarity");
  AvPlot *loss_chart = av_plot(t, "loss", ((const char *[]){"loss"}), 1, "epoch", "loss");
  av_set(t, "temperature", av_real(temperature));
  av_set(t, "epoch", av_int(0));
  av_plot_add(chart, "own pair", 0, own_pair(u, n));
  av_plot_add(chart, "nearest other item", 0, nearest_other(u, n));
  av_plot_add(loss_chart, "loss", 0, loss(u, n, temperature, push));
  if (!push) av_note(t, "The push-apart term is switched off: only the pull between the two views of an item is left");

  const int epochs = (int)av_get_int(input, "epochs");
  const int every = (int)av_get_int(input, "every");
  for (int epoch = 1; epoch <= epochs; epoch++) {
    step(u, n, temperature, push, rate);
    if (epoch % every == 0 || epoch == epochs) {
      av_set(t, "epoch", av_int(epoch));
      for (int i = 0; i < n; i++) av_plane_move(plane, points[i], u[i].x, u[i].y);
      av_plot_add(chart, "own pair", epoch, own_pair(u, n));
      av_plot_add(chart, "nearest other item", epoch, nearest_other(u, n));
      av_plot_add(loss_chart, "loss", epoch, loss(u, n, temperature, push));
    }
  }

  const double pair = own_pair(u, n);
  const double other = nearest_other(u, n);
  av_set(t, "own pair", av_real(pair));
  av_set(t, "nearest other item", av_real(other));
  // With the items spread evenly round the circle, neighbours would be this similar and no more.
  const double even = av_cos(2.0 * AV_PI / (double)items);
  if (other > 0.9) {
    av_note(t, "Other items are as close as the partner: the embedding cannot tell items apart");
  } else if (pair > 0.9 && other > even + 0.15) {
    av_note(t, "Each pair has met, but the items are still crowded together, not spread evenly round the circle: the push apart has been weak");
  } else if (pair > 0.9) {
    av_note(t, "Each pair has met and the items stand apart: similarity now means same item");
  } else {
    av_note(t, "The pairs have not met yet");
  }
}

ALGOVIZ_TOPIC("machine-learning/contrastive-learning", run);
