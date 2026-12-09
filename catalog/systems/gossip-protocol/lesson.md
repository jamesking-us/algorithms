## The idea

How do you tell every machine in a large cluster about a change (a new member, a failed node, a
configuration update) without a central server that knows everyone? A **gossip** or **epidemic**
protocol spreads the news the way a rumour spreads: in each round, every node that knows it tells a
neighbour chosen at random. Nobody coordinates and nobody waits for anybody, yet the news reaches
everyone.

There are three ways to exchange it:

- **Push**: every informed node sends the rumour to `fanout` random neighbours a round.
- **Pull**: every uninformed node asks one random neighbour whether it has heard anything new.
- **Push-pull**: both at once.

In the **network** graph the rumour starts at A. A node that hears it this round is marked **Just
heard** and its value is the round it heard; from the next round on it is **Informed** and spreads
it too. The edge it heard along turns into a **Told** edge, so the told edges form a tree rooted at
A. Every flash on an edge is one random contact, useful or not. The **informed** chart counts the
nodes that know after each round. All the random choices come from the shared generator, so every
language makes the same ones.

## Why it works

While few nodes know, almost every contact reaches someone new, so the informed count roughly
doubles every round. Once most nodes know, most contacts are wasted on nodes that already knew, and
the last few take longest to find. The result is the S-shaped curve in the **informed** chart:
slow, then explosive, then slow again. On a well-connected network of n nodes push needs about
log₂ n + ln n rounds to reach everyone.

- **Push** on a 16-node mesh: 2 nodes after round 1, 7 after 6, 13 after 8, and all 16 after 10.
  The last rounds are spent looking for the last two nodes.
- **Push and pull**: the curve is 1, 3, 6, 11, 15, 16, done in 5 rounds. Pull is what speeds up
  the end: when most nodes know, an uninformed node that asks almost certainly finds the rumour,
  while a pushing node almost certainly wastes its message. Push is best early, pull is best late.
- **Rumour mongering**: each node pushes to 2 neighbours a round, but when it tells someone who
  already knew, it loses interest with probability 1/2 and stops (**Lost interest**). The rumour
  reaches 11 nodes in 4 rounds, then everyone stops talking and 4 nodes never hear it. Losing
  interest saves messages, at the price of a few nodes that miss out; real systems pair it with an
  occasional full exchange (anti-entropy) to catch them.
- **A ring**: each node has only two neighbours, so the rumour can only creep outwards from A in
  both directions, at most one hop each way per round. 16 nodes need at least 8 rounds, and with
  random choices sometimes going back the way it came, it takes 14. Gossip is fast only on
  networks where every node has many neighbours.

## Cost

Push costs `fanout` messages per informed node per round, O(n log n) messages in total to inform
n nodes with fanout 1, and every message is small. No node needs more than a list of some of its
peers. The number of rounds is O(log n) on a complete or random graph and grows with the diameter
on sparse graphs such as a ring, where it is O(n).

## Pitfalls

- **Assuming a deadline.** Gossip spreads information with high probability in O(log n) rounds, not
  with certainty in a fixed number. A node can be unlucky for many rounds in a row.
- **Stopping too early.** Rumour mongering ends with a few uninformed nodes, as **Rumour
  mongering** shows. The fewer messages a node sends before it gives up, the more nodes it misses.
- **Telling one's own source.** A node that picks the neighbour it heard from wastes a contact.
  Real implementations often avoid recently contacted peers.
- **Sparse or partitioned networks.** On a ring or a path the rumour moves one hop per round, and
  across a partition it never arrives at all.

## In practice

Gossip came from Demers and colleagues at Xerox PARC in 1987, who used it to keep replicated
databases consistent. Today Cassandra and ScyllaDB gossip cluster membership and node state every
second, Consul and Serf use the SWIM protocol to spread failure reports, Amazon's Dynamo gossiped
its membership ring, and Bitcoin and Ethereum nodes relay transactions and blocks to random peers in
the same way. Gossip is attractive because it needs no leader, tolerates failed nodes and lost
messages, and puts an equal, small load on every node.
