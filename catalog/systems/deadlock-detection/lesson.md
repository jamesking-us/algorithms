## The idea

A set of processes is **deadlocked** when each is waiting for a resource that another one in
the set holds: none can go on, so none will ever release anything. Instead of preventing
deadlock (by ordering locks) or avoiding it (as the banker's algorithm does), an operating
system or database can let it happen, then **detect** it and recover.

The upper graph is the **resource-allocation graph**. Its nodes are processes (P) and
resources (R), and each resource here has a single instance, like a lock. An edge P → R
means P has requested R and is waiting for it; an edge R → P means R is assigned to P. When
P requests a resource that Q holds, P waits for Q. Collapsing the resource nodes gives the
lower graph, the **wait-for graph**, with an edge P → Q for each such pair.

A depth-first search then looks for a cycle in the wait-for graph. The process being
followed is marked as being examined, and the edges it is reached by join the search tree.
An edge back to a process that is still on the current path closes a cycle. That cycle goes
into the `deadlocked` list, and the processes, resources and edges that make it up are
marked **Deadlocked** in the resource-allocation graph. The `call stack` shows the path the
search is on.

## Why it works

With single-instance resources, a cycle in the wait-for graph is exactly a deadlock. If
P1 → P2 → ... → Pk → P1, each process waits for a resource held by the next, and none of them
can release anything while it waits, so none will move. Conversely, if there is no cycle,
some process waits for nobody; it can finish and release what it holds, and repeating that
argument lets every process finish. Depth-first search finds a cycle exactly when some edge
leads back to a node still on the search path (a **back edge**). An edge to a node whose
search has already **finished** is no cycle: everything reachable from that node has been
explored and found free of cycles.

- **deadlock**: P1 waits for P2 (through R1), P2 for P3 (through R3), P3 for P1 (through R2):
  a circle. P4 also waits for P1 through R2. P4 is stuck as well, but it is not part of the
  cycle; breaking the cycle would free it too.
- **no-deadlock**: P1 waits for P2 and P3, P2 for P3, P3 for P4, and P4 for nobody. The search
  reaches P3 twice, once through P2 and once directly from P1. The second time P3 has already
  finished, so that edge is set aside: two paths to the same process are not a cycle.
- **second-start**: P1 waits for P2, which waits for nobody, so the search from P1 finishes
  without a cycle. The search must start again from the next process not yet seen, P3,
  whose waits lead through P4 and P5 back to itself. P3 also waits for P2, which is already
  finished. A search from one starting point is not enough.

## Cost

With P processes, R resources and E edges in the resource-allocation graph, building the
wait-for graph takes O(P + R + E) here, since each request edge is followed to the single
holder of its resource. Depth-first search visits each process and wait-for edge once:
O(P + E) overall. The `state` and `parent` arrays take O(P) space.

## Pitfalls

- **Several instances per resource.** If a resource type has several identical units, a
  cycle no longer implies deadlock: a unit held outside the cycle may be released. Detection
  then needs a banker-like reduction over the allocation and request matrices.
- **Visited is not on the path.** Treating every already-visited node as a cycle reports
  false deadlocks, as **no-deadlock** would. The search needs the three states: unseen, on
  the path, finished.
- **Start from every process.** A cycle may not be reachable from the first process tried,
  as in **second-start**.
- **When to run it.** Running detection on every request is costly; running it rarely lets
  deadlocked processes sit idle. Systems run it periodically, or when a request has waited
  longer than a timeout.
- **Recovery is the hard part.** Breaking the deadlock means aborting a process (a
  **victim**) or taking a resource away from it, which only works if its work can be rolled
  back.

## In practice

Database systems detect deadlocks between transactions this way: PostgreSQL checks for a
cycle in its lock wait graph after a transaction has waited `deadlock_timeout`, and aborts
one transaction with a "deadlock detected" error. MySQL's InnoDB and SQL Server keep a
wait-for graph and choose the cheapest transaction as the victim. The Linux kernel's
`lockdep` and Go's runtime ("all goroutines are asleep") detect deadlocks or deadlock risks
during development and testing. General-purpose operating systems mostly leave it to the
programs.
