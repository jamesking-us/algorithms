## The idea

Many classifiers do not answer yes or no. They give a **score**, and a **threshold** turns it into
an answer: at or above the threshold, "positive". Where to put the threshold depends on what a
mistake costs, so it is useful to judge the scores before choosing one: do they put the
positives above the negatives?

Lower the threshold from the highest score to the lowest. Each step lets more examples in. A
positive let in is a **true positive**; a negative let in is a **false positive**. Two rates
describe where you are:

- the **true positive rate** (also called recall): the share of all positives let in so far;
- the **false positive rate**: the share of all negatives let in so far.

The **ROC curve** plots one against the other, from (0, 0), where nothing is let in, to (1, 1),
where everything is. A perfect score lets all the positives in before any negative and climbs
straight up the left edge. A score that knows nothing lets the two classes in at the same rate
and follows the diagonal. The **area under the curve** (AUC) sums the curve up in one number.

On screen the **scores** bars hold every example sorted from the highest score to the lowest,
labelled + or −. The threshold pointer moves down them; each example let in turns green for a
true positive and red for a false one. The **ROC curve** plane draws the curve one step at a
time, with the diagonal for comparison, and shades the area at the end. The
**precision-recall** chart plots precision (the share of the examples let in that are positive)
against recall, with a dashed line at the share of positives in the data.

**What is real and what is a stand-in.** The threshold sweep, both curves and both computations
of the area are exactly what is used in practice. The scores are a stand-in for a classifier:
numbers drawn around one mean for positives and another for negatives, rounded to whole numbers.

## Why it works

The area has a second meaning, and the topic computes it both ways. Pick one positive and one
negative at random. The AUC is the probability that the positive has the higher score, a tie
counting one half. The trapezoid rule on the curve and the count over all positive-negative
pairs give the same number. Each step up the curve is one positive passing the threshold, at a
false positive rate equal to the share of negatives scoring above it; the strip of area to the
right of that step is the share of negatives it beats.

That second meaning is why the AUC needs no threshold: it depends only on the order of the
scores. Any increasing transformation of the scores leaves it unchanged.

**Scores that mostly separate the classes: AUC 0.875.** Ten positives and ten negatives. The top
five scores are all positive, so the curve climbs straight up to a true positive rate of 0.5.
Then the classes mix, and the curve moves up and right in turns. Of the 100 positive-negative
pairs, 87.5 are in the right order: both computations give 0.875.

**Scores rounded to tens: ties make diagonal steps worth half.** The same examples with scores
rounded to multiples of 10. Eight examples, six positives and two negatives, now share the
score 60; they pass the threshold together, and the curve crosses that stretch on a diagonal. A tie between a
positive and a negative is worth half a pair, and the area drops to 0.86. Coarse scores lose
information that the ranking needed.

**Scores that do not separate the classes: the curve follows the diagonal.** Positives and
negatives come from the same distribution. The curve wanders around the diagonal and the area
is 0.4: on these twenty examples the scores happen to order the pairs slightly worse than chance.
An AUC below one half is not a useful classifier reversed; it is noise.

**Four positives among 44: a fine ROC curve, poor precision.** Four positives and forty
negatives, with the positives scoring well. All four are let in when only 3 negatives have been,
a false positive rate of 0.075, and the AUC is 0.9625. But at that threshold 3 of the 7 examples
let in are false alarms, a precision of 0.57, and any lower threshold adds only false positives:
precision falls towards 4/44 = 0.09. The ROC curve measures each class against itself and hides
how many negatives there are; precision does not.

## Cost

| Measure | Cost |
|---|---|
| Sorting n examples by score | O(n log n) |
| The sweep, both curves and the trapezoid area | O(n) after sorting |
| AUC by counting every pair | O(p · q) for p positives and q negatives |
| AUC from ranks (the Mann-Whitney statistic) | O(n log n) |

The pair count is done here only as a check; in practice the area is taken from the sorted
ranks.

## Pitfalls

- **Imbalance makes the ROC curve look better than the classifier will feel.** See the fourth
  input. When positives are rare, report precision and recall, or the precision-recall curve.
- **The AUC is about ranking, not about the scores' values.** A model with AUC 0.95 can give
  probabilities that are far from true frequencies; the topic on calibration measures that.
- **One number hides where the curve is good.** Two curves with the same area can cross: one
  better at low false positive rates, the other at high ones. Only the part of the curve where
  you will set the threshold matters.
- **Ties must be handled.** Sorting tied scores in some order, instead of moving them together,
  draws a staircase that depends on that order. Moving them together, as here, draws the
  diagonal and gives the half credit the pair count gives.
- **Small samples are noisy.** The third input's 0.4 comes from twenty examples; the area of an
  uninformative score on a large sample would be close to 0.5.
- **A stand-in classifier.** The scores are random numbers with different means. A real
  evaluation sweeps a held-out set scored by a trained model.

## In practice

ROC analysis comes from signal detection theory in radar and psychophysics in the 1940s and
1950s, where the receiver operating characteristic described a detector's trade-off between hits
and false alarms. Hanley and McNeil (1982) established the AUC's reading as a probability of
correct ranking in medical diagnosis, where it is still standard, and Fawcett (2006) gave the
reference introduction for machine learning. Davis and Goadrich (2006) showed the relation
between ROC and precision-recall curves and why the latter is preferred for rare positives. Every
statistics and machine-learning library computes both. The topics on logistic regression and on
calibration show where such scores come from and how well they match probabilities; the topic on
conformal prediction turns scores into sets with a guaranteed error rate.
