## The idea

A **Kalman filter** tracks a hidden state from noisy measurements by keeping two things: a
best **estimate** and a **covariance** saying how uncertain that estimate is. Here the state
is the position p and velocity v of an object moving along a line, and only the position is
measured. The uncertainty is a 2 × 2 matrix [[pp, pv], [pv, vv]]: the variance of the
position, the variance of the velocity, and how errors in the two go together.

Each time step has two halves:

- **Predict.** The object moves on at its estimated velocity: p ← p + v. The uncertainty
  grows, because the velocity was uncertain and because the motion itself can wander:
  P ← F P Fᵀ + Q, with F = [[1, 1], [0, 1]] and Q = diag(**q_position**, **q_velocity**).
- **Update.** A **reading** z of the position arrives with variance **r**. The **gain**
  K = pp / (pp + r) says how far to trust it over the prediction. The position moves K of
  the way from the prediction towards z, the velocity is corrected by pv / (pp + r) times
  the same difference, and the uncertainty shrinks: pp ← (1 − K) · pp.

On screen the **filter** table has one column per time step and a row for each number:
the reading z, the predicted position and its variance, the gain K, and the updated
estimates of position and velocity with the position's variance. Column 0 is the starting
guess, from the input's **position**, **velocity** and **variance**. The **track** chart
draws the true position (**truth**, which the filter never sees), the readings and the
estimate. The **uncertainty** chart draws the position's variance twice per step, after the
prediction (half a step earlier) and after the update, so it has a sawtooth shape: up when
predicting, down when a reading arrives. A missing reading is marked *No reading* and the
update is skipped.

## Why it works

For straight-line motion with Gaussian noise, the Kalman filter is the best possible
estimator: no other method has a lower expected squared error. Intuitively, the gain is a
fair weighting. Two independent guesses of the same position, one with variance pp and one
with variance r, combine best with weights proportional to the other's variance, which is
exactly K and 1 − K, and the combined variance pp · r / (pp + r) is smaller than either.

In **Steady motion: the variance settles and the estimate smooths the readings** the object
moves one unit per step and the readings have variance 2.25 (a standard deviation of 1.5).
The filter starts knowing nothing (variance 10), so the first gain is 0.9 and it almost
copies the first reading. As readings accumulate the variance after the update falls from
10 to 2.02, 1.82, ... and settles at 0.71, and the gain settles at 0.32: each new reading
now moves the estimate a third of the way. The velocity estimate converges to about 1. On
average the estimate is 0.54 from the truth, against 0.90 for the raw readings.

**Readings missing for five steps: the variance grows while it coasts** removes readings 6
to 10. The filter keeps predicting with the last velocity, 0.69, and the variance climbs at
every step: 2.30, 3.74, 5.64, 7.99, 10.84. Because the velocity was underestimated, the
error grows to 2.57 by step 10. When reading 11 arrives the gain jumps to 0.86, the filter
trusts it almost completely, and the error drops to 0.12 at once. The variance told the
filter exactly how much to trust its coasting.

**Readings trusted far too much: the estimate chases the noise** uses the same readings but
claims r = 0.05, when the real variance is 2.25. The filter believes its variance is 0.03,
keeps a gain of 0.65, and follows each noisy reading: the estimate is 0.72 from the truth on
average and the velocity estimate jumps about between 0.11 and 2.15. A filter is only as good as its noise
model.

**The object turns round: a confident filter lags behind** has the object reverse at step
8. The motion noise q is tiny, so the filter is sure the velocity is constant and needs many
readings to be convinced: the velocity estimate is still +1.06 at step 9 and only turns
negative at step 13. Meanwhile the estimate trails the truth by 2.2 to 3.3. A larger
**q_velocity** would let it react faster, at the price of a noisier estimate.

## Cost

| Measure | Cost |
|---|---|
| One step, d state variables, m measured | O(d³ + m³): matrix products and an m × m inverse |
| One step here (d = 2, m = 1) | O(1): a handful of multiplications, one division |
| Memory | O(d²): the estimate and its covariance |

The filter keeps no history: everything learnt from the past readings is in the estimate
and the covariance.

## Pitfalls

- **Wrong noise settings.** Too small an r makes the filter chase noise; too large makes it
  ignore good readings. Too small a q makes it slow to react to changes in the motion, as
  the turn-around shows. Tuning Q and R is most of the practical work.
- **Linear and Gaussian only.** The equations assume the motion and the measurement are
  linear and the noise Gaussian. For non-linear systems the extended (EKF) and unscented
  (UKF) filters linearise or sample; for multi-modal beliefs a particle filter is needed.
- **Numerical drift.** Rounding can make the covariance lose symmetry or positivity over
  long runs; implementations use the Joseph form of the update or square-root filters.
- **Variance, not standard deviation.** The table and chart show variances. The standard
  deviation, the typical error, is their square root: a variance of 0.71 means a typical
  error of about 0.84.

## In practice

Rudolf Kálmán published the filter in 1960, and within a few years it was navigating the
Apollo spacecraft. It is now everywhere a noisy sensor meets a model of motion: GPS
receivers and phones fuse satellite fixes with accelerometers and gyroscopes, aircraft and
cars estimate their attitude, robots localise, radars track targets, and economists use it
to estimate hidden quantities from time series. The extended Kalman filter is the workhorse
of robot localisation and mapping; in finance and signal processing the same algorithm
appears as recursive least squares and the state-space smoother.
