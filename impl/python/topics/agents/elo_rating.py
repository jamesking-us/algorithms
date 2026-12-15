"""Elo ratings from pairwise comparisons: every model starts with the same rating. Before a comparison
the ratings give an expected score for each side, from a logistic curve of the rating difference; after
it, each rating moves by K times (actual score minus expected score). A surprising win moves the ratings
a lot, an expected one hardly at all."""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer, fmath

START = 1500.0  # everyone's first rating
LN10 = 2.302585092994046
RATING, WINS, LOSSES = 0, 1, 2  # the columns of the table


def expected_score(rating: float, opponent: float) -> float:
    """The chance the ratings give to the first side: 1 / (1 + 10^((opponent - rating) / 400))."""
    return 1.0 / (1.0 + fmath.exp((opponent - rating) / 400.0 * LN10))


def drawn_games(strengths: list[int], count: int, prng: Prng) -> list[list[int]]:
    """A stand-in for a judge comparing two answers: pick two models at random and let the first win
    with the chance its hidden strength gives it. Return [winner, loser] pairs."""
    games = []
    for _ in range(count):
        first = prng.next_int(len(strengths))
        second = prng.next_int(len(strengths) - 1)
        if second >= first:
            second += 1
        chance = expected_score(float(strengths[first]), float(strengths[second]))
        if prng.next_double() < chance:
            games.append([first, second])
        else:
            games.append([second, first])
    return games


def rate(names: list[str], games: list[list[int]], k: float, table: TracedGrid, chart: TracedPlot,
         t: Tracer) -> list[float]:
    """Update the ratings after each [winner, loser] game in turn and return the final ratings."""
    ratings = [START] * len(names)
    for model in range(len(names)):
        table.set_real(model, RATING, START)
        table.set(model, WINS, 0)
        table.set(model, LOSSES, 0)
        chart.add(names[model], 0, START)
    biggest = 0.0  # the largest single change so far
    for game in range(len(games)):
        winner, loser = games[game]
        t.set("game", f"{game + 1}: {names[winner]} beats {names[loser]}")
        winner_rating = table.get_real(winner, RATING)
        loser_rating = table.get_real(loser, RATING)
        expected = expected_score(winner_rating, loser_rating)
        change = k * (1.0 - expected)  # the loser's change is k * (0 - (1 - expected)): the same size
        if expected < 0.4 and change > biggest:
            biggest = change
            t.note(f"Upset: the ratings gave {names[winner]} a {int(expected * 100.0 + 0.5)}% chance against "
                   f"{names[loser]}, so {int(change + 0.5)} points change hands")
        ratings[winner] = winner_rating + change
        ratings[loser] = loser_rating - change
        table.set_real(winner, RATING, ratings[winner])
        table.set(winner, WINS, table.value(winner, WINS) + 1)
        table.set_real(loser, RATING, ratings[loser])
        table.set(loser, LOSSES, table.value(loser, LOSSES) + 1)
        chart.add(names[winner], game + 1, ratings[winner])
        chart.add(names[loser], game + 1, ratings[loser])
    for model in range(len(names)):
        chart.add(names[model], len(games), ratings[model])  # carry every line to the right edge
    return ratings


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Leader")
    names = input["models"]
    if "games" in input:
        games = input["games"]
    else:
        games = drawn_games(input["strengths"], input["rounds"], Prng(input["seed"]))
    table = t.table("ratings", names, ["rating", "wins", "losses"])
    chart = t.plot("rating after each game", names, "game", "rating")
    t.set("K", input["k"])
    ratings = rate(names, games, float(input["k"]), table, chart, t)
    best = 0
    for model in range(1, len(names)):
        if ratings[model] > ratings[best]:
            best = model
    table.mark(best, RATING, "done")
    t.note(f"After {len(games)} games {names[best]} leads with a rating of {int(ratings[best] + 0.5)}")
