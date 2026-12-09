## The idea

Hill climbing gets stuck because it never takes a step down. **Simulated annealing** is a
random walk that sometimes does, often at first and almost never at the end.

Each step proposes a random position near the current one. If it is higher, the walker
moves there. If it is lower by some `drop`, the walker still moves there with probability
`exp(−drop / temperature)`. After every step the **temperature** is multiplied by a
**cooling** factor a little below 1.

While the temperature is high that probability is close to 1 for any drop, and the walker
roams the whole landscape. As it cools, deep drops are refused first, then shallow ones, and
in the end the walk only climbs. The name comes from metalworking: a metal cooled slowly
settles into a stronger arrangement than one quenched in water.

On screen the ball labelled walker is the current position. Each step a proposal appears
beside it. Either the walker moves onto it and the blue trail grows, or the proposal turns
grey and is ruled out. The chart shows the walker's height and the temperature, charted as
**heat**. The variables count the drops accepted and hold the best height seen so far.

## Why it works

The acceptance rule weighs the size of a drop against the temperature. For a drop of 0.1:

| Temperature | Chance of accepting |
|---|---|
| 0.3 | 72% |
| 0.03 | 4% |
| 0.003 | practically never |

So the same walk behaves like a random search when hot and like hill climbing when cold,
with a gradual change between the two. The useful part is the middle. At a moderate
temperature the walker can still cross a valley, but it leaves a low hill more readily than
a high one, because the way down from a high summit is a deeper drop. Held at one
temperature for long enough, the walk visits each place in proportion to
`exp(height / temperature)`. Cooling slowly lets it settle on the highest ground it can
still reach before it loses the ability to move.

**Slow cooling: leave the lower hill** starts on top of the lower hill, 0.6 high. The very
first step is a drop. For forty steps the walker wanders the slopes and the valley, sinking
as low as 0.2. Near step 43, with the heat down to 0.065, it crosses to the higher hill;
from then on almost every drop is refused, and it finishes at 0.99.

**Too fast: frozen on the lower hill** has the same start and the same seed, and a cooling
factor of 0.6 instead of 0.965. After ten steps the heat is below 0.002. One drop is
accepted, on the first step, and after that the walk is hill climbing with random steps: it
climbs back up the hill it started on and stays there.

**No cooling: the walk never settles** is the other extreme. With the temperature held at 1
nearly every proposal is accepted. The walker reaches the higher hill at step 10, walks off
it, finds it again near step 55 and leaves once more, ending lower than it began. The algorithm remembers the best position it has seen and
returns that, which is why the walker is moved back at the end.

One seed is not evidence. Over 200 seeds the slow schedule's answer is on the higher
hill about seven times in ten, and the fast one's about one time in eight.

## Cost

| Measure | Cost |
|---|---|
| Evaluations | one per step, plus one for the start |
| Steps | fixed in advance by the schedule |
| Memory | O(1): the current position and the best one seen |

There is no bound on the quality of the answer in a practical number of steps. The theory
promises the global optimum only for cooling so slow (in proportion to 1 / log of the step
number) that nobody uses it. Geometric cooling, as here, is a heuristic.

## Pitfalls

- **Cooling too fast.** The walk freezes on whatever hill it is on. This is called
  quenching, and it is hill climbing with extra steps.
- **Never getting cold.** The walk finds good places and leaves them again. Without the
  remembered best, the answer would be wherever it happened to stop.
- **A temperature on the wrong scale.** The temperature is compared with differences in
  height. Here the hills differ by 0.4, so starting at 0.3 makes sense. Started at 30, the
  walk would be random for most of its steps; started at 0.003, frozen from the beginning.
- **Proposals the wrong size.** Too short and the walker cannot cross a valley before it
  cools. Too long and each proposal is a blind jump that forgets where the walker was.
- **Forgetting to keep the best.** The last position is not necessarily the best one.
- **Reading one run as proof.** Compare settings over many seeds.

## In practice

Annealing is used where answers are arrangements and a small random change is easy to make:
swapping two cities in a tour, moving a component on a chip (one of the problems it was
introduced with), exchanging two lectures in a timetable. It needs only a way to score an
answer, so it works where there is no slope to follow.

It is usually written to **minimise** a cost, called the energy: a rise in cost is accepted
with probability `exp(−rise / temperature)`. This lesson turns it upside down to maximise
height, to match the other landscapes in this module. Common refinements are reheating when
the walk stalls, schedules that adapt to how many proposals are being accepted, and
**parallel tempering**, which runs several walkers at different temperatures and lets them
swap places.
