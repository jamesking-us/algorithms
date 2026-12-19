## The idea

Two people type into the same document at the same moment. Each sees their own keystroke at
once, and the other's a moment later. Both copies have to end up the same, and each edit
has to land where its author meant it.

In **operational transformation** an edit travels as an operation that says where it acts:
*insert `l` at position 3*, or *delete the character at position 6*. A position is only
right for the text the operation was made on. If the other person's insertion arrives
first and sits before position 6, the character meant is now at 7. So before an operation
is applied to a copy that has already taken a concurrent one, it is **transformed** against
it:

- against an insertion at or before its position, shift right by one;
- against a deletion before its position, shift left by one;
- against anything after it, leave it alone;
- two insertions at the same position are the exception: the lower client's goes first, on
  every copy;
- two deletions of the same character: the second has nothing left to do.

A server puts all operations in one order. Each round here, clients A and B each make one
operation on the same text. The server applies A's, then B's transformed against A's, and
sends each client the other's operation. Client A is in the state the server was in, so it
applies the same transformed operation. Client B has already applied its own, so it
applies A's transformed against B's.

The three strips are the copies at `client A`, the `server` and `client B`. The table has a
row for each operation and shows the position at which it acted on the server and on the
other client, marked where transformation changed it. `phase` says which step of the round
is running.

The transformation rules and the order of application are the real mechanism for
single-character edits. The network is a stand-in: all three copies live in one program and
messages arrive instantly and in order. And a round is one operation against one. A real
client can be several operations ahead of what it has heard, and each incoming operation
is then transformed against all of them in turn.

## Why it works

The rules are built to satisfy one property. Take two operations a and b made on the same
text. Applying a and then b-transformed-against-a must give the same text as applying b and
then a-transformed-against-b. The server and client A take the first route and client B
takes the second, so they agree after every round. Because the server fixes one order for
everybody, this property is all that is needed.

- **different-positions**: A inserts at 3 and B at 6 in `helo wrld`. At the server and at
  A, B's insertion is shifted to 7. At B, A's needs no change, since 3 is before 6. All
  three read `hello world`.
- **same-position**: both insert at position 1. Without a rule, each copy would put the
  arriving letter first and they would differ. The client id breaks the tie the same way
  everywhere.
- **insert-against-delete**: A deletes before B's insertion, so the insertion moves left.
  Then both delete the same character: it is deleted once, and the table shows `none`
  where the second deletion was cancelled.
- **untransformed**: the first input with transformation switched off. B's insertion is
  applied at 6 on copies where A's letter has already pushed the text along. A and the
  server read `hello owrld`; B reads `hello world`.

## Cost

Transforming one operation against another is a few comparisons. An operation that arrives
after k concurrent ones is transformed against each, so it costs O(k), and k is small as
long as messages keep flowing. The documents stay plain text with nothing stored per
character, and an operation is a few bytes. The real cost is in the design: every pair of
operation kinds needs its own rule, so a system with k kinds has k² cases to get right.

## Pitfalls

- **Every copy must break ties the same way.** If one client's rule differed, the copies
  would diverge only when two people type at the same spot, which tests rarely do.
- **Converging is not the same as meaning.** Two words typed at one position can come out
  interleaved letter by letter. All copies agree, and nobody wanted the result.
- **Without a central order, more is required.** When clients exchange operations directly,
  a second, harder property must hold for three concurrent operations, and several
  published sets of rules turned out not to have it.
- **Rich operations multiply the cases.** Moving a block, formatting a range or undoing an
  edit each has to be transformed against every other kind.
- **A stale position still applies to something.** In **untransformed** nothing fails; the
  letter simply lands in the wrong place. Here a position past the end of a copy is
  treated as the end, where a real editor would more likely raise an error.

## In practice

Ellis and Gibbs introduced the idea in 1989. The server-ordered form shown here follows the
Jupiter collaboration system of Nichols, Curtis, Dixon and Lamping, and it is how most
browser-based collaborative editors have worked since. The alternative is a
[text CRDT](../text-crdt/): give every character a permanent identity and express edits
relative to identities, so that operations can be applied in any order with no
transformation and no server. That costs extra data for every character ever typed, where
transformation keeps the document plain and puts the difficulty into the rules. Coding
agents meet the same problem whenever they edit a file someone else is changing. An edit
planned as "replace the text at line 40" against a version read a few seconds ago is an
operation with a stale position. Editors that let an agent and a person work in one buffer
transform the agent's edits against the person's keystrokes, or make the agent read the
file again before it writes.
