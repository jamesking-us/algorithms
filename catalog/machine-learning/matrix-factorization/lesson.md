## The idea

A recommender has a table of ratings with most cells empty: each user has rated only a few
items. **Matrix factorization** fills the gaps by assuming that a few hidden *factors*
explain the ratings. Every user u gets a short vector p_u (how much they like each factor),
and every item i a vector q_i (how much of each factor it has). The predicted rating is their
dot product:

    r̂(u, i) = p_u · q_i

The vectors are learned from the known ratings only, by **stochastic gradient descent**
(SGD). Each epoch visits the known ratings in a random order. For each one it computes the
error e = r − p_u · q_i and nudges both vectors to reduce it, with a small **penalty** pulling
them towards 0:

    p_u ← p_u + rate · (e · q_i − penalty · p_u)
    q_i ← q_i + rate · (e · p_u − penalty · q_i)

Once trained, any gap is filled by the same dot product.

On screen the ratings table shows the known ratings, with the gaps marked **Predicted**. The
users and items tables hold the factor vectors, which start as small random numbers. The
first epoch is shown update by update, so every known rating moves one user row and one item
row. After that the epochs run quietly, and the tables and predictions are shown again every
20 epochs. The chart plots the mean squared error over the known ratings after every epoch.

## Why it works

SGD minimises the sum of squared errors on the known ratings plus penalty times the squared
lengths of all the vectors. The update above is a step down the gradient of that sum for one
rating. Because users with similar tastes rate the same items alike, the cheapest way to fit
the known ratings with only k numbers per user is to give similar users similar vectors. A
gap then inherits the ratings of users like this one, on items like this one.

All three inputs use the same table: five users and five films, 17 ratings known and 8
missing. Ann, Bob and Eve like the action films (Alien, Heat, Rocky); Cat and Dan like Emma
and Notes.

**Two tastes, two factors: the gaps fill in sensibly.** With k = 2 the error falls from
10.4 to 0.035 in 60 epochs. The first item factor comes out as an "action" axis: Alien 2.14,
Heat 1.62 and Rocky 1.65, but Emma −0.52 and Notes −0.22. The predictions follow the tastes:
Ann is predicted to give Rocky 4.7 and Bob Heat 3.7, while Bob's Emma is 0.6 and Dan's Alien
0.7. Predictions can fall outside the 1–5 scale; a real system would clip them. The curve
ends with small wiggles: with a random order the error does not fall every epoch.

**One factor is not enough for two tastes.** With k = 1 every user and every item vector
comes out as a single positive number, so a prediction is just "how generous the user is" times "how
popular the item is". The model cannot say that Cat likes Emma but not Alien. The error stops
at 2.14, and the gaps come out flat: Bob's Emma is 3.0 and Dan's Notes 1.3, both against
their tastes.

**A heavy penalty: the factors shrink and the fit loosens.** With k = 2 but penalty 0.8
instead of 0.02, the vectors are pulled hard towards 0 and the error settles at 1.04. Strong
predictions are softened (Ann's Rocky 3.2 instead of 4.7) and the most confident low ones
move up (Bob's Emma 1.4, Dan's Alien 1.4). The penalty trades fit for caution: with this
little data, too much of it smooths away the tastes the model is meant to find.

## Cost

| Step | Cost |
|---|---|
| One SGD update | O(k) |
| One epoch over r known ratings | O(r k) |
| Training | O(epochs · r · k) |
| Predicting one rating | O(k) |
| Memory | O((users + items) · k) |

The cost depends on the number of known ratings, not on the size of the full table, which
is what makes the method work on millions of users and items: the full table is never formed.

## Pitfalls

- **Overfitting.** With large k and little penalty the vectors reproduce the known ratings
  exactly and predict the gaps badly. Choose k, the penalty and the number of epochs on
  ratings held out from training.
- **Learning rate.** Too large and the updates overshoot and diverge; too small and training
  takes many epochs.
- **Biases.** Some users rate everything high and some items are liked by all. Real systems
  add a global mean plus a user bias and an item bias to the dot product, so the factors only
  explain what is left.
- **Cold start.** A new user or item has no ratings, so its vector is never trained. It needs
  other information, such as content features or a popularity default.
- **Missing is not random.** People rate what they chose to watch; the gaps are not a random
  sample, which biases what the model learns.

## In practice

Matrix factorization came to prominence in the Netflix Prize (2006–2009): Simon Funk's
SGD-trained "SVD" in 2006 and the winning team's models, described by Koren, Bell and
Volinsky in 2009, were built on it. Alternating least squares (ALS), which solves for all user
vectors and then all item vectors exactly in turn, parallelises well and is used in Spark
MLlib, including for implicit feedback such as clicks and plays. Libraries such as Surprise
and implicit provide these models, and the same idea, learned vectors whose dot product
scores a pair, underlies the embedding models of modern recommenders.
