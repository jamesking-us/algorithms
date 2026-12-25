## The idea

A sorted linked list is slow to search because the only way forward is one node at a
time. A skip list adds **express lanes**. Level 0 is the ordinary list and links every
node. Level 1 links only some of the nodes, level 2 fewer still. A search starts on the
top lane and runs along it until the next node would overshoot the key, then drops down
one lane and carries on from where it stands. Each lane skips over many nodes of the lane
below.

Which nodes are on which lanes is decided by **tossing a coin** when a node is made. Every
node is on level 0. Toss: heads, it is on level 1 as well, and toss again for level 2;
the first tails ends it. So about half the nodes reach level 1, a quarter reach level 2,
and so on. Nothing is ever rebalanced. The lanes are about right because the tosses are
fair, whatever order the keys arrive in.

On screen the list runs along the row, starting from a node marked *start* that holds no
key and begins every lane. Express lanes are the arches above it: the higher the arch,
the higher the level. The variable **level** shows which lane a search is on, and
**height** the number of levels the newest node was given. In **Build from nine keys**
the node 45 gets height 3 and becomes the only stop on the top lane.

## Inserting and removing

The search does a little more than find the key: on each lane it remembers the last node
before the key. An insert tosses for the new node's height and then, on each of its
lanes, splices it in after that remembered node, exactly as in an ordinary linked list:
the new node takes over the old link, and the node before points to the new one.

A removal is the reverse: on each lane where the remembered node points to the target,
it is pointed past it. See **Search and remove**.

## Why it works

Read a search backwards, from the key to the start. At each node the path either came
down from a higher lane, if the node has one, or came along the current lane. A node
reached on some lane continues up to the next lane with probability one half, by the coin
toss. So on each lane the backwards path takes two steps on average before it finds a
node that goes higher. There are about log₂ n lanes that matter, so a search takes about
2 log₂ n steps on average.

The important point is what the average is taken over. It is over the coin tosses, not
over the inputs: there is no bad order of keys, as **Keys in increasing order** shows.
An adversary who cannot see the coins cannot construct a slow case.

The tosses can still come out badly. In **Unlucky tosses: almost a plain list** nearly
every node gets height 1 and the search walks the bottom lane. With n nodes the chance of
anything like that falls off very quickly as n grows.

## Cost

| Operation | Expected | Worst case |
|---|---|---|
| Search | O(log n) | O(n) |
| Insert | O(log n) | O(n) |
| Remove | O(log n) | O(n) |

A node has two links on average (1 + ½ + ¼ + …), so the space is O(n). The number of
lanes is capped, here at four; a real one allows about log₂ of the largest size expected.

## Pitfalls

- **Forgetting the remembered nodes.** Insert and remove need the node before the key on
  every lane, not only on the bottom one. Searching again for each lane is wasteful.
- **Dropping a lane too early.** Move down only when the next node on this lane is past
  the key or missing; moving down sooner is still correct but throws the speed away.
- **Comparing with `<=` in the search.** The walk must stop before the key, so that the
  remembered nodes are its predecessors.
- **A new node taller than the list.** Its upper lanes start from the *start* node, and
  the number of lanes in use goes up.
- **Unlinking on lanes the node is not on.** A removal stops at the first lane where the
  remembered node does not point to the target.
- **A biased or predictable coin.** The guarantee rests on the tosses. If they can be
  predicted, an attacker can feed keys that make the list slow.

## In practice

Skip lists do the job of a balanced tree with much less code and no rotations, and they suit
concurrent use well, because an insert changes a few links one lane at a time rather than
restructuring a subtree. Java's `ConcurrentSkipListMap` is the standard example. Redis kept
its large sorted sets in one until version 8.12 (2026) moved them to a B+ tree. LevelDB and
RocksDB use one for the table of recent writes held in memory. They were introduced by William
Pugh in 1989 as a simpler alternative to balanced trees. Their costs are averages over random
choices, so where a hard upper limit on every operation matters, a red-black tree or a B-tree
is the safer choice.