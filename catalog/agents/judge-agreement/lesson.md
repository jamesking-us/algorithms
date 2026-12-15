## The idea

Every eval needs a **grader**, the part that decides whether an output passes. Where the
answer can be checked by code, the grader is a test. Where it cannot (is this summary
faithful, is this reply polite and correct), teams use **LLM-as-judge**: a second model reads
the output and a rubric and returns pass or fail. That makes the judge a measuring instrument,
and an instrument has to be calibrated before its readings are believed. The calibration is
simple to state: have a person label a sample of items, have the judge label the same items,
and compare.

The `labels` table shows the two rows of verdicts, 1 for pass and 0 for fail; a judge cell is
green where it matches the human and grey where it does not. The algorithm reads the pairs
one by one into the `confusion matrix`: human pass and judge pass, human pass and judge fail,
and so on. Two numbers come out. **Raw agreement** is the share of items on the diagonal.
**Cohen's kappa** corrects it for luck: two labellers who pass most things will agree often
even if neither reads the item.

No model judges anything here. In two inputs both rows are written by hand. In the other two
the judge's row comes from `biased_judge`, a stand-in that copies the human label and flips
it with a set probability; the lenient one flips only fails into passes, a crude picture of
**sycophancy**, a judge inclined to approve whatever it is shown. The counting and the kappa
formula are the real mechanism.

## Why it works

If the human passes a share p of the items and the judge a share q, and their verdicts were
unrelated, they would both say pass on p·q of the items and both say fail on (1 − p)(1 − q).
The sum is the agreement expected by chance, p_e. Kappa is how much of the remaining room the
judge actually fills: (p_o − p_e) / (1 − p_e), where p_o is the raw agreement. It is 1 for
perfect agreement, 0 for a judge no better than chance, and negative for one that is worse.

- **calibrated**: 18 of 20 agree, one error each way. Chance would give 10. Kappa is 0.8.
- **nearly-all-pass**: the human passes 18 items and the judge 19. They agree on 17, which
  is 85%, but chance alone predicts 86%. Kappa is just below zero: the judge missed both
  items that the human failed. High agreement, no information.
- **lenient-judge**: the stand-in passes 7 of the 12 items the human failed and never fails
  a good one. Raw agreement 65%, kappa 0.36. All the errors sit in one cell of the matrix.
- **noisy-judge**: errors of 25% in both directions. Raw agreement is again 65% and kappa
  0.30, but the matrix is different: three errors one way and four the other. The single
  number is similar; the fix is not.

## Cost

One pass over n labelled pairs and four counters: O(n) time, O(1) space beyond the labels.
The real cost is the human labels. A few dozen carefully labelled items are usually the
budget, which makes every estimate here rough.

## Pitfalls

- **The stand-in is not a model of a judge.** Real judges do not flip labels independently at
  a fixed rate. Their errors cluster on particular kinds of item, which is why reading the
  disagreements matters more than the summary number.
- **Raw agreement flatters when one label dominates.** **nearly-all-pass** is the usual
  situation for a mature system. Report kappa, or the two error rates separately.
- **Kappa is unstable with few items of one kind.** With two human fails, one judge verdict
  swings it widely. Collect more of the rare class before trusting it.
- **Look at the off-diagonal cells separately.** A judge that passes bad work lets regressions
  through; one that fails good work wastes people's time. Which is worse depends on the use.
- **The human is not ground truth either.** Two people labelling the same items rarely reach a
  kappa of 1. Their agreement with each other is the ceiling for any judge.
- **Do not let the judge grade its own family unexamined.** A judge can favour outputs that
  resemble its own style. Calibration should include outputs from other sources.

## In practice

Cohen introduced kappa in 1960 for psychologists rating the same patients, and it is still
the standard first check for any pair of annotators. Teams that rely on a model judge keep a
small human-labelled set, rerun the comparison whenever the judge's prompt or model changes,
and track both error cells over time. When the judge and the humans disagree, the cases are
read by hand: sometimes the judge is wrong, sometimes the rubric is unclear, and sometimes
the human label is the mistake.
