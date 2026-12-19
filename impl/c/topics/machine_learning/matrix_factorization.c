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
#include "algoviz/topic.h"

typedef struct {
  int user;
  int item;
  double value;
} Rating;
typedef AV_VEC(Rating) Ratings;

typedef struct {
  int user;
  int item;
} Cell;
typedef AV_VEC(Cell) Cells;

// p_u . q_i, untraced.
static double predict(const AvGrid *users, const AvGrid *items, int u, int i) {
  double total = 0.0;
  for (int f = 0; f < av_grid_cols(users); f++) total += av_grid_real_value(users, u, f) * av_grid_real_value(items, i, f);
  return total;
}

// One update from one known rating; returns the error before it.
static double sgd_step(AvGrid *users, AvGrid *items, int u, int i, double rating, double rate, double penalty) {
  const double error = rating - predict(users, items, u, i);
  for (int f = 0; f < av_grid_cols(users); f++) {
    const double p = av_grid_real_value(users, u, f);
    const double q = av_grid_real_value(items, i, f);
    av_grid_set_real(users, u, f, p + rate * (error * q - penalty * p));
    av_grid_set_real(items, i, f, q + rate * (error * p - penalty * q));
  }
  return error;
}

static double mean_squared_error(const AvGrid *users, const AvGrid *items, const Ratings *known) {
  double total = 0.0;
  for (int k = 0; k < known->len; k++) {
    const Rating r = known->items[k];
    const double e = r.value - predict(users, items, r.user, r.item);
    total += e * e;
  }
  return total / (double)known->len;
}

// Write the prediction into every cell that had no rating.
static void fill_gaps(AvGrid *ratings, const AvGrid *users, const AvGrid *items, const Cells *gaps) {
  for (int k = 0; k < gaps->len; k++) {
    const Cell g = gaps->items[k];
    av_grid_set_real(ratings, g.user, g.item, predict(users, items, g.user, g.item));
  }
}

// Train on the known ratings for a number of epochs.
//
// The first epoch is shown in full; after that the error is plotted every epoch, and the tables are brought
// up to date every `every` epochs and at the end.
static double factorize(AvGrid *ratings, AvGrid *users, AvGrid *items, AvPlot *chart, AvTracer *t, AvPrng *prng,
                        int epochs, int every, double rate, double penalty) {
  Ratings known = {0};
  Cells gaps = {0};
  for (int u = 0; u < av_grid_rows(ratings); u++) {
    for (int i = 0; i < av_grid_cols(ratings); i++) {
      if (av_grid_value(ratings, u, i) != 0) {
        av_push(&known, (Rating){u, i, av_grid_real_value(ratings, u, i)});
      } else {
        av_push(&gaps, (Cell){u, i});
      }
    }
  }
  for (int k = 0; k < gaps.len; k++) av_grid_mark(ratings, gaps.items[k].user, gaps.items[k].item, "frontier");
  av_plot_add(chart, "mean squared error", 0, mean_squared_error(users, items, &known));
  int *order = AV_NEW(int, known.len);
  for (int k = 0; k < known.len; k++) order[k] = k;
  for (int epoch = 1; epoch <= epochs; epoch++) {
    if (epoch > 1) av_pause(t);
    av_prng_shuffle(prng, order, known.len);
    for (int k = 0; k < known.len; k++) {
      const Rating r = known.items[order[k]];
      const double rating = av_grid_get_real(ratings, r.user, r.item);
      sgd_step(users, items, r.user, r.item, rating, rate, penalty);
    }
    av_resume(t);
    const double error = mean_squared_error(users, items, &known);
    av_plot_add(chart, "mean squared error", epoch, error);
    if (epoch > 1 && epoch % every != 0 && epoch != epochs) continue;
    if (epoch > 1) {
      for (int u = 0; u < av_grid_rows(users); u++) {  // the tables were not shown changing while recording was paused
        for (int f = 0; f < av_grid_cols(users); f++) av_grid_set_real(users, u, f, av_grid_real_value(users, u, f));
      }
      for (int i = 0; i < av_grid_rows(items); i++) {
        for (int f = 0; f < av_grid_cols(items); f++) av_grid_set_real(items, i, f, av_grid_real_value(items, i, f));
      }
    }
    av_set(t, "epoch", av_int(epoch));
    av_set(t, "mean squared error", av_real(error));
    fill_gaps(ratings, users, items, &gaps);
    if (epoch == 1 && epochs > 1) {
      av_notef(t, "Skipping ahead: the tables are shown again every %d epochs", every);
    }
  }
  return mean_squared_error(users, items, &known);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Predicted");
  const AvJson *names = av_get(input, "users");
  const AvJson *titles = av_get(input, "items");
  const int k = (int)av_get_int(input, "factors");
  AvJson *spec = av_json_object();
  av_json_put(spec, "values", av_json(av_get(input, "ratings")));
  av_json_put(spec, "row_labels", av_json(names));
  av_json_put(spec, "col_labels", av_json(titles));
  AvGrid *ratings = av_grid(t, "ratings", spec);
  const char **factor_labels = AV_NEW(const char *, k);
  for (int f = 0; f < k; f++) factor_labels[f] = av_format("f%d", f + 1);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  // Small random starting vectors, users first, then items.
  AvJson *user_start = av_json_array();
  AvJson *item_start = av_json_array();
  const int rows = av_len(names) + av_len(titles);
  for (int r = 0; r < rows; r++) {
    double *row = AV_NEW(double, k);
    for (int f = 0; f < k; f++) {
      const double value = 0.1 + 0.4 * av_prng_next_double(&prng);
      row[f] = value;
    }
    if (r < av_len(names)) {
      av_json_push(user_start, av_real_list(row, k));
    } else {
      av_json_push(item_start, av_real_list(row, k));
    }
  }
  AvJson *user_spec = av_json_object();
  av_json_put(user_spec, "values", av_json(user_start));
  av_json_put(user_spec, "row_labels", av_json(names));
  av_json_put(user_spec, "col_labels", av_str_list(factor_labels, k));
  AvGrid *users = av_grid(t, "users", user_spec);
  AvJson *item_spec = av_json_object();
  av_json_put(item_spec, "values", av_json(item_start));
  av_json_put(item_spec, "row_labels", av_json(titles));
  av_json_put(item_spec, "col_labels", av_str_list(factor_labels, k));
  AvGrid *items = av_grid(t, "items", item_spec);
  AvPlot *chart = av_plot(t, "training", ((const char *[]){"mean squared error"}), 1, "epoch", "mean squared error");
  factorize(ratings, users, items, chart, t, &prng, (int)av_get_int(input, "epochs"), (int)av_get_int(input, "every"),
            av_get_real(input, "rate"), av_get_real(input, "penalty"));
}

ALGOVIZ_TOPIC("machine-learning/matrix-factorization", run);
