## The idea

A hash table that lives on disk cannot afford to rehash everything when it grows: that would
mean reading and writing every page of the file. **Extendible hashing** grows one page at a
time, and the only thing that ever doubles is a small array of pointers held in memory.

There are two structures on screen. The **directory**, on top, has 2^g slots, where g is the
**global depth** shown in the variables panel. Each slot holds a pointer to a page: `A: 1`
in slot 0 means "page A, whose **local depth** is 1". The **pages** below hold the keys, two
to a page in these inputs. A key goes to the slot named by the last g bits of its hash; to
keep those bits easy to read, the hash of a key here is the key itself, and the panel spells
it out: `6 = 110, last 2 bits 10 -> slot 2`.

Several slots may point to the same page. A page of local depth d is shared by every slot
that agrees with it in its last d bits, so it receives exactly the keys that agree in those d
bits. In **A full page whose local depth equals the global depth**, the directory starts with
two slots, one for even keys (page A) and one for odd keys (page B).

When a key arrives at a full page, the page **splits** on one more bit (bits are counted from
0 at the right, so a page of local depth d splits on bit d). Keys whose next bit is
1 move to a fresh page, both pages get local depth d + 1, and the slots that pointed to the
old page are shared out between the two. There are two cases.

- **The page's local depth equals the global depth.** Only one slot points to it, so there is
  no slot to give the new page. The directory **doubles** first: slot s + 2^g gets a copy of
  slot s's pointer, which costs no page reads at all. That is what happens when 6 arrives at
  page A, which holds 4 and 12: four slots now, then page C takes the slots whose bit 1 is
  set. 4 = 100 and 12 = 1100 both have bit 1 clear, so neither moves, and 6 = 110 lands in C.
- **The page's local depth is less than the global depth.** Several slots point to it, and
  the split just repoints half of them. In **A page shared by two slots splits**, page B has
  local depth 1 and is shared by slots 1 and 3 after the first doubling. When 5 arrives, B
  splits: 3 = 11 moves to page D, slot 3 is repointed to D, and the directory stays at four
  slots.

## Why it works

The invariant is: **slot s points to the page that holds every key whose last g bits are s,
and a page of local depth d is pointed to by exactly the 2^(g - d) slots that agree in their
last d bits.** Lookups rely on it: hash, take g bits, follow one pointer, read one page.

A split keeps it. The keys of a page of depth d agree in their last d bits; bit d divides them
into two groups, and the slots pointing to the page divide the same way by their bit d. A
doubling keeps it too, since slots s and s + 2^g agree in their last g bits and so belong to
the same page. Nothing else in the file is touched. Only the full page and the new page are
written.

## Cost

| | Page reads | Notes |
|---|---|---|
| Lookup | 1 | plus one directory slot, usually in memory |
| Insert | 1, or 2 writes on a split | a doubling copies 2^g pointers but touches no page |
| Space | n / (page size) pages, about 69% full on average | plus 2^g pointers |

That single page read for a lookup is the whole point. B-trees need a few reads per lookup;
extendible hashing needs one, provided the directory fits in memory.

## Pitfalls

- **Keys that share their last bits.** Splitting on one bit at a time cannot separate keys
  that agree in many low bits. In **Keys that agree in their last bits**, 0, 8 and 16 are
  000000, 001000 and 010000: adding 16 doubles the directory three times, from 2 slots to 16,
  and the first two splits move nothing. Then 32 agrees with 0 and 16 in its last four bits
  and cannot be placed without a fifth doubling, which this table refuses. A good hash
  function makes such keys rare; with real keys, never use the raw value as the hash.
- **Duplicates.** More copies of one key than a page can hold can never be separated by any
  number of splits. Real systems use overflow pages for them.
- **Forgetting to update every slot.** After a split, *all* the slots that pointed to the old
  page must be checked, not just the one the key came through.
- **Shrinking.** Deleting keys may leave two "buddy" pages that could merge, and a directory
  whose every page has local depth below g could halve. Both are optional and easy to get
  wrong; many systems never shrink.

## In practice

Extendible hashing was published by Fagin, Nievergelt, Pippenger and Strong in 1979 for
database files. Variants are used for hash indexes in database systems and file systems: the
directory structure is the same idea as a radix tree over the hash's bits, flattened into an
array. [Linear hashing](../linear-hashing/) is the other classic answer to the same problem,
growing without any directory at all.
