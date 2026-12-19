// Low-rank adaptation (LoRA): leave a trained weight matrix W frozen and learn a small correction B·A beside it.
//
// The adapted layer computes (W + B·A)·x. Only the thin matrices B (outputs x rank) and A (rank x inputs)
// are trained, by gradient descent on a small regression task whose targets come from W plus a wanted
// change; W itself is never written.
#include <math.h>

#include "algoviz/topic.h"

// A matrix of reals, row by row.
typedef struct {
  double *v;
  int rows;
  int cols;
} Matrix;

#define M(m, r, c) ((m)->v[(r) * (m)->cols + (c)])

static Matrix matrix_new(int rows, int cols) { return (Matrix){AV_NEW(double, rows * cols), rows, cols}; }

// The matrix applied to a vector, into result.
static void times(const Matrix *matrix, const double *x, double *result) {
  for (int r = 0; r < matrix->rows; r++) {
    double total = 0.0;
    for (int j = 0; j < matrix->cols; j++) total += M(matrix, r, j) * x[j];
    result[r] = total;
  }
}

// The update B·A as a full matrix: every row of B against every column of A.
static Matrix product(const Matrix *b, const Matrix *a) {
  Matrix result = matrix_new(b->rows, a->cols);
  for (int i = 0; i < b->rows; i++) {
    for (int j = 0; j < a->cols; j++) {
      double total = 0.0;
      for (int k = 0; k < a->rows; k++) total += M(b, i, k) * M(a, k, j);
      M(&result, i, j) = total;
    }
  }
  return result;
}

// The frozen matrix W and the trainable pair B, A. B starts at zero, so the update B·A starts at zero too.
typedef struct {
  Matrix a;
  Matrix b;
  Matrix frozen;
  // scratch, allocated once
  double *squeezed;
  double *base;
  double *extra;
  double *out;
  double *error;
  Matrix slope_a;
  Matrix slope_b;
} Adapter;

static Adapter adapter_new(Matrix frozen, int rank, AvPrng *prng) {
  Adapter m;
  m.frozen = frozen;
  const int outputs = frozen.rows;
  const int inputs = frozen.cols;
  m.a = matrix_new(rank, inputs);
  for (int k = 0; k < rank; k++) {
    for (int j = 0; j < inputs; j++) {
      const double draw = av_prng_next_double(prng);
      M(&m.a, k, j) = (draw - 0.5) * 0.6;
    }
  }
  m.b = matrix_new(outputs, rank);
  m.squeezed = AV_NEW(double, rank);
  m.base = AV_NEW(double, outputs);
  m.extra = AV_NEW(double, outputs);
  m.out = AV_NEW(double, outputs);
  m.error = AV_NEW(double, outputs);
  m.slope_a = matrix_new(rank, inputs);
  m.slope_b = matrix_new(outputs, rank);
  return m;
}

// The layer's output W·x + B·(A·x) into m->out, and A·x, which the slopes need, into m->squeezed.
static void forward(Adapter *m, const double *x) {
  times(&m->a, x, m->squeezed);
  times(&m->frozen, x, m->base);
  times(&m->b, m->squeezed, m->extra);
  for (int i = 0; i < m->frozen.rows; i++) m->out[i] = m->base[i] + m->extra[i];
}

// Half the squared error, averaged over the examples.
static double loss(Adapter *m, const Matrix *xs, const Matrix *ys) {
  double total = 0.0;
  for (int n = 0; n < xs->rows; n++) {
    forward(m, &M(xs, n, 0));
    for (int i = 0; i < m->frozen.rows; i++) total += (m->out[i] - M(ys, n, i)) * (m->out[i] - M(ys, n, i));
  }
  return total / (double)(2 * xs->rows);
}

// One step of gradient descent on A and B. No slope is computed for W: it is frozen.
static void step(Adapter *m, const Matrix *xs, const Matrix *ys, double rate) {
  const int rank = m->a.rows;
  const double count = (double)xs->rows;
  Matrix *slope_a = &m->slope_a;
  Matrix *slope_b = &m->slope_b;
  memset(slope_a->v, 0, sizeof(double) * (size_t)(slope_a->rows * slope_a->cols));
  memset(slope_b->v, 0, sizeof(double) * (size_t)(slope_b->rows * slope_b->cols));
  for (int n = 0; n < xs->rows; n++) {
    const double *x = &M(xs, n, 0);
    forward(m, x);
    const int outputs = m->frozen.rows;
    for (int i = 0; i < outputs; i++) m->error[i] = m->out[i] - M(ys, n, i);
    for (int i = 0; i < outputs; i++) {
      for (int k = 0; k < rank; k++) M(slope_b, i, k) += m->error[i] * m->squeezed[k];
    }
    for (int k = 0; k < rank; k++) {
      double back = 0.0;  // the error as seen through column k of B
      for (int i = 0; i < outputs; i++) back += M(&m->b, i, k) * m->error[i];
      for (int j = 0; j < xs->cols; j++) M(slope_a, k, j) += back * x[j];
    }
  }
  for (int k = 0; k < rank; k++) {
    for (int j = 0; j < m->a.cols; j++) M(&m->a, k, j) -= rate * M(slope_a, k, j) / count;
  }
  for (int i = 0; i < m->b.rows; i++) {
    for (int k = 0; k < rank; k++) M(&m->b, i, k) -= rate * M(slope_b, i, k) / count;
  }
}

// The labels 1, 2, ... for the rows or columns of a table.
static const char **numbered(int count) {
  const char **labels = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) labels[k] = av_format("%d", k + 1);
  return labels;
}

static void show(AvGrid *table, const Matrix *values) {
  for (int r = 0; r < values->rows; r++) {
    for (int c = 0; c < values->cols; c++) {
      av_grid_set_real(table, r, c, M(values, r, c));
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *frozen_table = av_grid(t, "W (frozen)", av_get(input, "frozen"));
  AvGrid *wanted_table = av_grid(t, "wanted change", av_get(input, "wanted"));
  const int outputs = av_grid_rows(frozen_table);
  const int inputs = av_grid_cols(frozen_table);
  Matrix frozen = matrix_new(outputs, inputs);
  Matrix wanted = matrix_new(outputs, inputs);
  Matrix goal = matrix_new(outputs, inputs);  // the matrix the fine-tuning should reach: W + the wanted change
  for (int r = 0; r < outputs; r++) {
    for (int c = 0; c < inputs; c++) {
      M(&frozen, r, c) = av_grid_real_value(frozen_table, r, c);
      M(&wanted, r, c) = av_grid_real_value(wanted_table, r, c);
      M(&goal, r, c) = M(&frozen, r, c) + M(&wanted, r, c);
    }
  }
  const int rank = (int)av_get_int(input, "rank");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Adapter model = adapter_new(frozen, rank, &prng);

  // The task: examples whose targets come from the goal.
  const int examples = (int)av_get_int(input, "examples");
  Matrix xs = matrix_new(examples, inputs);
  Matrix ys = matrix_new(examples, outputs);
  for (int n = 0; n < examples; n++) {
    for (int j = 0; j < inputs; j++) {
      const double draw = av_prng_next_double(&prng);
      M(&xs, n, j) = draw * 2.0 - 1.0;
    }
    times(&goal, &M(&xs, n, 0), &M(&ys, n, 0));
  }

  AvGrid *update_table = av_table(t, "B·A", numbered(outputs), outputs, numbered(inputs), inputs);
  AvGrid *b_table = av_table(t, "B", numbered(outputs), outputs, numbered(rank), rank);
  AvGrid *a_table = av_table(t, "A", numbered(rank), rank, numbered(inputs), inputs);
  const char *series[] = {"loss"};
  AvPlot *chart = av_plot(t, "loss", series, 1, "epoch", "half mean squared error");
  av_set(t, "numbers in W", av_int(outputs * inputs));
  av_set(t, "numbers trained", av_int(rank * (outputs + inputs)));
  show(b_table, &model.b);
  show(a_table, &model.a);
  Matrix update = product(&model.b, &model.a);
  show(update_table, &update);

  const int epochs = (int)av_get_int(input, "epochs");
  const int every = (int)av_get_int(input, "every");
  const int plot_every = (int)av_get_int(input, "plot_every");
  const double rate = av_get_real(input, "learning_rate");
  for (int epoch = 1; epoch <= epochs; epoch++) {
    if ((epoch - 1) % plot_every == 0) av_plot_add(chart, "loss", epoch - 1, loss(&model, &xs, &ys));
    step(&model, &xs, &ys, rate);
    if (epoch % every == 0 || epoch == epochs) {
      av_set(t, "epoch", av_int(epoch));
      show(b_table, &model.b);
      show(a_table, &model.a);
      update = product(&model.b, &model.a);
      show(update_table, &update);
    }
  }
  const double final_loss = loss(&model, &xs, &ys);
  av_plot_add(chart, "loss", epochs, final_loss);
  av_set(t, "loss", av_real(final_loss));
  double gap = 0.0;  // the largest difference between the learned update and the wanted change
  const Matrix learned = product(&model.b, &model.a);
  for (int r = 0; r < outputs; r++) {
    for (int c = 0; c < inputs; c++) {
      const double difference = fabs(M(&learned, r, c) - M(&wanted, r, c));
      if (gap < difference) gap = difference;
    }
  }
  av_set(t, "largest gap", av_real(gap));
  if (gap < 0.05) {
    av_notef(t, "B·A matches the wanted change with %d trained numbers; W's %d were never written",
             rank * (outputs + inputs), outputs * inputs);
  } else {
    av_notef(t, "Rank %d cannot reach the wanted change: the loss has stopped falling above zero", rank);
  }
}

ALGOVIZ_TOPIC("language-models/low-rank-adaptation", run);
