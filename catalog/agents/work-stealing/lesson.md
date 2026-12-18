## The idea

A pool of workers has a pile of tasks, and tasks create more tasks as they run. The simplest
arrangement is one shared queue that every worker takes from. It keeps everyone busy, but
every take and every put goes through the same data structure, and with many workers they
spend their time waiting for each other. **Work stealing** gives each worker its own queue
and lets idle workers help themselves.

Each worker's queue is a **deque**, a queue with two usable ends. The owner works at the
front: it takes its next task there, and puts the subtasks its task spawns there too. A
worker whose own deque is empty becomes a **thief**: it picks another worker at random and
takes one task from the *back* of that worker's deque. If the victim's deque is empty too,
the attempt has failed and the thief tries again in the next time unit.

The `queues` table has a row per worker, with the front of each deque on the left. The
`timeline` table has a row per worker and a column per time unit; a cell shows the number of
the task being worked on, in one colour for a task from the worker's own deque and another
for a stolen one. `steals` and `failed steal attempts` are counted. At the end the
`finish time` table compares the run with two others on the same tasks: no stealing at all,
and one shared queue.

The tasks are stand-ins. Each has a duration in the input and a list of tasks it spawns when
it ends, and time moves in whole units. The deques, the choice of victim from the shared
random generator and the rule about which end to take from are the real mechanism.

## Why it works

Owner and thief use opposite ends, so they rarely want the same task, and a worker with
plenty to do is never interrupted: all the effort of balancing falls on workers that had
nothing better to do. Taking from the back also picks the right task. The owner's newest
tasks are at the front, the oldest at the back, and when work is split recursively the
oldest task is the one nearest the root: the largest piece. One steal moves a whole branch.

- **one-worker-has-all**: worker 1 starts with nine tasks worth 21 time units, the others
  with none. Workers 2 and 3 steal six tasks from the back while worker 1 eats into the
  front, and everything is done at time 10. Without stealing it takes 21. Nine steal attempts
  failed along the way, each a time unit in which a thief found an empty deque.
- **even-start**: three tasks each. Every worker is busy with its own deque until near the
  end, one task is stolen, and the finish time of 8 is the same with or without stealing.
  When the load is already balanced the scheme costs nothing.
- **spawning-subtasks**: worker 1 starts with a single task that spawns three, which spawn
  more. The subtasks land on worker 1's deque, the thieves carry off the oldest ones, and
  the subtasks those spawn stay with the thief. Three steals are enough to spread a tree of
  ten tasks, done at time 9 against 21.

## Cost

Push, take and steal are O(1) each. For computations that fork and join, randomised work
stealing is proved to finish in expected time W/P + O(D) on P workers, where W is the total
work and D is the length of the longest chain of tasks that depend on each other, and the
expected number of steals is O(P × D): steals are rare when there is plenty of work. The shared
queue finishes sooner in the first input (8 against 10), because in this model a take from it
is free. In a real system that take is the contended step the scheme exists to avoid.

## Pitfalls

- **These durations are made up.** A steal here takes no time and a shared queue has no
  contention, so the `finish time` table shows the shape of the comparison and nothing about
  real speed-ups.
- **A thief that finds nothing spins.** With little work left, idle workers poll each other
  and burn processor time. Real schedulers back off or go to sleep after a few failed
  attempts.
- **A stolen task loses its surroundings.** On a processor that means a cold cache. For an
  agent it means the worker that takes over does not have the context the first worker had
  built up, and may have to read the same files again. Steal work that is self-contained.
- **Tasks that block defeat it.** A worker waiting on a slow call holds its deque's tasks
  hostage unless thieves can still reach them, and counts as busy while doing nothing.
- **The deque is hard to get right.** Owner and thief can race for the last task. Lock-free
  versions exist and are subtle; use a library.
- **Stealing one task at a time** is slow to balance a long queue of tiny tasks. Some
  schedulers steal half of the victim's deque instead.

## In practice

Work stealing is the scheduler inside fork-join thread pools, parallel-loop libraries and
the multi-threaded runtimes of several languages with lightweight tasks. It suits workloads
where tasks spawn tasks and nobody knows the shape of the work in advance, which is also the
shape of an orchestrator agent that splits a job into subtasks whose size it cannot predict.
Where the dependencies between tasks are known up front, a scheduler can do better by
planning: the **Task graph and shared task list** topic hands out ready tasks from one list
in an order that respects the graph, which is the shared queue of this topic with more
knowledge.
