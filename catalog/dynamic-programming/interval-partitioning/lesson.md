## The idea

Many lectures, each with a start and a finish time, and as many rooms as needed. Give every
lecture a room so that no two lectures in a room overlap, and use as few rooms as possible.

A greedy rule solves it. Take the lectures in order of start time. Put each one in a room that
is already free, if there is one; otherwise open a new room.

To find a free room quickly, keep the rooms in use in a priority queue, keyed by the time each
becomes free. The panel `rooms` shows them as `room · free at`, the room that is free soonest
first. For each lecture, look at the front of the queue. If that room is free by the time the
lecture starts, take it out and reuse it. If not, no room is free, because none frees up
sooner, so open another. Either way the room goes back into the queue, now free when this
lecture finishes.

The timetable shows the lectures as bars against time. They wait one to a line, in the order
of the table. When a lecture gets room `r`, its bar moves up to line `r` from the top and turns
orange, and its dot takes the room's colour. At the end the top lines are the rooms, each a
row of lectures that do not overlap.

## Why it works

Call the **depth** the largest number of lectures that are all going on at one moment. No
timetable can use fewer rooms than the depth, since those lectures need a room each.

The greedy rule never uses more. Suppose it opens room `d` for some lecture L. It does so only
because all `d − 1` rooms already open are busy when L starts. Each of them holds a lecture that
started no later than L (lectures are taken in order of start time) and has not yet finished.
Those `d − 1` lectures and L are all going on at the moment L starts, so the depth is at least
`d`. The greedy rule meets the lower bound, so it is optimal.

The order matters. In **Where finish order would need three rooms**, taking the lectures in
order of finish time puts B (8 to 9) in room 1 after A, and then D (7 to 12) finds both rooms
busy and opens a third. In start order, D takes room 1 the moment A ends at 7, B takes room 2
when C ends at 8, and two rooms are enough.

In **Five lectures that all meet at one moment** every lecture is still going on at time 4,
so the depth is five and five rooms are needed. In **Lectures that start as others finish**
a lecture may take a room the moment the last one leaves, so two rooms hold seven lectures.

## Cost

Sorting takes `O(n log n)`. Each lecture does at most one pop and one push on a heap of at most
`n` rooms, `O(log n)` each. In all **O(n log n)** time and **O(n)** space.

## Pitfalls

- **Sorting by the wrong key.** Sorting by finish time is right for activity selection (one
  room, most lectures) and wrong here, as the trap input shows.
- **Checking only the last room opened.** The room to try is the one that frees up soonest,
  which is what the priority queue gives. Any free room would do, but checking a fixed room
  can miss one that is free.
- **Touching lectures.** Here a room is free again at the moment its lecture finishes, so the
  test is `free at ≤ start`. If a changeover time is needed, add it to the finish times.
- **Ties in the queue.** When two rooms become free at the same time, this queue gives the one
  with the smaller number. Any choice is correct, but the timetable will differ.

## In practice

The same rule assigns lectures to rooms, trains to platforms, aircraft to gates, and tasks to
identical machines. It also colours an interval graph with the fewest colours, a rare case of
graph colouring that is easy.

Often only the number of rooms is needed. Then the priority queue can go: sort all starts and
finishes together, sweep through them adding one at a start and subtracting one at a finish,
and report the largest count. That is the depth, computed directly.
