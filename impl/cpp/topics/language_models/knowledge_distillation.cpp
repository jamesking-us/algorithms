// Knowledge distillation: a small student model learns from a teacher's whole probability table, not only from its top answer.
//
// The teacher is given: a table of scores, one per class, for every point. The student is softmax
// regression. It is trained twice from the same start: once on hard labels (the teacher's top class
// and nothing else) and once on the teacher's probabilities softened by a temperature.
#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
const std::vector<std::string> COLOURS = {"tree", "active", "done"};
enum { LOSS, WRONG };  // the columns of the results table

using Weights = std::vector<std::array<double, 3>>;  // w_x, w_y, b for each class
using Point = std::pair<double, double>;
using Polygon = std::vector<Point>;
using Table = std::vector<std::vector<double>>;  // one row of numbers per point

// The softmax of scores / temperature. A temperature above 1 moves probability from the top class to the others.
std::vector<double> soften(const std::vector<double>& scores, double temperature) {
  const double top = *std::max_element(scores.begin(), scores.end());
  std::vector<double> p;
  for (double score : scores) p.push_back(fmath::exp((score - top) / temperature));
  double total = 0.0;
  for (double value : p) total += value;
  for (double& value : p) value /= total;
  return p;
}

// The class with the highest score; the earliest of several equal.
int top_class(const std::vector<double>& scores) {
  int best = 0;
  for (int k = 1; k < static_cast<int>(scores.size()); k++) {
    if (scores[k] > scores[best]) best = k;
  }
  return best;
}

// Each class's score w_x·x + w_y·y + b at a position.
std::vector<double> student_scores(const Weights& weights, double x, double y) {
  std::vector<double> z;
  for (const auto& w : weights) z.push_back(w[0] * x + w[1] * y + w[2]);
  return z;
}

// How far the student is from the teacher on these points: the average cross-entropy between
// the teacher's probabilities and the student's, both at temperature 1.
double distance(const Weights& weights, const std::vector<Point>& points, const Table& teacher) {
  double total = 0.0;
  for (std::size_t i = 0; i < points.size(); i++) {
    const std::vector<double> z = student_scores(weights, points[i].first, points[i].second);
    const double top = *std::max_element(z.begin(), z.end());
    double spread = 0.0;
    for (double score : z) spread += fmath::exp(score - top);
    const double log_sum = top + fmath::log(spread);
    const std::vector<double> q = soften(teacher[i], 1.0);
    for (std::size_t k = 0; k < z.size(); k++) {
      total += q[k] * (log_sum - z[k]);  // -q_k · log p_k, written so that it never asks for log(0)
    }
  }
  return total / static_cast<double>(points.size());
}

// The part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman).
Polygon clip(const Polygon& polygon, double a, double b, double c) {
  Polygon kept;
  for (std::size_t k = 0; k < polygon.size(); k++) {
    const auto [px, py] = polygon[k];
    const auto [qx, qy] = polygon[(k + 1) % polygon.size()];
    const double p_side = a * px + b * py + c;
    const double q_side = a * qx + b * qy + c;
    if (p_side >= 0.0) kept.emplace_back(px, py);
    if ((p_side >= 0.0) != (q_side >= 0.0)) {
      const double share = p_side / (p_side - q_side);
      kept.emplace_back(px + share * (qx - px), py + share * (qy - py));
    }
  }
  return kept;
}

// Where class k scores at least as high as every other class: the plane cut by one line per rival.
Polygon region(const TracedPlane& plane, const Weights& weights, int k) {
  Polygon polygon = {{plane.x_min(), plane.y_min()}, {plane.x_max(), plane.y_min()},
                     {plane.x_max(), plane.y_max()}, {plane.x_min(), plane.y_max()}};
  for (int j = 0; j < static_cast<int>(weights.size()); j++) {
    if (j != k && !polygon.empty()) {
      polygon = clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1],
                     weights[k][2] - weights[j][2]);
    }
  }
  return polygon.size() >= 3 ? polygon : Polygon{};
}

// What a training run needs besides its targets: the data and the step sizes.
struct Task {
  std::vector<Point> points;
  Table teacher;  // the teacher's scores for each training point
  std::vector<Point> held_out;
  Table held_out_teacher;
  double rate;
  int epochs;
  int every;
};

// Gradient descent from all-zero weights on the cross-entropy between `targets` and the student's
// probabilities at `temperature`. Returns the weights, one row (w_x, w_y, b) per class.
Weights train(const std::string& name, const Table& targets, double temperature, const Task& task, TracedPlane& plane,
              TracedPlot& chart, Tracer& t) {
  const double n = static_cast<double>(task.points.size());
  const int classes = static_cast<int>(targets[0].size());
  Weights weights(static_cast<std::size_t>(classes), {0.0, 0.0, 0.0});
  for (int epoch = 1; epoch <= task.epochs; epoch++) {
    chart.add(name, epoch - 1, distance(weights, task.held_out, task.held_out_teacher));
    Weights slopes(static_cast<std::size_t>(classes), {0.0, 0.0, 0.0});
    for (std::size_t i = 0; i < task.points.size(); i++) {
      const auto [x, y] = task.points[i];
      const std::vector<double> p = soften(student_scores(weights, x, y), temperature);
      for (int k = 0; k < classes; k++) {
        // Softened scores have slopes 1/T as large; the customary factor T² keeps the step size comparable.
        const double error = (p[k] - targets[i][k]) * temperature;
        slopes[k][0] += error * x;
        slopes[k][1] += error * y;
        slopes[k][2] += error;
      }
    }
    for (int k = 0; k < classes; k++) {
      for (int m = 0; m < 3; m++) weights[k][m] -= task.rate * slopes[k][m] / n;
    }
    if (epoch % task.every == 0 || epoch == task.epochs) {
      t.set("epoch", epoch);
      for (int k = 0; k < classes; k++) {
        plane.path(name + ", class " + std::to_string(k + 1), region(plane, weights, k), true, COLOURS[k]);
      }
    }
  }
  chart.add(name, task.epochs, distance(weights, task.held_out, task.held_out_teacher));
  return weights;
}

// Compare a trained student with the teacher on the held-out points. Returns the dots where their top classes differ.
std::vector<int> judge(int row, const Weights& weights, const Task& task, const std::vector<int>& dots,
                       TracedPlane& plane, TracedGrid& results) {
  std::vector<int> wrong;
  for (std::size_t i = 0; i < task.held_out.size(); i++) {
    const std::vector<double> z = student_scores(weights, task.held_out[i].first, task.held_out[i].second);
    if (top_class(z) != top_class(task.held_out_teacher[i])) wrong.push_back(dots[i]);
  }
  if (!wrong.empty()) plane.mark_all(wrong, "rejected");
  results.set_real(row, LOSS, distance(weights, task.held_out, task.held_out_teacher));
  results.set(row, WRONG, static_cast<int>(wrong.size()));
  return wrong;
}

// The teacher's scores for one point of the input.
std::vector<double> scores_of(const Json& item) {
  std::vector<double> scores;
  for (const Json& score : item[2].as_array()) scores.push_back(score.as_double());
  return scores;
}

void run(const Json& input, Tracer& t) {
  const int classes = static_cast<int>(input["train"][0][2].size());
  for (int k = 0; k < classes; k++) t.legend(COLOURS[k], "Class " + std::to_string(k + 1));
  t.legend("rejected", "Disagrees with the teacher");
  t.legend("pivot", "Hard-label student");
  const double temperature = input["temperature"].as_double();
  TracedPlane plane = t.plane("points", input["plane"]);
  Task task;
  for (const Json& item : input["train"].as_array()) {
    const std::vector<double> scores = scores_of(item);
    const int dot = plane.add(item[0].as_double(), item[1].as_double());
    plane.group(dot, top_class(scores));
    task.points.emplace_back(item[0].as_double(), item[1].as_double());
    task.teacher.push_back(scores);
  }
  std::vector<int> dots;
  for (const Json& item : input["held_out"].as_array()) {
    const std::vector<double> scores = scores_of(item);
    const int dot = plane.add(item[0].as_double(), item[1].as_double(), std::nullopt, "diamond");
    plane.group(dot, top_class(scores));
    task.held_out.emplace_back(item[0].as_double(), item[1].as_double());
    task.held_out_teacher.push_back(scores);
    dots.push_back(dot);
  }
  TracedPlot chart = t.plot("distance from the teacher", {"hard labels", "soft targets"}, "epoch", "held-out cross-entropy");
  TracedGrid results = t.table("results", {"hard labels", "soft targets"}, {"held-out loss", "disagreements"});
  task.rate = input["learning_rate"].as_double();
  task.epochs = static_cast<int>(input["epochs"].as_int());
  task.every = static_cast<int>(input["every"].as_int());

  // Student 1: only the teacher's top class for each point, as a 1 among 0s.
  Table hard;
  for (const std::vector<double>& scores : task.teacher) {
    std::vector<double> target(static_cast<std::size_t>(classes), 0.0);
    target[top_class(scores)] = 1.0;
    hard.push_back(target);
  }
  t.set("temperature", 1);
  Weights weights = train("hard labels", hard, 1.0, task, plane, chart, t);
  const std::vector<int> wrong = judge(0, weights, task, dots, plane, results);
  for (int k = 0; k < classes; k++) {  // this student's regions stay on screen, in one colour, to compare with the next
    plane.path("hard labels, class " + std::to_string(k + 1), region(plane, weights, k), true, "pivot");
  }

  // Student 2: the same model from the same start, on the teacher's probabilities at the temperature.
  t.note("The same student starts again from zero, now on the teacher's softened probabilities");
  if (!wrong.empty()) plane.mark_all(wrong, "idle");
  Table soft;
  for (const std::vector<double>& scores : task.teacher) soft.push_back(soften(scores, temperature));
  t.set("temperature", temperature);
  weights = train("soft targets", soft, temperature, task, plane, chart, t);
  judge(1, weights, task, dots, plane, results);
}

ALGOVIZ_TOPIC("language-models/knowledge-distillation", run)

}  // namespace
