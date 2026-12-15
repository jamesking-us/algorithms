// Low-rank adaptation (LoRA): leave a trained weight matrix W frozen and learn a small correction B·A beside it.
//
// The adapted layer computes (W + B·A)·x. Only the thin matrices B (outputs x rank) and A (rank x inputs)
// are trained, by gradient descent on a small regression task whose targets come from W plus a wanted
// change; W itself is never written.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;

// The matrix applied to a vector.
Vector times(const Matrix& matrix, const Vector& x) {
  Vector result;
  for (const Vector& row : matrix) {
    double total = 0.0;
    for (std::size_t j = 0; j < x.size(); j++) total += row[j] * x[j];
    result.push_back(total);
  }
  return result;
}

// The update B·A as a full matrix: every row of B against every column of A.
Matrix product(const Matrix& b, const Matrix& a) {
  Matrix result;
  for (std::size_t i = 0; i < b.size(); i++) {
    Vector row;
    for (std::size_t j = 0; j < a[0].size(); j++) {
      double total = 0.0;
      for (std::size_t k = 0; k < a.size(); k++) total += b[i][k] * a[k][j];
      row.push_back(total);
    }
    result.push_back(row);
  }
  return result;
}

// The frozen matrix W and the trainable pair B, A. B starts at zero, so the update B·A starts at zero too.
class Adapter {
 public:
  Adapter(Matrix frozen, int rank, Prng& prng) : frozen_(std::move(frozen)) {
    const std::size_t outputs = frozen_.size();
    const std::size_t inputs = frozen_[0].size();
    for (int k = 0; k < rank; k++) {
      Vector row;
      for (std::size_t j = 0; j < inputs; j++) {
        const double draw = prng.next_double();
        row.push_back((draw - 0.5) * 0.6);
      }
      a.push_back(row);
    }
    b.assign(outputs, Vector(static_cast<std::size_t>(rank), 0.0));
  }

  // The layer's output W·x + B·(A·x), and A·x, which the slopes need.
  std::pair<Vector, Vector> forward(const Vector& x) const {
    const Vector squeezed = times(a, x);
    const Vector base = times(frozen_, x);
    const Vector extra = times(b, squeezed);
    Vector out;
    for (std::size_t i = 0; i < base.size(); i++) out.push_back(base[i] + extra[i]);
    return {out, squeezed};
  }

  // Half the squared error, averaged over the examples.
  double loss(const Matrix& xs, const Matrix& ys) const {
    double total = 0.0;
    for (std::size_t n = 0; n < xs.size(); n++) {
      const Vector out = forward(xs[n]).first;
      for (std::size_t i = 0; i < out.size(); i++) total += (out[i] - ys[n][i]) * (out[i] - ys[n][i]);
    }
    return total / static_cast<double>(2 * xs.size());
  }

  // One step of gradient descent on A and B. No slope is computed for W: it is frozen.
  void step(const Matrix& xs, const Matrix& ys, double rate) {
    const std::size_t rank = a.size();
    const double count = static_cast<double>(xs.size());
    Matrix slope_a(rank, Vector(a[0].size(), 0.0));
    Matrix slope_b(b.size(), Vector(rank, 0.0));
    for (std::size_t n = 0; n < xs.size(); n++) {
      const auto [out, squeezed] = forward(xs[n]);
      Vector error;
      for (std::size_t i = 0; i < out.size(); i++) error.push_back(out[i] - ys[n][i]);
      for (std::size_t i = 0; i < error.size(); i++) {
        for (std::size_t k = 0; k < rank; k++) slope_b[i][k] += error[i] * squeezed[k];
      }
      for (std::size_t k = 0; k < rank; k++) {
        double back = 0.0;  // the error as seen through column k of B
        for (std::size_t i = 0; i < error.size(); i++) back += b[i][k] * error[i];
        for (std::size_t j = 0; j < xs[n].size(); j++) slope_a[k][j] += back * xs[n][j];
      }
    }
    for (std::size_t k = 0; k < rank; k++) {
      for (std::size_t j = 0; j < a[k].size(); j++) a[k][j] -= rate * slope_a[k][j] / count;
    }
    for (std::size_t i = 0; i < b.size(); i++) {
      for (std::size_t k = 0; k < rank; k++) b[i][k] -= rate * slope_b[i][k] / count;
    }
  }

  Matrix a;
  Matrix b;

 private:
  Matrix frozen_;
};

// The labels 1, 2, ... for the rows or columns of a table.
std::vector<std::string> numbered(int count) {
  std::vector<std::string> labels;
  for (int k = 0; k < count; k++) labels.push_back(std::to_string(k + 1));
  return labels;
}

void show(TracedGrid& table, const Matrix& values) {
  for (std::size_t r = 0; r < values.size(); r++) {
    for (std::size_t c = 0; c < values[r].size(); c++) {
      table.set_real(static_cast<int>(r), static_cast<int>(c), values[r][c]);
    }
  }
}

void run(const Json& input, Tracer& t) {
  TracedGrid frozen_table = t.grid("W (frozen)", input["frozen"]);
  TracedGrid wanted_table = t.grid("wanted change", input["wanted"]);
  const int outputs = frozen_table.rows();
  const int inputs = frozen_table.cols();
  Matrix frozen;
  Matrix wanted;
  Matrix goal;  // the matrix the fine-tuning should reach: W + the wanted change
  for (int r = 0; r < outputs; r++) {
    frozen.emplace_back();
    wanted.emplace_back();
    goal.emplace_back();
    for (int c = 0; c < inputs; c++) {
      frozen[r].push_back(frozen_table.real_value(r, c));
      wanted[r].push_back(wanted_table.real_value(r, c));
      goal[r].push_back(frozen[r][c] + wanted[r][c]);
    }
  }
  const int rank = static_cast<int>(input["rank"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Adapter model(frozen, rank, prng);

  // The task: examples whose targets come from the goal.
  Matrix xs;
  Matrix ys;
  for (int n = 0; n < static_cast<int>(input["examples"].as_int()); n++) {
    Vector x;
    for (int j = 0; j < inputs; j++) {
      const double draw = prng.next_double();
      x.push_back(draw * 2.0 - 1.0);
    }
    xs.push_back(x);
    ys.push_back(times(goal, x));
  }

  TracedGrid update_table = t.table("B·A", numbered(outputs), numbered(inputs));
  TracedGrid b_table = t.table("B", numbered(outputs), numbered(rank));
  TracedGrid a_table = t.table("A", numbered(rank), numbered(inputs));
  TracedPlot chart = t.plot("loss", {"loss"}, "epoch", "half mean squared error");
  t.set("numbers in W", outputs * inputs);
  t.set("numbers trained", rank * (outputs + inputs));
  show(b_table, model.b);
  show(a_table, model.a);
  show(update_table, product(model.b, model.a));

  const int epochs = static_cast<int>(input["epochs"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const int plot_every = static_cast<int>(input["plot_every"].as_int());
  const double rate = input["learning_rate"].as_double();
  for (int epoch = 1; epoch <= epochs; epoch++) {
    if ((epoch - 1) % plot_every == 0) chart.add("loss", epoch - 1, model.loss(xs, ys));
    model.step(xs, ys, rate);
    if (epoch % every == 0 || epoch == epochs) {
      t.set("epoch", epoch);
      show(b_table, model.b);
      show(a_table, model.a);
      show(update_table, product(model.b, model.a));
    }
  }
  const double final_loss = model.loss(xs, ys);
  chart.add("loss", epochs, final_loss);
  t.set("loss", final_loss);
  double gap = 0.0;  // the largest difference between the learned update and the wanted change
  const Matrix learned = product(model.b, model.a);
  for (int r = 0; r < outputs; r++) {
    for (int c = 0; c < inputs; c++) gap = std::max(gap, std::fabs(learned[r][c] - wanted[r][c]));
  }
  t.set("largest gap", gap);
  if (gap < 0.05) {
    t.note("B·A matches the wanted change with " + std::to_string(rank * (outputs + inputs)) +
           " trained numbers; W's " + std::to_string(outputs * inputs) + " were never written");
  } else {
    t.note("Rank " + std::to_string(rank) + " cannot reach the wanted change: the loss has stopped falling above zero");
  }
}

ALGOVIZ_TOPIC("language-models/low-rank-adaptation", run)

}  // namespace
