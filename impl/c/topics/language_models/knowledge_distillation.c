// Knowledge distillation: a small student model learns from a teacher's whole probability table, not only from its top answer.
//
// The teacher is given: a table of scores, one per class, for every point. The student is softmax
// regression. It is trained twice from the same start: once on hard labels (the teacher's top class
// and nothing else) and once on the teacher's probabilities softened by a temperature.
#include "algoviz/topic.h"

// The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
enum { MAX_CLASSES = 3 };
static const char *const COLOURS[MAX_CLASSES] = {"tree", "active", "done"};
enum { LOSS, WRONG };  // the columns of the results table

typedef struct {
  double w[MAX_CLASSES][3];  // w_x, w_y, b for each class
} Weights;

typedef struct {
  double x;
  double y;
} Point;
typedef AV_VEC(Point) Polygon;

// The softmax of scores / temperature into p. A temperature above 1 moves probability from the top class to the others.
static void soften(const double *scores, int n, double temperature, double *p) {
  double top = scores[0];
  for (int k = 1; k < n; k++) {
    if (top < scores[k]) top = scores[k];
  }
  for (int k = 0; k < n; k++) p[k] = av_exp((scores[k] - top) / temperature);
  double total = 0.0;
  for (int k = 0; k < n; k++) total += p[k];
  for (int k = 0; k < n; k++) p[k] /= total;
}

// The class with the highest score; the earliest of several equal.
static int top_class(const double *scores, int n) {
  int best = 0;
  for (int k = 1; k < n; k++) {
    if (scores[k] > scores[best]) best = k;
  }
  return best;
}

// Each class's score w_x·x + w_y·y + b at a position, into z.
static void student_scores(const Weights *weights, int classes, double x, double y, double *z) {
  for (int k = 0; k < classes; k++) z[k] = weights->w[k][0] * x + weights->w[k][1] * y + weights->w[k][2];
}

// How far the student is from the teacher on these points: the average cross-entropy between
// the teacher's probabilities and the student's, both at temperature 1.
static double distance(const Weights *weights, int classes, const Point *points, int n, const double *teacher) {
  double total = 0.0;
  double z[MAX_CLASSES];
  double q[MAX_CLASSES];
  for (int i = 0; i < n; i++) {
    student_scores(weights, classes, points[i].x, points[i].y, z);
    double top = z[0];
    for (int k = 1; k < classes; k++) {
      if (top < z[k]) top = z[k];
    }
    double spread = 0.0;
    for (int k = 0; k < classes; k++) spread += av_exp(z[k] - top);
    const double log_sum = top + av_log(spread);
    soften(teacher + i * classes, classes, 1.0, q);
    for (int k = 0; k < classes; k++) {
      total += q[k] * (log_sum - z[k]);  // -q_k · log p_k, written so that it never asks for log(0)
    }
  }
  return total / (double)n;
}

// The part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman).
static Polygon clip(const Polygon *polygon, double a, double b, double c) {
  Polygon kept = {0};
  for (int k = 0; k < polygon->len; k++) {
    const double px = polygon->items[k].x, py = polygon->items[k].y;
    const double qx = polygon->items[(k + 1) % polygon->len].x, qy = polygon->items[(k + 1) % polygon->len].y;
    const double p_side = a * px + b * py + c;
    const double q_side = a * qx + b * qy + c;
    if (p_side >= 0.0) av_push(&kept, (Point){px, py});
    if ((p_side >= 0.0) != (q_side >= 0.0)) {
      const double share = p_side / (p_side - q_side);
      av_push(&kept, (Point){px + share * (qx - px), py + share * (qy - py)});
    }
  }
  return kept;
}

// Where class k scores at least as high as every other class: the plane cut by one line per rival.
static Polygon region(const AvPlane *plane, const Weights *weights, int classes, int k) {
  Polygon polygon = {0};
  av_push(&polygon, (Point){av_plane_x_min(plane), av_plane_y_min(plane)});
  av_push(&polygon, (Point){av_plane_x_max(plane), av_plane_y_min(plane)});
  av_push(&polygon, (Point){av_plane_x_max(plane), av_plane_y_max(plane)});
  av_push(&polygon, (Point){av_plane_x_min(plane), av_plane_y_max(plane)});
  for (int j = 0; j < classes; j++) {
    if (j != k && polygon.len > 0) {
      polygon = clip(&polygon, weights->w[k][0] - weights->w[j][0], weights->w[k][1] - weights->w[j][1],
                     weights->w[k][2] - weights->w[j][2]);
    }
  }
  if (polygon.len < 3) polygon.len = 0;
  return polygon;
}

// Draw a region as a closed path; an empty one removes the path.
static void draw_region(AvPlane *plane, const char *name, const Polygon *polygon, const char *state, int line) {
  av_plane_path_(plane, name, (const double *)polygon->items, polygon->len, true, state, false, line);
}

// What a training run needs besides its targets: the data and the step sizes.
typedef struct {
  Point *points;
  int count;
  double *teacher;  // the teacher's scores for each training point, `classes` per point
  Point *held_out;
  int held_out_count;
  double *held_out_teacher;
  int classes;
  double rate;
  int epochs;
  int every;
} Task;

// Gradient descent from all-zero weights on the cross-entropy between `targets` and the student's
// probabilities at `temperature`. Fills the weights, one row (w_x, w_y, b) per class.
static void train(const char *name, const double *targets, double temperature, const Task *task, AvPlane *plane,
                  AvPlot *chart, AvTracer *t, Weights *weights) {
  const double n = (double)task->count;
  const int classes = task->classes;
  memset(weights, 0, sizeof *weights);
  double z[MAX_CLASSES];
  double p[MAX_CLASSES];
  for (int epoch = 1; epoch <= task->epochs; epoch++) {
    av_plot_add(chart, name, epoch - 1,
                distance(weights, classes, task->held_out, task->held_out_count, task->held_out_teacher));
    Weights slopes = {{{0.0}}};
    for (int i = 0; i < task->count; i++) {
      const double x = task->points[i].x;
      const double y = task->points[i].y;
      student_scores(weights, classes, x, y, z);
      soften(z, classes, temperature, p);
      for (int k = 0; k < classes; k++) {
        // Softened scores have slopes 1/T as large; the customary factor T² keeps the step size comparable.
        const double error = (p[k] - targets[i * classes + k]) * temperature;
        slopes.w[k][0] += error * x;
        slopes.w[k][1] += error * y;
        slopes.w[k][2] += error;
      }
    }
    for (int k = 0; k < classes; k++) {
      for (int m = 0; m < 3; m++) weights->w[k][m] -= task->rate * slopes.w[k][m] / n;
    }
    if (epoch % task->every == 0 || epoch == task->epochs) {
      av_set(t, "epoch", av_int(epoch));
      for (int k = 0; k < classes; k++) {
        const Polygon polygon = region(plane, weights, classes, k);
        draw_region(plane, av_format("%s, class %d", name, k + 1), &polygon, COLOURS[k], __LINE__);
      }
    }
  }
  av_plot_add(chart, name, task->epochs,
              distance(weights, classes, task->held_out, task->held_out_count, task->held_out_teacher));
}

// Compare a trained student with the teacher on the held-out points. Returns the dots where their top classes differ.
static AvInts judge(int row, const Weights *weights, const Task *task, const int *dots, AvPlane *plane,
                    AvGrid *results) {
  AvInts wrong = {0};
  double z[MAX_CLASSES];
  for (int i = 0; i < task->held_out_count; i++) {
    student_scores(weights, task->classes, task->held_out[i].x, task->held_out[i].y, z);
    if (top_class(z, task->classes) != top_class(task->held_out_teacher + i * task->classes, task->classes)) {
      av_push(&wrong, dots[i]);
    }
  }
  if (wrong.len > 0) av_plane_mark_all(plane, wrong.items, wrong.len, "rejected");
  av_grid_set_real(results, row, LOSS,
                   distance(weights, task->classes, task->held_out, task->held_out_count, task->held_out_teacher));
  av_grid_set(results, row, WRONG, wrong.len);
  return wrong;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *train_list = av_get(input, "train");
  const int classes = av_len(av_at(av_at(train_list, 0), 2));
  if (classes > MAX_CLASSES) av_fail("at most %d classes", MAX_CLASSES);
  for (int k = 0; k < classes; k++) av_legend(t, COLOURS[k], av_format("Class %d", k + 1));
  av_legend(t, "rejected", "Disagrees with the teacher");
  av_legend(t, "pivot", "Hard-label student");
  const double temperature = av_get_real(input, "temperature");
  AvPlane *plane = av_plane(t, "points", av_get(input, "plane"));
  Task task = {0};
  task.classes = classes;
  task.count = av_len(train_list);
  task.points = AV_NEW(Point, task.count);
  task.teacher = AV_NEW(double, task.count * classes);
  for (int i = 0; i < task.count; i++) {
    const AvJson *item = av_at(train_list, i);
    double *scores = task.teacher + i * classes;
    for (int k = 0; k < classes; k++) scores[k] = av_at_real(av_at(item, 2), k);
    const int dot = av_plane_add(plane, av_at_real(item, 0), av_at_real(item, 1));
    av_plane_group(plane, dot, top_class(scores, classes));
    task.points[i] = (Point){av_at_real(item, 0), av_at_real(item, 1)};
  }
  const AvJson *held_list = av_get(input, "held_out");
  task.held_out_count = av_len(held_list);
  task.held_out = AV_NEW(Point, task.held_out_count);
  task.held_out_teacher = AV_NEW(double, task.held_out_count * classes);
  int *dots = AV_NEW(int, task.held_out_count);
  for (int i = 0; i < task.held_out_count; i++) {
    const AvJson *item = av_at(held_list, i);
    double *scores = task.held_out_teacher + i * classes;
    for (int k = 0; k < classes; k++) scores[k] = av_at_real(av_at(item, 2), k);
    const int dot = av_plane_add_labelled(plane, av_at_real(item, 0), av_at_real(item, 1), NULL, "diamond");
    av_plane_group(plane, dot, top_class(scores, classes));
    task.held_out[i] = (Point){av_at_real(item, 0), av_at_real(item, 1)};
    dots[i] = dot;
  }
  const char *series[] = {"hard labels", "soft targets"};
  AvPlot *chart = av_plot(t, "distance from the teacher", series, 2, "epoch", "held-out cross-entropy");
  const char *result_cols[] = {"held-out loss", "disagreements"};
  AvGrid *results = av_table(t, "results", series, 2, result_cols, 2);
  task.rate = av_get_real(input, "learning_rate");
  task.epochs = (int)av_get_int(input, "epochs");
  task.every = (int)av_get_int(input, "every");

  // Student 1: only the teacher's top class for each point, as a 1 among 0s.
  double *hard = AV_NEW(double, task.count * classes);
  for (int i = 0; i < task.count; i++) hard[i * classes + top_class(task.teacher + i * classes, classes)] = 1.0;
  av_set(t, "temperature", av_int(1));
  Weights weights;
  train("hard labels", hard, 1.0, &task, plane, chart, t, &weights);
  const AvInts wrong = judge(0, &weights, &task, dots, plane, results);
  for (int k = 0; k < classes; k++) {  // this student's regions stay on screen, in one colour, to compare with the next
    const Polygon polygon = region(plane, &weights, classes, k);
    draw_region(plane, av_format("hard labels, class %d", k + 1), &polygon, "pivot", __LINE__);
  }

  // Student 2: the same model from the same start, on the teacher's probabilities at the temperature.
  av_note(t, "The same student starts again from zero, now on the teacher's softened probabilities");
  if (wrong.len > 0) av_plane_mark_all(plane, wrong.items, wrong.len, "idle");
  double *soft = AV_NEW(double, task.count * classes);
  for (int i = 0; i < task.count; i++) soften(task.teacher + i * classes, classes, temperature, soft + i * classes);
  av_set(t, "temperature", av_real(temperature));
  train("soft targets", soft, temperature, &task, plane, chart, t, &weights);
  judge(1, &weights, &task, dots, plane, results);
}

ALGOVIZ_TOPIC("language-models/knowledge-distillation", run);
