## The idea

A **sparse set** stores a set of small integers, 0 to u − 1, in two arrays of length u:

- **dense** lists the members, packed at the front in no particular order. The first n entries
  are the set; the rest is drawn empty on screen.
- **sparse** says where each member is in dense: if x is a member, `dense[sparse[x]] == x`.

Nothing is ever initialised. Both arrays start full of whatever the memory held before, shown
here as random values. The membership test does not care, because it checks the two arrays
against each other:

    x is a member  exactly when  sparse[x] < n  and  dense[sparse[x]] == x

The pointer **x** marks the entry read in sparse, **i** the entry it points to in dense, and
the Variables panel spells out the **check**.

## Why it works

The invariant is: for every position i below n, `sparse[dense[i]] == i`. Members and the first
n slots of dense are in one-to-one correspondence, and sparse records the way back.

- If x is a member, it is `dense[i]` for some i < n, and the invariant gives `sparse[x] == i`,
  so both tests pass.
- If x is not a member, `sparse[x]` is garbage. Either it is at least n, and the first test
  fails, or it is some i below n. Then `dense[i]` is a member, and it is not x, so the second
  test fails. Garbage cannot pass both, because a slot below n can only vouch for the one value
  it holds.

**Insert and test membership** shows both failures on random memory: `sparse[6] = 7` fails the
first test outright, while `sparse[9] = 0` and `sparse[5] = 0` pass it and are then caught,
because `dense[0]` holds 4.

**Insert** writes x at `dense[n]`, points `sparse[x]` at it, and increments n. **Remove** keeps
the front packed: the last member moves into the gap, and its sparse entry is updated. In
**Remove: the last member moves into the gap**, removing 9 from position 1 moves 0 there. The
entry `sparse[9] = 1` is left behind; it now points at a slot that holds 0, so 9 correctly
tests as absent.

**Clear** sets n to 0 and does nothing else. In **Clear in one step**, every old entry is still
in sparse afterwards, yet `sparse[8] = 1` fails the first test, and after 6 is inserted again,
`sparse[3] = 0` passes the first test but meets 6 in `dense[0]`.

## Cost

| Operation | Time |
|---|---|
| Insert, remove, membership test | O(1) |
| Clear | O(1) |
| List the members | O(n), not O(u) |
| Space | two arrays of u integers |

Compare a **bitset** over the same universe: membership is also O(1) and it uses u bits instead
of 2u integers, but clearing it and listing its members both cost O(u). A sparse set wins when
the set is small relative to the universe and is cleared or iterated often.

## Pitfalls

- **Only one of the two tests.** `sparse[x] < n` alone accepts garbage below n;
  `dense[sparse[x]] == x` alone reads dense out of range or meets an old copy of x beyond n.
- **Remove without moving the last member.** The members must stay packed at the front, or n
  no longer counts them and the first test breaks.
- **Updating sparse for the wrong value.** After moving the last member into position i, it is
  that member's entry, `sparse[last]`, that must become i.
- **Removing the last member itself.** The move is a copy onto itself; it must still work.
- **Reading uninitialised memory.** The algorithm is correct on garbage, but some languages and
  checkers object to reading it; allocate with a cheap fill or a calloc-like call if that matters.

## In practice

The structure is due to Briggs and Torczon (1993), who used it for sets of registers in a
compiler, where sets are cleared constantly and an O(u) clear would dominate. It appears in
register allocators, in entity-component systems for games (the dense array is the list of
entities that have a component, iterated every frame), in constraint solvers, and anywhere a
set of small integer ids is built up and thrown away again and again. The original motivation,
memory that need not be initialised, matters less than the O(1) clear and the packed, fast
iteration.
