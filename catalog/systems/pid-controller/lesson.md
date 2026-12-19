## The idea

A **controller** keeps a measured quantity near a target by adjusting something it can change: a
heater for a room's temperature, the number of servers for a queue's length, a valve for a flow. The
**PID controller** is the most common one. Every tick it reads the measurement, takes the **error**
(target minus measurement) and sets its output to the sum of three terms:

- **P**, proportional: `kp` times the error now. Far from the target, push hard.
- **I**, integral: `ki` times the sum of all past errors. A small error that persists grows this term
  until it is removed.
- **D**, derivative: `kd` times the change of the error since the last tick. If the error is shrinking
  fast, ease off before overshooting.

Here the controller drives the heater of a simulated room. The `room` chart shows the thermometer
reading against the dashed `target` line, and the outside temperature; the `controller` chart shows the
heater setting (`output`) and each term that is switched on.

The controller is the real algorithm. The room is a stand-in, a small invented model with the features
that make control hard: the heater moves only halfway to its setting each tick, the room moves a fifth of
the way toward the heater's temperature plus the outside's and so leaks heat outside, and the
thermometer reports the room as it was **three ticks ago**. The heater cannot go below zero (it cannot
cool), and in **windup** it cannot go above 40. The numbers are degrees of this model, not of any real
room.

## Why it works

Each term fixes a weakness of the one before.

- **p-only** (`kp` = 1): the room settles at 10, not 20. A proportional controller needs an error to
  produce any output at all, and this room needs heat to stay warm, so it settles where `kp` times the
  error is just enough heat: 20 x 1 / (1 + 1) = 10. Raising `kp` shrinks this **steady-state error**
  but never removes it.
- **p-too-high** (`kp` = 5): with the three-tick delay, the controller sees the room late. By the time
  the reading reaches the target, the controller has been driving the heater hard for several ticks and
  the room overshoots to 42.5; then the heater switches off and the room falls far below. The heater's
  floor at zero limits the swing, so the room swings between about 10 and 26 and never settles. A real system
  with no such limit could oscillate ever more wildly.
- **pi** (`kp` = 1.5, `ki` = 0.2): the integral keeps growing while the room is cold, so the error goes
  to zero, but by the time the room reaches 20 the integral is too large and the room overshoots to 24.7
  before it settles.
- **pid** (`kd` = 2 added): the derivative sees the error falling fast and cuts the output early. The
  room reaches 20 and overshoots by less than a degree.
- **windup**: the tuned PID controller, and at tick 14 a window opens and the outside drops to -30.
  Even with the heater at its limit of 40 the room cannot get above 10, so the error stays large and the
  integral keeps climbing, from 20 to 56: it **winds up**. When the window closes at tick 28, the
  large integral holds the output at its limit until the reading has passed the target and keeps it high
  for many ticks after, and the room overshoots to 33.5.

## Cost

Each tick is a handful of multiplications and additions: O(1) time and O(1) memory, plus here a short
buffer for the delayed readings. The real cost is **tuning**: three gains that interact with the delay
and the dynamics of the system, and that are usually found by experiment or by rules of thumb such as
the Ziegler-Nichols method.

## Pitfalls

- **Delay limits the gain.** The longer the measurement lags, the lower the gains must be before the
  loop oscillates (**p-too-high**). Faster sensing helps more than cleverer tuning.
- **Integral windup** (**windup**): when the output is saturated, stop integrating, or clamp the
  integral, or feed back the actual output. This topic shows the problem, not a fix.
- **Derivative noise and kick.** The D term amplifies measurement noise, and a sudden change of target
  makes the error jump. Real controllers filter the derivative and take it of the measurement rather than
  of the error; this model has no noise, and its D term is zero at the first tick.
- **The room is a toy.** Its lags, leak and delay were chosen to make the effects visible in 40 ticks.
  The gains that work here say nothing about a real heater, autoscaler or motor.

## In practice

PID controllers run thermostats, cruise control, motor drives, chemical processes and, in software,
autoscalers that add servers when a queue grows and fan controllers in computers. The design goes back to
Nicolas Minorsky's work on ship steering in 1922. Control loops of the same shape appear in **TCP
congestion control**, which raises and lowers a sending rate from observed loss, and rate limiting with a
**Token bucket** is the open-loop counterpart that caps a rate without measuring anything.
