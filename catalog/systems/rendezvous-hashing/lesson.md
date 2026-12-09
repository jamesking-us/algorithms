## The idea

A cluster of servers has to agree on which server stores each key, without a central table and
with as little movement as possible when servers come and go. **Rendezvous hashing**, or
**highest random weight** hashing (Thaler and Ravishankar, 1996), does it with one rule: hash
each key together with each server's name, and give the key to the server with the highest
result.

The `scores` table has a row for each key and a column for each server; a cell is the hash of
`key@server`, reduced to 0..999 so it is easy to read. The highlighted cell in each row is the
key's owner, and the `servers` buckets list the keys each server holds. A column struck out is a
server that has left.

## Why it works

Every client computes the same scores, so every client finds the same owner, with no
coordination. The score of a key on a server depends only on that key and that server, not on
which other servers exist. That is the whole argument for minimal movement:

- When a server **leaves**, the order of the remaining scores in each row is unchanged. Only
  rows whose highest score was in the departed column change owner, and each such key goes to
  its runner-up. In **Server leaves**, `A` held `bee` and `emu`; they move to `B`, their second
  highest, and the other six keys stay put.
- When a server **joins**, each row gains one new score. A key moves only if the new score beats
  its present owner's, and then it moves to the new server. In **Server joins**, `E` scores
  highest on `fox`, `elk` and `bee` and takes exactly those three.
- In **Leave and return**, `C` leaves and its one key, `ant`, goes to `B`; when `C` returns, `ant`
  comes back. The placement depends only on which servers are up, never on history.

The notes compare this with the naive `hash(key) mod servers`, under which changing the number
of servers moves almost every key.

## Cost

A lookup computes one hash per server and takes the maximum: O(s) for s servers, with no extra
memory at all. Consistent hashing finds the owner in O(log s) with a binary search on a ring,
but needs the ring in memory and many virtual nodes per server to spread the load evenly;
rendezvous hashing spreads keys evenly with no tuning, because each key's winner is equally
likely to be any server. For large clusters the O(s) can be cut to O(log s) by arranging servers
in a tree and hashing level by level (skeleton-based rendezvous hashing).

## Pitfalls

- **A weak hash.** If `key@server` hashes are correlated across servers, some servers win far
  more often than others. The hash must mix every character thoroughly, as this one does.
- **Ties.** With full 32- or 64-bit scores ties are rare, but they must still be broken the same
  way by every client; here the earlier server wins.
- **Weighted servers.** Giving a bigger server more keys is not done by scaling the hash. The
  standard method scores `-weight / ln(h)` for a hash `h` uniform in (0, 1).
- **Replication.** To keep k copies, take the k highest scores rather than inventing extra
  servers; when one of them fails, its replacement is the next in the same ranking.

## In practice

Apache Ignite uses rendezvous hashing to choose the nodes that hold each partition, and
GitHub's load balancer uses it to choose the servers for each connection. Microsoft's Cache
Array Routing Protocol, which spreads requests over a group of proxy caches, was an early use.
It is often preferred to consistent hashing when the number of servers is small to moderate,
where computing every score is cheap.
