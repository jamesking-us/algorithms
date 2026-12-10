// Matrix factorization: learn a few numbers per user and per item whose products reproduce the known ratings, then use them to fill the gaps.
//
// Each user u gets a vector p_u and each item i a vector q_i, both of length k. The predicted rating is the dot
// product p_u . q_i. Stochastic gradient descent visits the known ratings one at a time, in a random order
// each epoch, and nudges both vectors to shrink the error e = r - p_u . q_i, with a small penalty on their size
// so that they do not grow to fit noise:
//
//     p_u += rate * (e * q_i - penalty * p_u)        q_i += rate * (e * p_u - penalty * q_i)
//
// The gaps are never trained on. Their predictions come for free, from vectors shaped by the other ratings.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Rating {
  int user;
  int item;
  double value;
};

struct Cell {
  int user;
  int item;
};

// p_u . q_i, untraced.
double predict(const TracedGrid& users, const TracedGrid& items, int u, int i) {
  double total = 0.0;
  for (int f = 0; f < users.cols(); f++) total += users.real_value(u, f) * items.real_value(i, f);
  return total;
}

// One update from one known rating; returns the error before it.
double sgd_step(TracedGrid& users, TracedGrid& items, int u, int i, double rating, double rate, double penalty) {
  const double error = rating - predict(users, items, u, i);
  for (int f = 0; f < users.cols(); f++) {
    const double p = users.real_value(u, f);
    const double q = items.real_value(i, f);
    users.set_real(u, f, p + rate * (error * q - penalty * p));
    items.set_real(i, f, q + rate * (error * p - penalty * q));
  }
  return error;
}

double mean_squared_error(const TracedGrid& users, const TracedGrid& items, const std::vector<Rating>& known) {
  double total = 0.0;
  for (const Rating& r : known) {
    const double e = r.value - predict(users, items, r.user, r.item);
    total += e * e;
  }
  return total / static_cast<double>(known.size());
}

// Write the prediction into every cell that had no rating.
void fill_gaps(TracedGrid& ratings, const TracedGrid& users, const TracedGrid& items, const std::vector<Cell>& gaps) {
  for (const Cell& g : gaps) ratings.set_real(g.user, g.item, predict(users, items, g.user, g.item));
}

// Train on the known ratings for a number of epochs.
//
// The first epoch is shown in full; after that the error is plotted every epoch, and the tables are brought
// up to date every `every` epochs and at the end.
double factorize(TracedGrid& ratings, TracedGrid& users, TracedGrid& items, TracedPlot& chart, Tracer& t, Prng& prng,
                 int epochs, int every, double rate, double penalty) {
  std::vector<Rating> known;
  std::vector<Cell> gaps;
  for (int u = 0; u < ratings.rows(); u++) {
    for (int i = 0; i < ratings.cols(); i++) {
      if (ratings.value(u, i) != 0) {
        known.push_back({u, i, ratings.real_value(u, i)});
      } else {
        gaps.push_back({u, i});
      }
    }
  }
  for (const Cell& g : gaps) ratings.mark(g.user, g.item, "frontier");
  chart.add("mean squared error", 0, mean_squared_error(users, items, known));
  std::vector<int> order;
  for (int k = 0; k < static_cast<int>(known.size()); k++) order.push_back(k);
  for (int epoch = 1; epoch <= epochs; epoch++) {
    if (epoch > 1) t.pause();
    prng.shuffle(order);
    for (int k : order) {
      const Rating& r = known[static_cast<std::size_t>(k)];
      const double rating = ratings.get_real(r.user, r.item);
      sgd_step(users, items, r.user, r.item, rating, rate, penalty);
    }
    t.resume();
    const double error = mean_squared_error(users, items, known);
    chart.add("mean squared error", epoch, error);
    if (epoch > 1 && epoch % every != 0 && epoch != epochs) continue;
    if (epoch > 1) {
      for (int u = 0; u < users.rows(); u++) {  // the tables were not shown changing while recording was paused
        for (int f = 0; f < users.cols(); f++) users.set_real(u, f, users.real_value(u, f));
      }
      for (int i = 0; i < items.rows(); i++) {
        for (int f = 0; f < items.cols(); f++) items.set_real(i, f, items.real_value(i, f));
      }
    }
    t.set("epoch", epoch);
    t.set("mean squared error", error);
    fill_gaps(ratings, users, items, gaps);
    if (epoch == 1 && epochs > 1) {
      t.note("Skipping ahead: the tables are shown again every " + std::to_string(every) + " epochs");
    }
  }
  return mean_squared_error(users, items, known);
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Predicted");
  const Json& names = input["users"];
  const Json& titles = input["items"];
  const int k = static_cast<int>(input["factors"].as_int());
  TracedGrid ratings =
      t.grid("ratings", Json(Json::Object{{"values", input["ratings"]}, {"row_labels", names}, {"col_labels", titles}}));
  std::vector<std::string> factor_labels;
  for (int f = 0; f < k; f++) factor_labels.push_back("f" + std::to_string(f + 1));
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  // Small random starting vectors, users first, then items.
  Json::Array user_start;
  Json::Array item_start;
  const std::size_t rows = names.size() + titles.size();
  for (std::size_t r = 0; r < rows; r++) {
    std::vector<double> row;
    for (int f = 0; f < k; f++) {
      const double value = 0.1 + 0.4 * prng.next_double();
      row.push_back(value);
    }
    if (r < names.size()) {
      user_start.emplace_back(row);
    } else {
      item_start.emplace_back(row);
    }
  }
  TracedGrid users = t.grid("users", Json(Json::Object{{"values", Json(user_start)}, {"row_labels", names},
                                                       {"col_labels", Json(factor_labels)}}));
  TracedGrid items = t.grid("items", Json(Json::Object{{"values", Json(item_start)}, {"row_labels", titles},
                                                       {"col_labels", Json(factor_labels)}}));
  TracedPlot chart = t.plot("training", {"mean squared error"}, "epoch", "mean squared error");
  factorize(ratings, users, items, chart, t, prng, static_cast<int>(input["epochs"].as_int()),
            static_cast<int>(input["every"].as_int()), input["rate"].as_double(), input["penalty"].as_double());
}

ALGOVIZ_TOPIC("machine-learning/matrix-factorization", run)

}  // namespace
