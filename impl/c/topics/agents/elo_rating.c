// Elo ratings from pairwise comparisons: every model starts with the same rating. Before a comparison
// the ratings give an expected score for each side, from a logistic curve of the rating difference; after
// it, each rating moves by K times (actual score minus expected score). A surprising win moves the ratings
// a lot, an expected one hardly at all.
#include "algoviz/topic.h"

static const double START = 1500.0;  // everyone's first rating
static const double LN10 = 2.302585092994046;
enum { RATING = 0, WINS = 1, LOSSES = 2 };  // the columns of the table

typedef struct {
  int winner;
  int loser;
} Game;

typedef AV_VEC(Game) Games;

// The chance the ratings give to the first side: 1 / (1 + 10^((opponent - rating) / 400)).
static double expected_score(double rating, double opponent) {
  return 1.0 / (1.0 + av_exp((opponent - rating) / 400.0 * LN10));
}

// A stand-in for a judge comparing two answers: pick two models at random and let the first win
// with the chance its hidden strength gives it. Return {winner, loser} pairs.
static Games drawn_games(const int *strengths, int models, int count, AvPrng *prng) {
  Games games = {0};
  for (int game = 0; game < count; game++) {
    const int first = av_prng_next_int(prng, models);
    int second = av_prng_next_int(prng, models - 1);
    if (second >= first) second++;
    const double chance = expected_score((double)strengths[first], (double)strengths[second]);
    if (av_prng_next_double(prng) < chance) {
      av_push(&games, (Game){first, second});
    } else {
      av_push(&games, (Game){second, first});
    }
  }
  return games;
}

// Update the ratings after each {winner, loser} game in turn and return the final ratings.
static double *rate(const char *const *names, int models, const Games *games, double k, AvGrid *table, AvPlot *chart,
                    AvTracer *t) {
  double *ratings = AV_NEW(double, models);
  for (int model = 0; model < models; model++) ratings[model] = START;
  for (int model = 0; model < models; model++) {
    av_grid_set_real(table, model, RATING, START);
    av_grid_set(table, model, WINS, 0);
    av_grid_set(table, model, LOSSES, 0);
    av_plot_add(chart, names[model], 0, START);
  }
  double biggest = 0.0;  // the largest single change so far
  for (int game = 0; game < games->len; game++) {
    const int winner = games->items[game].winner;
    const int loser = games->items[game].loser;
    const char *winner_name = names[winner];
    const char *loser_name = names[loser];
    av_set(t, "game", av_str(av_format("%d: %s beats %s", game + 1, winner_name, loser_name)));
    const double winner_rating = av_grid_get_real(table, winner, RATING);
    const double loser_rating = av_grid_get_real(table, loser, RATING);
    const double expected = expected_score(winner_rating, loser_rating);
    const double change = k * (1.0 - expected);  // the loser's change is k * (0 - (1 - expected)): the same size
    if (expected < 0.4 && change > biggest) {
      biggest = change;
      av_notef(t, "Upset: the ratings gave %s a %d%% chance against %s, so %d points change hands", winner_name,
               (int)(expected * 100.0 + 0.5), loser_name, (int)(change + 0.5));
    }
    ratings[winner] = winner_rating + change;
    ratings[loser] = loser_rating - change;
    av_grid_set_real(table, winner, RATING, ratings[winner]);
    av_grid_set(table, winner, WINS, av_grid_value(table, winner, WINS) + 1);
    av_grid_set_real(table, loser, RATING, ratings[loser]);
    av_grid_set(table, loser, LOSSES, av_grid_value(table, loser, LOSSES) + 1);
    av_plot_add(chart, winner_name, game + 1, ratings[winner]);
    av_plot_add(chart, loser_name, game + 1, ratings[loser]);
  }
  for (int model = 0; model < models; model++) {
    // Carry every line to the right edge.
    av_plot_add(chart, names[model], (double)games->len, ratings[model]);
  }
  return ratings;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Leader");
  const AvJson *model_list = av_get(input, "models");
  const int models = av_len(model_list);
  const char **names = av_as_strs(model_list);
  Games games = {0};
  if (av_has(input, "games")) {
    const AvJson *list = av_get(input, "games");
    for (int g = 0; g < av_len(list); g++) {
      av_push(&games, (Game){(int)av_at_int(av_at(list, g), 0), (int)av_at_int(av_at(list, g), 1)});
    }
  } else {
    AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
    games = drawn_games(av_as_ints(av_get(input, "strengths")), av_len(av_get(input, "strengths")),
                        (int)av_get_int(input, "rounds"), &prng);
  }
  static const char *const columns[] = {"rating", "wins", "losses"};
  AvGrid *table = av_table(t, "ratings", names, models, columns, 3);
  AvPlot *chart = av_plot(t, "rating after each game", names, models, "game", "rating");
  const int k = (int)av_get_int(input, "k");
  av_set(t, "K", av_int(k));
  const double *ratings = rate(names, models, &games, (double)k, table, chart, t);
  int best = 0;
  for (int model = 1; model < models; model++) {
    if (ratings[model] > ratings[best]) best = model;
  }
  av_grid_mark(table, best, RATING, "done");
  av_notef(t, "After %d games %s leads with a rating of %d", games.len, names[best], (int)(ratings[best] + 0.5));
}

ALGOVIZ_TOPIC("agents/elo-rating", run);
