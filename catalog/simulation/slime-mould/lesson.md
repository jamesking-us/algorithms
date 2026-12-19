## The idea

The slime mould *Physarum polycephalum* is a single cell with no brain that spreads over a surface
as a web of tubes, and thins that web until short, thick tubes join its food. A simulation with
nothing but simple agents and a fading trail does something similar, and that is what is on screen.

The `dish` is a grid of cells, each holding an amount of **trail**; brighter means more. Between
one and two hundred **agents** move over it. Each agent has a position and a heading, one of sixteen
directions. Every step, every agent:

1. **senses** the trail at three points a few cells away: straight ahead, and 45 degrees to the left
   and to the right;
2. **turns** 45 degrees towards the side with more trail, keeps straight if ahead is strongest, and
   turns at random if both sides beat ahead;
3. **moves** one cell forward (at the wall it stays put and picks a new heading at random);
4. **deposits** a fixed amount of trail where it lands.

Then the whole grid is updated at once: each cell becomes the average of itself and its eight
neighbours, which spreads the trail, multiplied by a **decay** factor, which fades it. Eight of the
agents are drawn as points so that individual paths can be followed; the others are there but not
drawn.

No agent knows about any other. They interact only through the trail: an agent follows what others
laid and lays more for others to follow.

## Why it works

This is **positive feedback with evaporation**. A stretch of trail that attracts agents gets more
deposits and attracts more agents. A stretch that loses its agents fades within a few steps. Random
unevenness in the starting positions is amplified into paths, and paths compete for a fixed number
of agents, so the weaker ones disappear.

The `gathering` chart measures this: the percentage of all the trail that lies in the strongest
tenth of the cells. Trail spread evenly would give 10; all of it packed into a tenth of the dish
would give 100.

- **network**: 130 agents scattered at random. By step 16 the trail has drawn itself into short
  paths that branch and join. Over the next steps the paths merge, loops close up, and by step 96
  most agents travel along one or two strands. The chart climbs from 38 to about 60.
- **food**: three cells marked `food` add trail of their own every step, so agents that sense them
  turn towards them. Strands form through and around the food. A second line on the chart counts the
  agents within four cells of a food cell: 18 percent at the start, which is what chance gives, and
  between 20 and 52 percent afterwards.
- **blind**: the same agents, but step 1 is switched off and they turn at random. They lay just as
  much trail, yet it stays a speckled haze and the chart stays flat near 24. The network is made by
  sensing, not by depositing.
- **slow-fade**: decay 0.95 in place of 0.5. Old trail lingers and spreads for dozens of steps, so
  the agents cannot abandon a path fast enough to sharpen it. One fat band forms; the chart stays
  below 40.

## Cost

One step is O(a) for a agents, each reading three cells and writing one, plus O(c) for the c cells
of the grid, each averaged over nine. Memory is O(a + c). Both parts are simple loops over arrays
with no dependence between agents inside a step other than the order of deposits, which is why
full-size versions run on graphics processors with millions of agents.

## Pitfalls

- **Scale.** The dish here is 32 cells across with 130 to 200 agents. That is enough to see paths
  form and merge, and too small to hold a large stable network: within a hundred steps it has thinned
  to a strand or two. The pictures of intricate webs come from grids hundreds of cells across.
- **The parameters are a narrow window.** Sensor distance, turning angle, deposit and decay must
  suit each other. **slow-fade** changes one number and the network is gone.
- **Update order.** Agents here move one after another and each sees the deposits of those before
  it in the same step; the spreading step uses the old grid for every cell. Mixing the two up
  changes the patterns.
- **Edges.** A world that wraps round lets strands close into bands that circle for ever; walls, as
  here, make agents pile up and turn. Neither is neutral.
- **Reading purpose into it.** Food attracts agents measurably, but nothing computes a shortest
  network. Any resemblance to an efficient layout comes from thin paths starving.

## In practice

The agent model is Jeff Jones's, published in 2010. It followed the experiments of Toshiyuki
Nakagaki and colleagues, in which the real organism found the short way through a maze, and of
Atsushi Tero and colleagues, in which its network between food placed like the cities around Tokyo
resembled the railway map. Related models are used to study transport networks, and the simulation
is a favourite of generative art because the patterns are organic and cheap to compute.

What is shown here is the real model at small size, simplified in two ways: an agent faces one of
sixteen headings where the original turns by any angle, and any number of agents may share a cell
where the original allows one. The real organism does not have agents:
the model is a stand-in that reproduces its network-forming behaviour, not its biology. No claim
about network length or efficiency is made for these runs, because none was measured.

Two neighbours of this topic use the same ingredients differently. In
[boids](../boids/) the agents react to each other directly and nothing is left behind. In
[ant colony optimisation](../../optimization/ant-colony/) a fading trail is used on purpose, to
search for short tours of a graph.
