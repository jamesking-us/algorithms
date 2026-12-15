## The idea

A **benchmark** with a fixed answer key gives every model a score on its own. Some things have
no answer key: which of two summaries reads better, which of two patches a reviewer would
rather merge. What can be collected is pairwise comparisons, "A's output beat B's", from human
voters or from a **best-of-N** run in which several models attempt the same task and one
result is kept. The Elo system, borrowed from chess, turns a stream of such results into one
number per model.

Every model starts at 1500. Before a comparison, the two ratings give an expected score for
each side: with a gap of d points in its favour, a model is expected to win with probability
1 / (1 + 10^(−d/400)). Equal ratings mean 50%; a 400-point lead means about 91%. After the
comparison the winner gains K × (1 − its expected score) and the loser gives up the same
amount. An expected win moves the ratings a little. An upset moves them a lot.

The `ratings` table holds each model's rating, wins and losses, and the chart draws every
rating after each game. The update rule is the real mechanism. The games are not: in two of
the inputs `drawn_games` is a stand-in that gives each model a hidden strength and draws
winners at random according to it. No real model is compared here and the strengths are
invented.

## Why it works

The update is a correction in proportion to surprise. If a model wins more often than its
rating predicts, its average gain per game is positive and the rating climbs; once the
rating predicts its results, gains and losses cancel on average and it hovers. The points one
side gains are the points the other loses, so the sum of all ratings never changes.

- **steady**: four models whose hidden strengths are 1700, 1560, 1480 and 1300, 30 games,
  K = 16. The ratings spread out in the right order and end at about 1581, 1509, 1499 and
  1410: correct ranking, but far from the true gaps, because thirty games is very few.
- **large-k**: the same 30 games with K = 64. The ratings move four times as far per game
  and end further apart (1705 down to 1308), closer to the hidden strengths here, but the
  lines jump around: one upset late on moves a rating by about 50 points.
- **upset**: three models, K = 32, games given by hand. In the first eleven games A wins
  all eight that it plays, each win worth less than the one before. Then C beats A once, when
  the ratings gave C a 25% chance, and 24 points change hands in a single game.

## Cost

One comparison updates two numbers: O(1) time, and O(n) space for n models. The expensive
part is getting the comparisons. A rating settles only after many games per model, and a
human vote or a judged pair of outputs costs far more than the arithmetic.

## Pitfalls

- **K trades speed for noise.** A large K finds roughly the right level quickly and never
  stops wobbling. A small K is steady and slow. Some systems start with a large K and
  shrink it as a model plays more games.
- **Order matters.** The same set of results replayed in a different order gives different
  final ratings. Fitting all the results at once (the Bradley–Terry model) does not have this
  problem and is what careful leaderboards report.
- **Ratings are relative to the pool.** 1581 means nothing by itself. Only gaps mean
  something, and only among models that have been compared, directly or through others.
- **Who plays whom.** If a model only meets weak opponents, its rating rests on little
  evidence. Matchmaking that pairs close ratings learns the most per game.
- **A rating is not a measurement of quality.** It summarises preferences of these voters on
  these prompts. Change either and the order can change.

## In practice

Chess federations have used Elo's system since the 1960s, and online games use descendants
that also track how uncertain each rating is. Public leaderboards for language models collect
anonymous side-by-side votes and publish ratings on this scale, usually computed with a
batch fit and reported with confidence intervals. Inside a team, the same idea ranks prompt
or model variants when the only grader available is "which output is better".
