## The idea

**k-nearest neighbours** classifies a new point by asking the points it already knows. There
is no training step at all: the method keeps every labelled example, and to classify a new
point (the **query**) it

1. measures the distance from the query to every labelled point,
2. keeps the k nearest,
3. takes a **vote**: the class with the most of those k points wins.

On screen the labelled points are blue (class 0, shown as group 1) and orange (class 1,
group 2), and the query is the white diamond. A line joins the query to each point in turn
as the distance is measured. The k nearest found so far are yellow: when a nearer point
turns up it becomes yellow and the farthest of the k goes back to its own colour. After the
scan a circle called the **reach** is drawn through the k-th nearest point, so everything
inside it votes. Each voter lights up as its vote is counted in Variables, and the query
takes the winner's colour.

## Why it works

The method rests on one assumption: **points that are close together usually have the same
class**. Nothing is learned beyond that; the data itself is the model.

The number k decides how much one neighbour can be trusted. The first two inputs use the
same points and the same query. One blue point lies deep in the orange corner (a mislabelled
example, perhaps, or a rare exception) and the query is right beside it.

- **k = 1: the nearest point decides**. The stray blue point is nearest, so the query is
  called blue, against everything else around it.
- **k = 5: the same query, the other answer**. The stray point is outvoted four to one and
  the query is called orange.

A small k follows every quirk of the data, noise included. A larger k smooths the quirks
away, and too large a k smooths away the truth as well. **k = every point: the larger class
always wins** takes it to the limit: all 24 points vote, 13 blue against 11 orange, so the
answer is blue for a query anywhere, even here where its nearest neighbours are orange. The
right k lies between and is found by trying several on examples held back for testing.

## Cost

| Measure | Cost |
|---|---|
| Training | none: store the n points |
| One query, as implemented here | n distances, plus up to k moves to keep the list in order: O(n·k) |
| One query with a heap of size k | O(n log k) |
| Memory | O(n): every example is kept |

This is the reverse of most learning methods: learning is free and every answer is expensive.
Comparing squared distances gives the same order as comparing distances, so the square root
is needed only to draw the circle.

## Pitfalls

- **Tied votes.** With two classes an even k can split evenly. In **k = 4: two votes each**
  the four nearest are two of each class. This implementation gives a tie to the tied class
  that has the nearest point, here orange. Other libraries pick the lowest class number, or
  pick at random. Use an odd k for two classes, and know your library's rule.
- **Tied distances.** When two points are equally far, the earlier one in the data is
  treated as nearer. Any fixed rule will do; having none makes results unrepeatable.
- **Features on different scales.** A feature measured in thousands swamps one measured in
  fractions, because distance adds them up. Rescale the features first.
- **Unequal classes.** A large class collects votes simply by being everywhere. Weighting
  each vote by one over its distance reduces this.
- **Many dimensions.** With hundreds of features, distances between random points become
  nearly equal and "nearest" loses its meaning. This is the **curse of dimensionality**.
- **Slow answers.** Every query looks at every stored point.

## In practice

The brute-force scan shown here is fine for thousands of points. Beyond that, points are
organised in advance so that most can be skipped: **k-d trees** and ball trees in a few
dimensions, and approximate indexes that trade a little accuracy for a great deal of speed
in many. Those indexes are what a vector database is: finding the stored embeddings nearest
to a query embedding is the core of semantic search and recommendation. The same neighbours
serve other purposes too: averaging their values instead of voting gives regression, and
the distance to the k-th neighbour is a simple detector of unusual points.
