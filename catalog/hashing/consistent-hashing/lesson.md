## The idea

Spread keys over several servers and the obvious rule is `server = hash(key) mod servers`.
It works until the number of servers changes. Go from three servers to four and the
remainder of almost every hash changes, so almost every key now belongs somewhere else: a
cache loses nearly everything it held, a storage cluster copies nearly all its data.

**Consistent hashing** makes the answer depend on the *positions* of the servers instead of
their number. Picture the hash values bent into a **ring**; here it has 64 positions,
numbered clockwise from 0 at the top. Each server is hashed to a position on the ring and so
is each key, with the same hash function. A key belongs to **the first server at or after
its position, going clockwise**, wrapping past the top if need be.

On screen the servers are the diamonds and the keys are the dots, each dot in the colour of
the server that holds it. In **Three servers and eight keys**, A lands at 21, B at 8 and C at
14. `fly` hashes to 16, so it goes on to A; `cow` at 11 stops at C; `duck` at 51 finds no
server before the top of the ring and carries on round to B.

That clockwise search is not done by walking. The bars are the array `points`: the
positions of the servers, kept sorted. Finding a key's server is a **binary search** for
the first point that is not less than the key's position, and if the search runs off the
end of the array, the answer is the first point. The pointer `found` marks it.

## Why it works

A server owns the arc of the ring that ends at its point and begins just after the point
before it. Adding or removing a point changes exactly one arc boundary.

- **A server joins.** In **A server joins**, D lands at 35, between A at 21 and B at 8. The
  highlighted arc from 21 to 35 used to belong to B, the next point round; now it is D's.
  The keys on it, `wolf`, `eel` and `deer`, move from B to D: 3 of 10. Every other key has
  the same first server after it as before, so nothing else moves. The closing caption
  compares: under `hash mod servers`, going from 3 to 4 servers would have moved all 10.
- **A server leaves.** In **A server leaves**, B is removed and its five keys go on round to
  the next point, C. No key held by A or D is touched.

With n servers at random positions, a new server takes over one arc, about 1/n of the ring
on average. So about 1/n of the keys move, which is the least that could: the new server
has to get its share from somewhere.

## Cost

| | Time |
|---|---|
| Find a key's server | O(log p) for p server points: one binary search |
| Add or remove a server point | O(p) to keep the array sorted, plus the keys that move |
| Keys that move when one of n servers changes | about 1/n of them (nearly all under `mod`) |
| Space | O(p) for the ring |

The ring itself is tiny and every client can hold a copy, so finding a server needs no
central directory and no network hop.

## Pitfalls

- **One point per server gives uneven load.** Random positions do not come out evenly spaced.
  In **One point for each server** the three servers happen to land within a quarter of the
  ring, so B owns 51 of the 64 positions and ends with 9 of the 12 keys while C holds 1.
  The table `load` counts them.
- **The cure is virtual nodes.** Put each server on the ring at several points (hash `A_1`,
  `A_2`, `A_3`…). **The same servers at three points each** stores the same twelve keys and
  ends with 4, 4 and 4. More points per server, more even: real systems use tens to
  hundreds. The cost is a longer `points` array.
- **A leaving server dumps its load on its neighbour.** With one point each, all five of B's
  keys landed on C, which may then fail in its turn. With virtual nodes the orphans are
  shared out: at the end of the virtual-nodes input A leaves and its four keys go two to B
  and two to C.
- **A weak hash.** Names that differ in one letter, such as `A_1` and `A_2`, must not land
  side by side, or the virtual nodes of one server bunch together. The `hash_of` here ends
  by scrambling its bits for that reason.
- **Two points at one position.** On a ring this small it happens; the code moves the later
  arrival on to the next free position. On a real 64-bit ring collisions are ignored or
  broken by comparing server names.
- **Forgetting the wrap.** A key after the last point belongs to the first point. The binary
  search returns "one past the end" for it, and that must become index 0.

## In practice

Consistent hashing was introduced for web caches at Akamai and is how Amazon's Dynamo,
Apache Cassandra and Riak decide which nodes hold a key, how memcached clients (the
"ketama" scheme) choose a server, and how many load balancers pin a session to a backend.
Stores that keep several copies of a key put them on the next few *distinct* servers round
the ring.

There are other ways to get the same property. Rendezvous (highest random weight) hashing
scores every server against the key and takes the best, with no ring to maintain. Jump
consistent hashing computes a bucket number in a few lines and no memory, but only allows
servers to be added or removed at the end. Bounded-load variants cap how far above average
any server may go. All of them keep the promise that `mod` breaks: change one server, move
only that server's share.
