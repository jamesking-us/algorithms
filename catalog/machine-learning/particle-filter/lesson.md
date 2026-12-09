## The idea

A **particle filter** tracks a hidden state by keeping a cloud of guesses, the
**particles**, instead of a single estimate. Where the particles are dense is where the
state probably is. It needs no formula for the shape of the belief, so it can follow a belief
with several peaks, which a Kalman filter cannot.

Here a robot stands somewhere in a corridor 20 units long. It knows the map, the positions
of the **doors**, but not where it starts. Each step repeats three things:

1. **Move.** The robot moves by the distance in **moves**, and every particle makes the same
   move plus its own random slip, a Gaussian with standard deviation **motion_noise**.
2. **Weight.** The robot measures its distance to the nearest door, with Gaussian noise of
   standard deviation **sensor_noise**. Each particle's weight is multiplied by how likely
   that reading would be if the robot stood where the particle is:
   exp(−(reading − distance from the particle to its nearest door)² / 2σ²).
3. **Resample.** A new set of particles is drawn from the old one, each chosen with
   probability proportional to its weight, and all weights become equal again. Unlikely
   guesses die out and likely ones are copied.

On screen the corridor runs left to right with the doors as vertical lines and the robot as
a diamond on the floor. Each particle's height is its weight as a fraction of the heaviest
one's, so after the weighting the plausible particles stay at the top and the others sink;
after resampling everyone is back at height 1, bunched where the heavy ones were. The
variables show the **reading**, the **estimate** (the weighted mean of the particles) and
the **effective particles**, (Σw)² / Σw², which is the number of particles if all weighed
the same and 1 when one particle has all the weight.

## Why it works

The particles are samples from the filter's belief. Moving them with random slip turns the
belief at one step into the prediction for the next; multiplying by the likelihood is
Bayes' rule; resampling throws away particles that carry almost no weight and spends the
effort on the likely region. As the number of particles grows, the cloud approaches the
exact Bayesian belief.

**Three unevenly spaced doors: the guesses converge on the robot** places doors at 3, 7 and
15. The robot starts at 2 and the first reading, after its move to 3, is 0: next to a door.
Particles near any of the three doors survive, so after the first step the belief has three
peaks and the estimate, 7.97, is meaningless on its own. Because the doors are unevenly
spaced, the sequence of readings over the next steps only fits one of the peaks. After six
steps all 16 particles are between 7.1 and 8.7 and the estimate is 7.88; the robot is at 8.

**Evenly spaced doors: the readings cannot tell places apart** places doors every 4 units.
Now a robot at 8 and a robot at 12 read exactly the same distances, step after step, and no
amount of sensing can separate them. Resampling picks one peak at random: at the end fifteen
particles are between 11.1 and 12.7 and one is at 7.0, near the robot. The estimate, 11.46,
is confident and wrong. The map itself is ambiguous; only a different kind of reading could
help.

**No resampling: the weight collapses onto a few particles** is the first corridor with the
resampling step switched off. The weights are multiplied step after step, and nearly all of
them shrink towards 0: the effective particles fall from 4.96 after step 1 to 1.03 after step
5. At the end one particle at 7.5 has weight 1, one at 9.3 has 0.63, and the other fourteen,
four of them stuck against the wall at 20, carry essentially none. Fifteen of sixteen
particles are wasted on places already ruled out.

**Five particles: none near the robot, so it is never found** starts five particles at 2, 6,
10, 14 and 18. After the first step one of them is right next to the robot at 3.4, but at
step 2 its slip and the sensor noise happen to favour the two particles at 8.0, and
resampling drops it. From then on no particle is anywhere near the robot. Every later
reading fits every particle badly, the weights only say which wrong guess is least wrong,
and the cloud wanders off: by the end all five are at 11.7, the effective particles are
1.07, and the robot at 8 is never found. Resampling can only copy particles that exist.

## Cost

| Measure | Cost |
|---|---|
| Move and weight | O(n) per step for n particles (times the cost of the likelihood) |
| Systematic resampling | O(n) per step: one random number and one walk along the weights |
| Memory | O(n) |

The number of particles needed grows quickly with the dimension of the state, which is the
filter's main limit.

## Pitfalls

- **Weight degeneracy.** Without resampling the weight concentrates on one particle within
  a few steps. Many filters resample only when the effective particles fall below half of
  n, to avoid throwing away diversity needlessly.
- **Sample impoverishment.** Resampling copies particles, so after a few rounds many are
  duplicates. The random slip in the motion step spreads them out again; with too little
  slip the cloud collapses onto a few points.
- **Too few particles.** If no particle is near the truth, no reading can bring one there.
  Real filters add a few random particles every step (or re-initialise when the likelihood
  of the readings drops) to recover from this, the "kidnapped robot" problem.
- **Ambiguous worlds.** A multi-peaked belief is the right answer when the map is
  symmetric; reporting its mean, as the estimate does here, can put the robot between two
  peaks where it cannot be.
- **Underflow.** Products of many small likelihoods underflow to 0. Here the weights are
  divided by the heaviest after every step; real code often works with log-weights.

## In practice

Particle filters (sequential Monte Carlo) were introduced as the bootstrap filter in 1993.
"Monte Carlo localisation" (Dellaert, Fox, Burgard and Thrun, 1999) made them the standard
way for robots to locate themselves on a map from laser or sonar readings, and FastSLAM
extended them to building the map at the same time. They are also used for tracking people
and objects in video, for estimating hidden variables in econometric and epidemic models,
and for positioning indoors from Wi-Fi signals, wherever the belief can have several peaks
or the model is too non-linear for a Kalman filter.
