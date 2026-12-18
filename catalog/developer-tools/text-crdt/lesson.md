## The idea

Several people, or several agents, edit the same text at the same time, each on their own
copy, a **replica**. There is no lock, and no server that decides whose edit came first.
Edits are sent to the other replicas and may arrive late, or in a different order at each.
A **CRDT** (conflict-free replicated data type) is a data structure designed so that all
replicas end up identical anyway, once they have all received the same edits.

The difficulty is that positions do not survive concurrent editing. "Insert at position 3"
means something different on a replica where someone has already inserted at position 1.
The design shown, a **replicated growable array**, never uses positions. Every character
gets a permanent **identity** when it is typed: a counter and the name of the replica,
such as `A3`. An insertion says "put this new character after the character with identity
X". A deletion says "delete the character with identity X", and the character is not
removed but hidden, as a **tombstone**, so that other edits can still refer to it.

Each replica is drawn as a linked list starting at a marker `^`, with every character's
identity beneath it. The `operations` table has one row per edit and a column per
replica: "made" where the edit was typed, "..." while it is on its way to the other
replica, "ok" once applied there, and "wait" if it arrived before the character it refers
to. `A reads` and `B reads` show the visible text of each replica, without tombstones.

The data structure is real. The network is a stand-in: the two replicas live in one program,
and the input lists when each operation is delivered. Real implementations also avoid the
linear scans used here.

## Why it works

Two rules make the order of arrival irrelevant. First, when several characters have been
inserted after the same character, they are ordered by identity, larger first. A replica
inserting a new character walks past any larger identities before placing it, and so every
replica puts the same characters in the same order. Second, a replica's counter always
moves past every counter it has seen, so a character typed later, with knowledge of
earlier ones, has a larger identity than they do. Deleting only sets a flag, which gives the
same result whenever it happens.

- **same-position**: both replicas type two characters just after `(`. A types `xy` and B
  types `12`. Each sees only its own until delivery. Both end with `(12xy)`: B's
  identities are larger, so its run goes first, and the two runs are not interleaved.
- **insert-after-deleted**: A deletes `b` while B types `X` after `b`. When B's insertion
  reaches A, the `b` is still in A's list as a tombstone and anchors the `X`. Both read
  `aXc`.
- **out-of-order**: A types `a`, types `y` after it, then deletes the `a`. B receives the
  second and third operations first. Both refer to `A3`, which B has never seen, so they
  wait. When the first arrives, all three are applied. Both read `oky`.
- **same-fix-twice**: the text is `helo` and both replicas fix it by inserting an `l`. The
  two insertions are different operations with different identities, both are kept, and
  both replicas read `helllo`. They agree with each other. Neither author wanted that text.

## Cost

As written, each operation scans the list to find an identity, O(n). Real implementations
keep an index from identity to position and store runs of characters typed together as one
block, which makes an operation logarithmic or better. The lasting cost is space: every
character ever typed stays in the list, deleted or not, with its identity. A document that
has been edited heavily is much larger than its visible text.

## Pitfalls

- **Agreement is not intent.** **same-fix-twice** converges on a wrong word. The same
  happens with code: two agents each add the same import, or one renames a function while
  the other adds a call to the old name. The replicas end identical, and the program is
  broken. A CRDT removes the need for a lock; it does not remove **semantic conflicts**,
  and the merged text still has to be compiled, tested and reviewed.
- **Operations need their anchors.** An edit applied before the character it refers to has
  nowhere to go. Either the network delivers in causal order, or the replica holds edits
  back, as in **out-of-order**.
- **Tombstones are hard to remove.** A tombstone can be discarded only when every replica
  is known to have seen the deletion, which needs coordination the design otherwise avoids.
- **Identities must be unique.** Two replicas that share a name, or a replica that restarts
  and reuses a counter, create two characters with one identity and the replicas diverge.
- **Interleaving depends on the design.** In **same-position** the two runs stay whole,
  which this design ensures for text typed left to right. Some other designs can mix two
  people's words letter by letter in certain cases.

## In practice

The replicated growable array was published by Roh and others in 2011. It and its relatives
are used in collaborative editors and in applications that must keep working offline and
synchronise later. The older alternative, operational transformation, rewrites positions as
edits pass each other and usually relies on a central server. For coding agents, a CRDT lets
several agents and a person change one file at once without taking turns: each agent's edit
is anchored to characters, not line numbers, so it lands in the right place even if the
file has changed since the agent read it. Compare the three-way merge, which combines
finished work after the fact and reports conflicts instead of always producing a text.
Either way the combined text is a proposal, and the checks that follow decide whether it is
right.
