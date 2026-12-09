## The idea

A flock of birds looking for food does not search bird by bird. Each bird flies on, tugged
back towards the best spot it has found itself and towards the best spot any bird has found.
**Particle swarm optimisation** turns that into arithmetic.

Each **particle** has a position and a **velocity**, and remembers the best position it has
visited. In every iteration, each particle in turn computes a new velocity from three parts
and then moves by it:

- **Inertia:** a fraction of its old velocity, so it keeps going the way it was going.
- **Its own best:** a pull towards the best place it has been, scaled by a random number.
- **The swarm's best:** a pull towards the best place any particle has been, scaled by
  another random number.

In symbols, for each coordinate:
`v = inertia·v + cognitive·r₁·(own best − x) + social·r₂·(swarm best − x)`, then `x = x + v`,
with `r₁` and `r₂` drawn afresh between 0 and 1.

On screen each white ball is a particle on a landscape whose height is to be maximised. The
orange ball is the **leader**, the particle whose own best is the swarm's best, and the
diamond marks that best place. The leader usually flies past it, so the two are rarely
together. The chart follows the swarm's best height and the mean height of where the
particles are now.

## Why it works

No particle knows the shape of the landscape; each only evaluates the height where it
lands. The search comes from the balance between the three parts of the velocity.

- **The swarm's best spreads good news.** As soon as one particle finds high ground, every
  other particle is pulled towards it, and on the way there or flying past it they sample
  the ground around it.
- **Its own best keeps a particle from following blindly.** A particle with a good find of
  its own is held back by it, which keeps the swarm spread out for longer.
- **Inertia carries particles past the target.** Overshooting is how places beyond the
  current best get looked at. With inertia below 1 the speed dies away unless a pull renews
  it, so the swarm settles.

Both pulls are proportional to distance. As the particles gather around the best place,
the distances shrink, the velocities shrink with them, and the search turns from
exploration into fine adjustment without any schedule telling it to. The best height on the
chart never falls, because it is a memory, not a position.

In **Two hills: gather on the higher one** no particle starts near a summit. The best start
is 0.44, part of the way up the higher hill. Watch the leader in the first iteration: it has
no velocity and both pulls point at where it already is, so it stays put until another
particle overtakes it. The leadership changes nine times as the swarm climbs, and by
iteration 7 the best is at the top. The mean keeps rising after that as the rest arrive.

## Cost

| Measure | Cost |
|---|---|
| Evaluations | particles × (iterations + 1): 8 × 17 = 136 here |
| Other work per particle per iteration | O(d) for d coordinates |
| Memory | O(particles × d): a position, a velocity and a best position each |

There is no bound on the quality of the answer: particle swarm is a **heuristic**. The
evaluations are what cost time in real uses, where each one may be a simulation.

## Pitfalls

- **Converging too early.** The swarm shares one best, so it can all be drawn to the first
  good place found. **Unlucky start: the lower hill wins** is the same swarm with another
  seed. Its best start is on the lower hill and no particle ever lands far enough up the higher
  one to notice it, so the swarm settles at 0.6 and reports that as its answer.
- **Too much inertia.** **Too much inertia: it never settles** sets the inertia to 1, so
  velocity is never lost. The best reaches 0.96 early, but the particles keep swinging past
  it, and by the end half of them are pinned against the edges of the map; the mean height
  drifts down instead of rising. Pulls that are too strong do the same. Inertia near 0.7 with both
  pulls near 1.5, as in the other inputs, is the usual starting point.
- **The edges.** A particle that would leave the map is held at the edge here. Other
  implementations reflect it or also cap its speed; without some rule, fast particles
  leave the region of interest.
- **Reading one run as proof.** The result depends on the seed, as the two-hill inputs
  show. Compare settings over many runs.
- **Using it where the slope is known.** On a smooth landscape with one hill, a gradient
  method gets there with far fewer evaluations.

## In practice

Particle swarms are used to tune continuous parameters when all you can do is try a setting
and score it: the gains of a controller, the dimensions of an antenna, the settings of
another algorithm. **Five hills** is closer to such a problem than two hills are: the swarm
starts with its best at 0.84 on the flank of the highest hill and still takes ten iterations
to reach the summit.

A common variant replaces the single shared best with the best among a few neighbours in a
ring. News then travels slowly round the swarm, which delays convergence and makes it less
likely that everyone settles on the first hill found. Compared with a **genetic algorithm**
there is no selection and no breeding: the same particles persist and move. Compared with
**simulated annealing** there are many searchers, and they talk to each other.
