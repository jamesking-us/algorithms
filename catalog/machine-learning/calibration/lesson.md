## The idea

A classifier is **calibrated** if its confidence can be taken at face value: of all the
predictions it makes with 80% confidence, 80% are right. Accuracy does not tell you this.
A model can be right as often as before and still claim 98% where it has earned 87%.

Calibration is measured by binning. Sort the predictions into **bins** by confidence, here
five equal slices from 50% to 100%. In each bin compare two numbers: the mean confidence,
and the **accuracy**, the share of those predictions that were right. Plotting accuracy
against confidence gives the **reliability diagram**; a calibrated model lies on the
diagonal. The **expected calibration error** (ECE) is the average distance from the
diagonal, each bin weighted by the share of predictions in it.

**Temperature scaling** repairs miscalibration with one number. The classifier's raw score
(its logit) is divided by a temperature T before it is turned into a probability: T above
1 pulls every confidence towards 50%, T below 1 pushes it away. T is chosen to minimise
the **negative log-likelihood** (NLL) of what actually happened. The search here scans a
grid of temperatures, drawn on the **loss** chart, then closes in on the minimum by
golden-section search.

On screen the **reliability** plane has the diagonal and one point per bin, and the
**bins** table lists each bin's count, mean confidence, accuracy and gap, in whole
percentage points. First the bins are drawn before scaling; then the temperature is
fitted; then the points are replaced by the bins after scaling.

**What is real and what is a stand-in.** The binning, the ECE, the NLL and the fit are the
real computations. The classifier is a stand-in: a thousand two-way predictions generated
from the seeded random generator by a stated rule. Each prediction gets a true margin m
between 0 and 3 and is right with probability sigmoid(m). The score the "classifier"
reports is m distorted: multiplied by a factor, or bent. No model is run, and the numbers
describe this rule only.

## Why it works

Dividing every score by the same positive number never changes which class has the larger
score, so the predictions and the accuracy stay exactly as they were; only the stated
confidences move. The NLL is a **proper scoring rule**: it is lowest when the stated
probabilities match the real frequencies, so minimising it over T moves the confidences
towards the truth. And the NLL is convex in 1/T, so it has one valley and a one-
dimensional search cannot get stuck.

**Overconfident: every score 2.5 times too large.** Of the 1000 predictions, 689 fall in
the 90–100% bin with a mean confidence of 98%, but only 87% of them are right; the 80–90%
bin claims 85% and delivers 61%. The ECE is 0.115. The fitted temperature is 2.48, almost
exactly the factor that was applied, and the NLL falls from 0.627 to 0.468. Afterwards the
largest gap is 5 points and the ECE is 0.015.

**Underconfident: every score half what it should be.** Now every point lies above the
diagonal: the bin that claims 75% is right 90% of the time, and no prediction reaches the
top bin at all (its row shows dashes). The fitted temperature is 0.50, which pushes
confidences away from 50%. After scaling, the table is identical to the one in the first
input: the same predictions, the same repaired confidences.

**Already calibrated: the best temperature is 1.** The scores are the true margins. The
ECE is 0.015 before, the fitted temperature is 0.994, and almost nothing moves. The ECE is not 0
because each bin's accuracy is measured on a few hundred predictions: this is the level of
sampling noise to compare the other inputs against.

**Too timid when unsure, too bold when sure: one temperature cannot fix both.** The score
is m² / 1.5, too small below a margin of 1.5 and too large above it. Before scaling the
50–60% bin is 9 points under-confident and the 90–100% bin 6 points over-confident. The
fitted temperature, 1.39, lowers the NLL a little (0.494 to 0.481) and brings the top bin
to within 2 points, but it pushes the 60–70% bin from 4 points off to 14. The ECE goes
from 0.060 to 0.061. One number moves every confidence the same way, and here the errors
point in both directions.

## Cost

| Measure | Cost |
|---|---|
| Binning and ECE, n predictions, b bins | O(n + b) |
| NLL at one temperature | O(n) |
| Fitting T with s evaluations | O(n · s) |

The fit needs only scores and outcomes for a held-out set; the model is never rerun.

## Pitfalls

- **Fit on held-out data.** The temperature must be fitted on predictions the model was
  not trained on, and reported on a third set. This topic fits and reports on the same
  thousand predictions to keep the picture simple.
- **ECE depends on the binning.** More bins means fewer predictions in each and a noisier
  estimate; the "calibrated" input still scores 0.015. Empty bins say nothing. Compare
  ECEs only at the same binning and sample size.
- **A lower NLL is not a lower ECE.** In the last input the fit improves the loss and
  leaves the ECE where it was.
- **One parameter fixes one kind of error.** Temperature scaling repairs uniform over- or
  under-confidence. A bent curve needs a more flexible map (Platt scaling with an offset,
  isotonic regression), which in turn needs more data.
- **Calibration is an average.** A model can be calibrated overall and badly off on one
  subgroup or one kind of input, and calibration fitted on one distribution does not
  carry over to shifted data.
- **The classifier is made up.** The thousand predictions follow a stated rule, so the
  distortion is exactly a factor or a bend, and one temperature undoes a factor exactly.
  A real model's miscalibration has to be measured, and is rarely this regular.
- **Two classes here.** With many classes the same idea divides all logits by T before
  the softmax (`language-models/temperature-sampling` uses the same division for a
  different purpose) and bins the confidence of the top class.

## In practice

Weather forecasters have checked reliability diagrams since the 1950s. Guo and colleagues
(2017) showed that modern deep networks are systematically overconfident and that a single
temperature fitted on a validation set removes most of it, and that has been the default
fix since. Calibrated confidences matter wherever a probability drives a decision:
deferring to a person below a threshold, combining models, triaging in medicine, deciding
whether an automated agent should act or ask. Reports usually give ECE next to accuracy,
with the Brier score or NLL as measures that do not depend on bins.
