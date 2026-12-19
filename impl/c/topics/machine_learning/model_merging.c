// Model merging and task vectors: combine two fine-tuned copies of one model by doing arithmetic on their weights.
//
// A small network with two outputs ("heads", one per task) is first trained on a general task: the base. One copy
// is fine-tuned on task A, which trains head A and the shared hidden layer; another copy on task B. A task vector is
// what fine-tuning added: fine-tuned weights minus base weights. Merging adds both task vectors to the base, scaled
// by one number; scaling by one half is the plain average of the two copies. Without a shared base there are no task
// vectors, and the plain average of two separately trained networks is tried instead.
#include "algoviz/topic.h"

typedef struct {
  double x, y;
} Point;

// The tasks: which points of the square from -1 to 1 are class 1.
static int label(const char *rule, double x, double y) {
  if (strcmp(rule, "band") == 0) return -0.4 < x && x < 0.4 ? 1 : 0;
  if (strcmp(rule, "stripe") == 0) return -0.4 < y && y < 0.4 ? 1 : 0;
  if (strcmp(rule, "circle") == 0) return x * x + y * y < 0.45 ? 1 : 0;
  if (strcmp(rule, "cross") == 0) return x * y > 0.0 ? 1 : 0;
  return x > -0.2 && y > -0.2 ? 1 : 0;  // "corner"
}

static Point *make_points(AvPrng *prng, int count) {
  Point *points = AV_NEW(Point, count > 0 ? count : 1);
  for (int n = 0; n < count; n++) {
    const double x = av_prng_next_double(prng) * 2.0 - 1.0;
    const double y = av_prng_next_double(prng) * 2.0 - 1.0;
    points[n] = (Point){x, y};
  }
  return points;
}

// Two inputs, `hidden` tanh neurons, two sigmoid outputs. All the weights are kept in one flat list, in order:
// the hidden weights (from x, from y) for each neuron, the hidden biases, head 0's weights, head 1's weights, and
// the two head biases. Merging is arithmetic on such lists.
typedef struct {
  int hidden;
  int size;
  double *weights;
} Model;

static Model new_model(int hidden) { return (Model){hidden, 5 * hidden + 2, AV_NEW(double, 5 * hidden + 2)}; }

// Where the weight from hidden neuron j to a head is kept.
static int head_weight(const Model *model, int head, int j) { return 3 * model->hidden + head * model->hidden + j; }
static int head_bias(const Model *model, int head) { return 5 * model->hidden + head; }

static void hidden_outputs(const Model *model, double x, double y, double *values) {
  const double *w = model->weights;
  for (int j = 0; j < model->hidden; j++) values[j] = av_tanh(w[2 * model->hidden + j] + w[2 * j] * x + w[2 * j + 1] * y);
}

// The probability a head gives to class 1.
static double output(const Model *model, int head, double x, double y, double *values) {
  hidden_outputs(model, x, y, values);
  double total = model->weights[head_bias(model, head)];
  for (int j = 0; j < model->hidden; j++) total += model->weights[head_weight(model, head, j)] * values[j];
  return av_sigmoid(total);
}

// Weights drawn evenly from -scale to scale, biases at zero.
static Model random_model(int hidden, double scale, AvPrng *prng) {
  Model model = new_model(hidden);
  for (int k = 0; k < 2 * hidden; k++) model.weights[k] = (av_prng_next_double(prng) * 2.0 - 1.0) * scale;
  for (int k = 3 * hidden; k < 5 * hidden; k++) model.weights[k] = (av_prng_next_double(prng) * 2.0 - 1.0) * scale;
  return model;
}

// A copy trained by full-batch gradient descent on the cross-entropy of the heads listed. A head not listed is
// not trained, but it still sees the hidden layer change under it.
static Model trained(const Model *model, const Point *points, int count, const char *const *rules, const int *heads,
                     int nheads, int epochs, double rate) {
  Model copy = new_model(model->hidden);
  for (int k = 0; k < model->size; k++) copy.weights[k] = model->weights[k];
  const int h = copy.hidden;
  double *w = copy.weights;
  double *slopes = AV_NEW(double, copy.size);
  double *values = AV_NEW(double, h);
  double *back = AV_NEW(double, h);
  for (int epoch = 0; epoch < epochs; epoch++) {
    for (int k = 0; k < copy.size; k++) slopes[k] = 0.0;
    for (int n = 0; n < count; n++) {
      const Point p = points[n];
      hidden_outputs(&copy, p.x, p.y, values);
      for (int j = 0; j < h; j++) back[j] = 0.0;
      for (int m = 0; m < nheads; m++) {
        const int head = heads[m];
        double total = w[head_bias(&copy, head)];
        for (int j = 0; j < h; j++) total += w[head_weight(&copy, head, j)] * values[j];
        const double error = av_sigmoid(total) - label(rules[head], p.x, p.y);
        slopes[head_bias(&copy, head)] += error;
        for (int j = 0; j < h; j++) {
          slopes[head_weight(&copy, head, j)] += error * values[j];
          back[j] += error * w[head_weight(&copy, head, j)];
        }
      }
      for (int j = 0; j < h; j++) {
        const double signal = back[j] * (1.0 - values[j] * values[j]);
        slopes[2 * j] += signal * p.x;
        slopes[2 * j + 1] += signal * p.y;
        slopes[2 * h + j] += signal;
      }
    }
    for (int k = 0; k < copy.size; k++) w[k] -= rate * slopes[k] / (double)count;
  }
  return copy;
}

static int accuracy(const Model *model, int head, const char *rule, const Point *points, int count) {
  double *values = AV_NEW(double, model->hidden);
  int right = 0;
  for (int n = 0; n < count; n++) {
    if ((output(model, head, points[n].x, points[n].y, values) >= 0.5) == (label(rule, points[n].x, points[n].y) == 1)) right++;
  }
  return 100 * right / count;
}

// base + scale · ((a - base) + (b - base)): both task vectors added to the base.
static Model combined(const Model *base, const Model *a, const Model *b, double scale) {
  Model model = new_model(base->hidden);
  for (int k = 0; k < base->size; k++) {
    model.weights[k] =
        base->weights[k] + scale * ((a->weights[k] - base->weights[k]) + (b->weights[k] - base->weights[k]));
  }
  return model;
}

static Model averaged(const Model *a, const Model *b) {
  Model model = new_model(a->hidden);
  for (int k = 0; k < a->size; k++) model.weights[k] = (a->weights[k] + b->weights[k]) / 2.0;
  return model;
}

// Newton's method for the square root: the same steps in every language.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int i = 0; i < 80; i++) {
    const double better = 0.5 * (guess + x / guess);
    if (better >= guess) break;
    guess = better;
  }
  return guess;
}

// A non-negative number as text with two decimals, the same in every language.
static const char *two_places(double x) {
  const int hundredths = (int)(x * 100.0 + 0.5);
  return av_format("%d.%d%d", hundredths / 100, hundredths / 10 % 10, hundredths % 10);
}

// The cosine of the angle between the two task vectors: 0 when they change unrelated weights.
static double cosine(const Model *base, const Model *a, const Model *b) {
  double dot = 0.0;
  double length_a = 0.0;
  double length_b = 0.0;
  for (int k = 0; k < base->size; k++) {
    const double da = a->weights[k] - base->weights[k];
    const double db = b->weights[k] - base->weights[k];
    dot += da * db;
    length_a += da * da;
    length_b += db * db;
  }
  if (length_a == 0.0 || length_b == 0.0) return 0.0;
  return dot / (square_root(length_a) * square_root(length_b));
}

// The table of models and the two planes, each showing one head's output over the square.
typedef struct {
  const char *const *tasks;
  const Point *test;
  int test_count;
  AvGrid *table;
  AvPlane *planes[2];
} Board;

static Board new_board(AvTracer *t, const char *const *rows, const char *const *tasks, const Point *training,
                       int ntrain, const Point *test, int test_count, const AvJson *spec) {
  const char *columns[] = {av_format("task A (%s) %%", tasks[0]), av_format("task B (%s) %%", tasks[1])};
  Board board = {tasks, test, test_count, av_table(t, "models", rows, 5, columns, 2), {NULL, NULL}};
  for (int head = 0; head < 2; head++) {
    const char *name = av_format("task %s: %s", head == 0 ? "A" : "B", tasks[head]);
    board.planes[head] = av_plane(t, name, spec);
    AvPlane *plane = board.planes[head];
    for (int n = 0; n < ntrain; n++) {
      const int dot = av_plane_add(plane, training[n].x, training[n].y);
      av_plane_group(plane, dot, label(tasks[head], training[n].x, training[n].y));
    }
  }
  return board;
}

typedef struct {
  const Model *model;
  int head;
  double *values;
} FieldContext;

static double field(void *context, double x, double y) {
  const FieldContext *c = context;
  return output(c->model, c->head, x, y, c->values);
}

typedef struct {
  int score[2];
} Scores;

// Draw both heads' outputs and fill the model's row with its test accuracy on each task.
static Scores show(Board *board, const Model *model, int row) {
  Scores scores;
  for (int head = 0; head < 2; head++) {
    FieldContext context = {model, head, AV_NEW(double, model->hidden)};
    av_plane_field_scaled(board->planes[head], 21, 21, field, &context, false, 0.0, 1.0);
    const int score = accuracy(model, head, board->tasks[head], board->test, board->test_count);
    av_grid_set(board->table, row, head, score);
    scores.score[head] = score;
  }
  return scores;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int ntrain = (int)av_get_int(input, "train");
  const Point *training = make_points(&prng, ntrain);
  const int test_count = (int)av_get_int(input, "test");
  const Point *test = make_points(&prng, test_count);
  const int hidden = (int)av_get_int(input, "hidden");
  const double scale = av_get_real(input, "scale");
  const double rate = av_get_real(input, "rate");
  const char *general[] = {av_at_str(av_get(input, "pretrain"), 0), av_at_str(av_get(input, "pretrain"), 1)};
  const char *tasks[] = {av_at_str(av_get(input, "tasks"), 0), av_at_str(av_get(input, "tasks"), 1)};
  const bool shared = av_get_bool(input, "shared_base");
  const int pretrain_epochs = (int)av_get_int(input, "pretrain_epochs");
  const int tune_epochs = (int)av_get_int(input, "tune_epochs");
  av_legend(t, "done", "Merged model");
  av_legend(t, "rejected", "Merge failed");
  static const int both[] = {0, 1};
  static const int only_a[] = {0};
  static const int only_b[] = {1};

  if (!shared) {
    static const char *const rows[] = {"start 1, general", "start 2, general", "1 tuned on A", "2 tuned on B", "average"};
    Board board = new_board(t, rows, tasks, training, ntrain, test, test_count, av_get(input, "plane"));
    const Model start_1 = random_model(hidden, scale, &prng);
    const Model first = trained(&start_1, training, ntrain, general, both, 2, pretrain_epochs, rate);
    show(&board, &first, 0);
    const Model start_2 = random_model(hidden, scale, &prng);
    const Model second = trained(&start_2, training, ntrain, general, both, 2, pretrain_epochs, rate);
    show(&board, &second, 1);
    av_notef(t, "Two networks trained on the same general task (%s and %s) from different random starts", general[0],
             general[1]);
    const Model tuned_a = trained(&first, training, ntrain, tasks, only_a, 1, tune_epochs, rate);
    const int best_a = show(&board, &tuned_a, 2).score[0];
    const Model tuned_b = trained(&second, training, ntrain, tasks, only_b, 1, tune_epochs, rate);
    const int best_b = show(&board, &tuned_b, 3).score[1];
    const Model average = averaged(&tuned_a, &tuned_b);
    const Scores merged = show(&board, &average, 4);
    if (merged.score[0] < best_a - 10) av_grid_mark(board.table, 4, 0, "rejected");
    if (merged.score[1] < best_b - 10) av_grid_mark(board.table, 4, 1, "rejected");
    av_notef(t, "Averaging their weights gives %d%% on task A and %d%% on task B, against %d%% and %d%% for the two tuned networks: hidden neuron 3 of one network has nothing to do with neuron 3 of the "
                "other, so their average is neither",
             merged.score[0], merged.score[1], best_a, best_b);
    return;
  }

  static const char *const rows[] = {"base", "tuned on A", "tuned on B", "average", "task arithmetic"};
  Board board = new_board(t, rows, tasks, training, ntrain, test, test_count, av_get(input, "plane"));
  const Model start = random_model(hidden, scale, &prng);
  const Model base = trained(&start, training, ntrain, general, both, 2, pretrain_epochs, rate);
  show(&board, &base, 0);
  av_notef(t, "The base: both heads trained on a general task (%s and %s) for %d epochs", general[0], general[1],
           pretrain_epochs);
  const Model tuned_a = trained(&base, training, ntrain, tasks, only_a, 1, tune_epochs, rate);
  const int best_a = show(&board, &tuned_a, 1).score[0];
  av_notef(t, "A copy fine-tuned on task A only (%s): %d%% on it", tasks[0], best_a);
  const Model tuned_b = trained(&base, training, ntrain, tasks, only_b, 1, tune_epochs, rate);
  const int best_b = show(&board, &tuned_b, 2).score[1];
  av_notef(t, "Another copy fine-tuned on task B only (%s): %d%% on it", tasks[1], best_b);
  av_set(t, "cosine of task vectors", av_real(cosine(&base, &tuned_a, &tuned_b)));

  AvPlot *chart = av_plot_with(t, "scaled task vectors", ((const char *[]){"task A", "task B"}), 2, "scale",
                               "test accuracy %", ((AvPlotOptions){.y_min = 0, .y_max = 100}));
  av_plot_reference(chart, "tuned on A", best_a);
  av_plot_reference(chart, "tuned on B", best_b);
  // The scale is chosen by accuracy on the training points; the test points are kept for judging the result.
  double chosen = 0.0;
  int chosen_fit = -1;
  const AvJson *scales = av_get(input, "scales");
  for (int s = 0; s < av_len(scales); s++) {
    const double scaling = av_at_real(scales, s);
    const Model model = combined(&base, &tuned_a, &tuned_b, scaling);
    av_plot_add(chart, "task A", scaling, accuracy(&model, 0, tasks[0], test, test_count));
    av_plot_add(chart, "task B", scaling, accuracy(&model, 1, tasks[1], test, test_count));
    const int fit_a = accuracy(&model, 0, tasks[0], training, ntrain);
    const int fit = fit_a + accuracy(&model, 1, tasks[1], training, ntrain);
    if (fit > chosen_fit) {
      chosen_fit = fit;
      chosen = scaling;
    }
  }
  const Model half = combined(&base, &tuned_a, &tuned_b, 0.5);
  const Scores average = show(&board, &half, 3);
  av_notef(t, "The average of the two copies is the base plus half of each task vector: %d%% and %d%%", average.score[0],
           average.score[1]);
  av_set(t, "chosen scale", av_real(chosen));
  const Model merge = combined(&base, &tuned_a, &tuned_b, chosen);
  const Scores merged = show(&board, &merge, 4);
  const int gap_a = merged.score[0] - best_a;
  const int gap_b = merged.score[1] - best_b;
  const int worst = gap_a < gap_b ? gap_a : gap_b;
  for (int head = 0; head < 2; head++) av_grid_mark(board.table, 4, head, worst >= -5 ? "done" : "rejected");
  if (worst >= -5) {
    av_notef(t, "Base + %s x (both task vectors), the scale picked on the training points: %d%% and %d%%, within 5 points of each fine-tuned copy on its own task, in one set of weights",
             two_places(chosen), merged.score[0], merged.score[1]);
  } else {
    av_notef(t, "Base + %s x (both task vectors): %d%% and %d%%. Both tasks pull on the same hidden neurons, and the merge costs up to %d points against the fine-tuned copies",
             two_places(chosen), merged.score[0], merged.score[1], -worst);
  }
}

ALGOVIZ_TOPIC("machine-learning/model-merging", run);
