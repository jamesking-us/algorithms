## The idea

One room, and many requests to use it. Each request has a start time and a finish time.
Accept as many as possible so that no two overlap.

A greedy rule solves it: of the activities that can still be held, always take the one
that finishes first. In code that is one sort and one pass. Sort the activities by finish
time. Then go down the list and take every activity that starts no earlier than the last
one taken finishes.

The table lists the activities in order of finish time. Their names, A, B, C and so on,
show the order in which they were given. The columns `from` and `to` are the times.
`free from` is the moment the room becomes free. The pass takes one row at a time: if
`from` is not before `free from`, the row turns orange and `free from` moves to its `to`.
Otherwise the row turns grey.

In **Eleven requests for one room** the chosen activities are B from 1 to 4, F from 5 to
7, I from 8 to 11 and K from 12 to 16. Each of the other seven starts before the room is
free.

## Why it works

Let `f` be the activity that finishes first of all. Take any best schedule, and call its
first activity `g`. Since `g` finishes no earlier than `f`, replacing `g` by `f` cannot
cause an overlap with the rest of that schedule. The count is unchanged. So some best
schedule begins with `f`.

Once `f` is chosen, the activities that start before it finishes are out. What remains is
the same problem again, and the same argument applies to it. Step by step the greedy
choices build a best schedule. This kind of proof is called an exchange argument.

The reason behind it: finishing early leaves the most room for everything that follows.

Other rules sound as reasonable and are wrong.

- **Shortest first.** In **Where shortest first does worse**, B and D are the two shortest
  activities, and each of them overlaps two of A, C and E. Shortest first takes B and D
  and has to stop at two. Earliest finish takes A, C and E.
- **Earliest start first.** In **Where earliest start does worse**, A starts first and
  runs from 0 to 20, across everything else. Earliest start takes A alone. Earliest finish
  sorts A to the bottom of the table and takes the other four.

**Starting as another finishes** shows the edge of the rule. C starts at 10, the moment A
finishes, and it is accepted, because the test is "not before". C and E both finish at 12.
The table keeps them in the order they were given and takes C. Taking E in its place would
give a schedule of the same size.

## Cost

Sorting takes `O(n log n)` and the pass takes `O(n)`. If the activities arrive already
sorted by finish time, the pass is all there is.

## Pitfalls

- **Sorting by the wrong key.** Sorting by start time or by length produces a schedule
  with no overlaps that is not the largest one. Nothing fails, so the mistake is easy to
  miss.
- **Touching activities.** Decide whether one activity may start at the moment another
  finishes, and write `>=` or `>` to match. Here it may.
- **Activities of zero length.** An activity that starts and finishes at the same moment
  as another one finishes makes ties in the sort order matter. This code requires every
  activity to finish after it starts.
- **Counting is not weighing.** The rule gives the largest number of activities. If each
  activity has a value and the total value is to be as large as possible, the rule fails:
  one valuable long activity can beat several short ones. That problem needs dynamic
  programming.
- **More than one room** is a different problem with a different greedy rule, which works
  in order of start time.

## In practice

The rule decides which meetings get a room, which jobs get a machine and which
observations get a telescope, whenever the aim is to serve the most requests. The same
pass answers a question that is often asked in another form: the smallest number of
intervals to remove so that the rest do not overlap.

It is also the standard first example of a greedy algorithm with a proof. The algorithm is
a sort and a loop. The proof is what tells it apart from the rules that fail.
