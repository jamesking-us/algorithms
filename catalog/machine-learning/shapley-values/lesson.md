## The idea

A model has made a prediction from several features, and you want to say how much each
feature contributed. **Shapley values** answer with a rule taken from the theory of
cooperative games: how to share a payout fairly among players who earned it together.

The setting needs two things besides the model. One is the input being explained, the
**value here** of each feature. The other is a **baseline**, an ordinary input to compare
against. A feature is "absent" when the model is given its baseline value and "present"
when it is given its real one. A **coalition** is a set of present features, and the
model's output can be computed for every coalition, from none present (the baseline
output) to all present (the prediction).

Now add the features to the baseline one at a time, in some order, and credit each with
the change in the model's output at the moment it joins. That change is its **marginal
contribution**. It can depend on which features joined before, so do this for every
possible order and average. The average is the feature's Shapley value.

On screen the **features** table holds the input, the baseline and, at the end, the
values. The **coalitions** table lists the model's output for every coalition. Each row
of the **orderings** table is one order: the coalitions it passes through light up, and
the row fills with the credit each feature receives. The **running average** chart shows
each feature's average credit settling as orderings are added.

**What is real and what is a stand-in.** The computation is the exact definition, with
nothing approximated except in the last input, which says so. The model is a stand-in: a
short formula, a sum of products of the inputs, in place of a trained model. The feature
names are decoration. Standing in for "absent" by one baseline value is a choice, and
the simplest of several in use.

## Why it works

Whatever the order, the credits handed out along it start at the baseline output and end
at the prediction, so they always add up to the difference between the two. Averaging
over orders keeps that sum. This is **efficiency**: nothing is left over and nothing is
counted twice.

Averaging over all orders also treats the features alike. Two features that add the same
amount to every coalition get the same value (**symmetry**), and a feature that never
changes the output gets zero. The Shapley values are the only way of sharing that has
these properties and is also additive over models: the values for a sum of two models are
the sums of the values.

**An additive model: each feature's credit is its own term.** The model is 10 + 3·rooms
− 0.5·age + 4·garden. Every ordering gives the same credits, 6, 2 and 4: each is the
feature's weight times its distance from the baseline, 3 × (4 − 2) for rooms. The running
averages are flat lines. With no interaction, order does not matter and there is nothing
to average.

**An interaction: two features split the joint term.** The garden term is now
2·rooms·garden. Garden is worth 4 if it joins while rooms is still at its baseline of 2,
and 8 if rooms is already at 4. Rooms is worth 6 before garden and 10 after. Averaged
over the six orderings, rooms gets 8 and garden 6. The extra 4 that exists only when both
are present has been split evenly between them.

**Two interchangeable features: equal credit.** The model adds 6 if the house is big or
roomy, and no more if it is both. Whichever of the two joins first is credited with 6
and the other with 0, so each ends with 3. The table marks the pair.

**Eight sampled orderings against the exact values.** With four features there are 24
orderings; here only eight are drawn at random. The estimate for a is 5 where the exact
value is 4. Yet the estimates still add up to 13, the prediction minus the baseline
output, exactly, because every single ordering does. A correct total says nothing about
whether the split is right.

## Cost

| Measure | Cost |
|---|---|
| The model's output for every coalition of n features | 2ⁿ model evaluations |
| Averaging over every ordering | n! orderings, n steps each |
| The equivalent sum over coalitions | O(n · 2ⁿ) |
| Sampling m orderings | m · n model evaluations |

Thirty features already mean a billion coalitions. Exact values are computed in practice
only for models with special structure, such as decision trees and linear models;
everything else is sampled.

## Pitfalls

- **The values explain the model, not the world.** If big and roomy always go together
  in the data but the model happens to read only one of them, that one gets all the
  credit and the other gets none. Equal credit, as in the third input, comes from the
  model treating the two alike.
- **The baseline is part of the answer.** In the first input rooms is credited with 6
  because the baseline has 2 rooms. Against a baseline with 4 rooms it would get 0.
  "Rooms contributed 6" is always short for "compared with this baseline".
- **Absent features can make impossible inputs.** Replacing some features by baseline
  values and keeping the rest can produce a combination that never occurs, such as a
  large house with one room, and the model's output there may mean little. This is the
  main objection to the method when features depend on one another.
- **A value is not the effect of changing the feature.** It is an average over
  coalitions, most of which are not the input you have. In the second input garden's
  value is 6, but removing the garden from this house changes the prediction by 8.
- **Sampling error hides behind the exact total.** See the fourth input.
- **A stand-in model.** Four features and a formula. Real explanations involve hundreds
  of features, a sampled estimate, and a background data set in place of one baseline.

## In practice

Lloyd Shapley introduced the value in 1953 as a solution concept for cooperative games.
Its use for explaining predictions was developed by Štrumbelj and Kononenko (2010), who
proposed sampling orderings as the fourth input does, and by Lundberg and Lee (2017),
who gathered several attribution methods under the name SHAP; later work gave fast
algorithms for particular model families, notably an exact polynomial-time method for
tree ensembles. Shapley values are now a routine way to report feature attributions for
tabular models, in credit scoring and medicine among other places, and the same
averaging is used to value individual training examples. The cautions above are the
subject of an active literature, not settled matters.
