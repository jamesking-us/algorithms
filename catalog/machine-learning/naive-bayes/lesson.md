## The idea

**Naive Bayes** classifies an example by asking, for each class, how likely an example
with these feature values would be if it belonged to that class. Training is nothing but
counting:

- how many training examples each class has, and
- for every feature value, how often it occurred together with each class.

To classify, each class gets a score: the share of examples that are of the class (the
**prior**), multiplied by, for each feature, the share of that class's examples that had the
query's value (a **likelihood**). The class with the highest score is the answer.

Two refinements make this usable. **Laplace smoothing** adds a small constant α to every
count, so a likelihood is (count + α) / (class total + α · number of values the feature can
take) and is never zero. And the score is kept as a sum of **logarithms** rather than a
product, because a product of many small fractions soon rounds to zero.

On screen the table `counts` has a column per class. The row "all" holds the class totals,
and each further row belongs to one value of one feature. Every training example is
announced in a note and adds one to its class's column, in "all" and in the row of each of
its values. For a query, each class reads "all" for its prior and then one cell per feature;
Variables shows each `likelihood` and the running `log score` for the class. At the end
P(class) is the scores turned back into probabilities that sum to one, `answer` names the
winner and its total in the "all" row is marked.

## Why it works

**Bayes' rule** says P(class | features) is proportional to P(class) · P(features | class).
The second factor is the problem: with d features there are far too many combinations to
count each one. The **naive** assumption is that, within a class, the features are
independent, so that P(features | class) is the product of one factor per feature. Each
factor needs only a column of the table. The constant of proportionality is the same for
every class, so it does not affect which score is largest; dividing by the sum of the
scores recovers it when a probability is wanted.

In **Fourteen days of weather: play or not?** there are 9 "yes" days and 5 "no" days. For a
sunny, cool, humid, windy day "yes" starts ahead on its prior, but sunny, humid and windy
were each more common among the "no" days than among the "yes" days, and "no" finishes on a
log score of −4.01 against −4.95: P(no) = 0.72. The
second query starts with a dull day. No dull day was ever a "no", and "yes" wins with 0.96;
it is smoothing that keeps "no" at 0.04 rather than exactly nothing.

The mail inputs show why that matters. Both classify a message with the subject "offer"
from a known sender with a plain body. No ham in the training data had "offer" as its
subject. In **No smoothing: one zero rules a class out** that single 0 out of 6 multiplies
ham's score by zero; the logarithm of zero does not exist, the variable reads "ruled out by
a zero", and spam wins with probability 1, although the known sender (5 of 6 ham, 1 of 5
spam) and the plain body (4 of 6 against 1 of 5) both point the other way. In **The same
mail with smoothing: the answer flips** the count of 0 becomes (0 + 1) / (6 + 3) = 1/9, a
strong vote against ham but no longer a veto, and ham wins with 0.55. Smoothing with α = 1
amounts to pretending every value was seen once more with every class than it really was.

**The evidence says flu, the prior says cold** separates the two halves of the score. Fever
is far more typical of flu (a likelihood of 4/5 against 4/11) and a cough says little either
way, so the likelihoods alone favour flu by about two to one. But 9 of the 12 patients had a
cold, a prior of three to one, and the answer is cold with 0.59. A rare class needs strong
evidence.

## Cost

| Measure | Cost |
|---|---|
| Training | O(n · d): one pass, d + 1 increments per example |
| One query | O(c · d): one table cell per class and feature |
| Memory | one count per class and feature value, plus one per class |

n is the number of examples, d the number of features and c the number of classes. A new
example can be added at any time by incrementing its cells; nothing has to be retrained.

## Pitfalls

- **Zeros.** Without smoothing, one value never seen with a class overrides all other
  evidence. Always smooth; α = 1 is the usual default and matters less as data grows.
- **Underflow.** Multiplying hundreds of probabilities gives 0.0 in floating point. Add
  logarithms instead and compare the sums.
- **The features are rarely independent.** Two features that say the same thing are counted
  as two separate pieces of evidence. The winning class is often still right, but the
  probabilities are pushed towards 0 and 1 and should not be read as calibrated.
- **The prior comes from the training set.** If classes occur at different rates where the
  model is used, the prior is wrong and should be set by hand.
- **A class with no examples** has no prior and no likelihoods. This implementation leaves
  it out of the comparison.
- **Numbers are not categories.** A measured feature has to be put into ranges first, or
  modelled by a distribution (Gaussian naive Bayes uses a mean and variance per class).

## In practice

Naive Bayes is the standard first attempt at text classification: the features are the
words, the counts are word frequencies per class, and training is a single pass over the
documents. Early spam filters were exactly this and learned from each message the user
marked. It needs little data, trains and answers in microseconds, copes with thousands of
features and can be updated one example at a time, so it remains a common baseline and a
sensible choice on small devices and in streams. When the probabilities themselves are
needed, or the features are strongly correlated, logistic regression usually does better
on the same counts.
