// Elo ratings from pairwise comparisons: every model starts with the same rating. Before a comparison
// the ratings give an expected score for each side, from a logistic curve of the rating difference; after
// it, each rating moves by K times (actual score minus expected score). A surprising win moves the ratings
// a lot, an expected one hardly at all.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double START = 1500.0;  // everyone's first rating
const double LN10 = 2.302585092994046;
const int RATING = 0, WINS = 1, LOSSES = 2;  // the columns of the table

// The chance the ratings give to the first side: 1 / (1 + 10^((opponent - rating) / 400)).
double expected_score(double rating, double opponent) {
  return 1.0 / (1.0 + fmath::exp((opponent - rating) / 400.0 * LN10));
}

// A stand-in for a judge comparing two answers: pick two models at random and let the first win
// with the chance its hidden strength gives it. Return {winner, loser} pairs.
std::vector<std::pair<int, int>> drawn_games(const std::vector<int>& strengths, int count, Prng& prng) {
  const int models = static_cast<int>(strengths.size());
  std::vector<std::pair<int, int>> games;
  for (int game = 0; game < count; game++) {
    const int first = prng.next_int(models);
    int second = prng.next_int(models - 1);
    if (second >= first) second++;
    const double chance = expected_score(static_cast<double>(strengths[static_cast<std::size_t>(first)]),
                                         static_cast<double>(strengths[static_cast<std::size_t>(second)]));
    if (prng.next_double() < chance) {
      games.push_back({first, second});
    } else {
      games.push_back({second, first});
    }
  }
  return games;
}

// Update the ratings after each {winner, loser} game in turn and return the final ratings.
std::vector<double> rate(const std::vector<std::string>& names, const std::vector<std::pair<int, int>>& games,
                         double k, TracedGrid& table, TracedPlot& chart, Tracer& t) {
  const int models = static_cast<int>(names.size());
  std::vector<double> ratings(names.size(), START);
  for (int model = 0; model < models; model++) {
    table.set_real(model, RATING, START);
    table.set(model, WINS, 0);
    table.set(model, LOSSES, 0);
    chart.add(names[static_cast<std::size_t>(model)], 0, START);
  }
  double biggest = 0.0;  // the largest single change so far
  for (int game = 0; game < static_cast<int>(games.size()); game++) {
    const int winner = games[static_cast<std::size_t>(game)].first;
    const int loser = games[static_cast<std::size_t>(game)].second;
    const std::string& winner_name = names[static_cast<std::size_t>(winner)];
    const std::string& loser_name = names[static_cast<std::size_t>(loser)];
    t.set("game", std::to_string(game + 1) + ": " + winner_name + " beats " + loser_name);
    const double winner_rating = table.get_real(winner, RATING);
    const double loser_rating = table.get_real(loser, RATING);
    const double expected = expected_score(winner_rating, loser_rating);
    const double change = k * (1.0 - expected);  // the loser's change is k * (0 - (1 - expected)): the same size
    if (expected < 0.4 && change > biggest) {
      biggest = change;
      t.note("Upset: the ratings gave " + winner_name + " a " + std::to_string(static_cast<int>(expected * 100.0 + 0.5)) +
             "% chance against " + loser_name + ", so " + std::to_string(static_cast<int>(change + 0.5)) +
             " points change hands");
    }
    ratings[static_cast<std::size_t>(winner)] = winner_rating + change;
    ratings[static_cast<std::size_t>(loser)] = loser_rating - change;
    table.set_real(winner, RATING, ratings[static_cast<std::size_t>(winner)]);
    table.set(winner, WINS, table.value(winner, WINS) + 1);
    table.set_real(loser, RATING, ratings[static_cast<std::size_t>(loser)]);
    table.set(loser, LOSSES, table.value(loser, LOSSES) + 1);
    chart.add(winner_name, game + 1, ratings[static_cast<std::size_t>(winner)]);
    chart.add(loser_name, game + 1, ratings[static_cast<std::size_t>(loser)]);
  }
  for (int model = 0; model < models; model++) {
    // Carry every line to the right edge.
    chart.add(names[static_cast<std::size_t>(model)], static_cast<double>(games.size()),
              ratings[static_cast<std::size_t>(model)]);
  }
  return ratings;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Leader");
  std::vector<std::string> names;
  for (const Json& name : input["models"].as_array()) names.push_back(name.as_string());
  std::vector<std::pair<int, int>> games;
  if (input.contains("games")) {
    for (const Json& game : input["games"].as_array()) {
      games.push_back({static_cast<int>(game[0].as_int()), static_cast<int>(game[1].as_int())});
    }
  } else {
    Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
    games = drawn_games(input["strengths"].as_int_vector(), static_cast<int>(input["rounds"].as_int()), prng);
  }
  TracedGrid table = t.table("ratings", names, {"rating", "wins", "losses"});
  TracedPlot chart = t.plot("rating after each game", names, "game", "rating");
  const int k = static_cast<int>(input["k"].as_int());
  t.set("K", k);
  const std::vector<double> ratings = rate(names, games, static_cast<double>(k), table, chart, t);
  int best = 0;
  for (int model = 1; model < static_cast<int>(names.size()); model++) {
    if (ratings[static_cast<std::size_t>(model)] > ratings[static_cast<std::size_t>(best)]) best = model;
  }
  table.mark(best, RATING, "done");
  t.note("After " + std::to_string(games.size()) + " games " + names[static_cast<std::size_t>(best)] +
         " leads with a rating of " + std::to_string(static_cast<int>(ratings[static_cast<std::size_t>(best)] + 0.5)));
}

ALGOVIZ_TOPIC("agents/elo-rating", run)

}  // namespace
