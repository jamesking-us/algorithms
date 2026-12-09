## The idea

How many **different** items does a stream hold: different visitors, different search terms,
different addresses? The exact answer needs a set of everything seen so far, and its memory
grows with the answer. **HyperLogLog** gives an answer within a few percent from a fixed
handful of tiny counters, whatever the size of the stream.

It rests on one observation about coin tosses. Hash every item to a string of bits that look
random. Half of all hashes begin with a 1, a quarter with 01, an eighth with 001. Call the
position of the first 1 the **rank** of the hash. A rank of 10 turns up about once in a
thousand hashes, so *having seen* a rank of 10 suggests that about a thousand different
hashes have gone by. The largest rank seen is a rough count that fits in one small number.

One such number is far too rough, so the algorithm keeps **m registers** and shares the items
out among them. Here every item is hashed to 16 bits, shown in the variable `hash` in two
parts:

- the **first b bits** choose one of m = 2^b registers;
- the **rank** is the position of the first 1 among the remaining bits.

The register keeps the **largest rank** it has been sent. The bars are the array
`registers`, and the pointer `register` shows where the current item goes.

In **100 different items in 16 registers** the first item is 409 and its hash is
`1000 | 000011111001`: register 8, rank 5, so register 8 becomes 5. The fifth item, 411, is
sent to register 8 as well with rank 3, and changes nothing. After the first ten items the
caption says that only the items that raise a register are shown; the others are still
counted but skipped on screen.

## Why it works

**Duplicates cost nothing.** The same item has the same hash, so it goes to the same register
with the same rank, and a register that already holds that rank does not move. **Items seen
before change nothing** adds nine numbers and then the same nine again in another order, some
of them twice: no bar moves during the second pass and the estimate is 9 both times. It also
shows the price paid for the small memory. The item 33 is new when it arrives, but it lands
in register 2 with rank 1, below the 3 already there, and leaves no trace.

**From registers to a number.** A register holding M suggests about 2^M different items were
sent to it, and there are m registers. The estimate combines them with a **harmonic mean**:
`α × m × m / (2^-M[0] + 2^-M[1] + … + 2^-M[m-1])`.

The harmonic mean matters because the registers err in one direction: a single lucky hash
can push a register far too high. In the 16-register input the item 379 hashes to
`0011 | 000000000100`, a rank of 10 that only one hash in 512 reaches, and register 3 jumps
to 10. An ordinary mean of 2^M would be dominated by that 1024; in the sum above it
contributes 1/1024, almost nothing. The constant α (0.673 for 16 registers, 0.709 for 64)
removes a bias that remains. The sum is computed exactly: every term is a power of two.

**Few items: count the empty registers.** While many registers are still zero the formula is
far off; with nothing added at all it says α × m, which is 10.8 for 16 registers. So when the raw
estimate is at most 2.5 × m and some registers are zero, the algorithm uses the number V of
zero registers instead: n items thrown at m registers leave about m × e^(-n/m) of them empty,
which gives n ≈ m × ln(m / V). In **Four items: too few for the registers alone** the raw
estimate is 13, twelve registers are zero, and 16 × ln(16/12) = 4.6 is reported as 4.

**More registers, less error.** The typical error is about 1.04 / √m of the true count: 26%
for 16 registers, 13% for 64. The 16-register input ends at 132 for 100 different items,
thanks largely to that one rank of 10. **The same stream in 64 registers** ends with a raw
estimate of 113 and, since thirteen registers are still empty, a reported 102. One stream
proves little, and the next could come out the other way; over many streams four times the
registers halve the error.

## Cost

| | |
|---|---|
| Add an item | O(1): one hash, one register |
| Estimate | O(m): one pass over the registers |
| Space | m registers of a few bits each, fixed in advance |
| Typical error | about 1.04 / √m of the true count |

A register only has to hold a rank, a number no larger than the length of the hash, so five
or six bits are enough. That is where the name comes from: counting up to n takes registers
of about log log n bits.

## Pitfalls

- **A weak hash.** Everything assumes the bits behave like coin tosses. If the numbers
  1, 2, 3… were used as their own hashes, their leading bits would all be 0: every item
  would land in register 0 and the ranks would say nothing. The `hash_of` here multiplies
  and folds the bits several times; the tests check that each bit is 1 for about half of
  the first 4 096 numbers.
- **Too few registers.** With 16 the answer can be off by a quarter or more as a matter of
  course, as the input shows. Real uses start at a few thousand.
- **Skipping the small-range correction.** Without it a stream of four items is reported
  as 13.
- **Hashes that are too short.** With 16 bits there are only 65 536 different hashes, so
  this page cannot count beyond a few tens of thousands: different items start to share a
  hash. Real implementations hash to 64 bits.
- **Expecting an exact answer, or the items back.** The registers cannot say whether a
  given item was seen, and items cannot be removed: a register does not know which item
  set it.
- **Combining sketches of different shapes.** Two sketches can be merged only if they use
  the same hash function and the same number of registers.

## In practice

HyperLogLog (Flajolet, Fusy, Gandouet and Meunier, 2007) is the standard way to count
distinct things at scale. Redis's `PFADD` and `PFCOUNT` keep 16 384 registers in 12 kilobytes
for a typical error of 0.81%, and the "approximate count distinct" functions of BigQuery,
Presto, Spark, Redshift and PostgreSQL extensions are variants of it.

Its most useful property is that sketches **merge**: take the larger of each pair of
registers and the result is exactly the sketch of the two streams together. Daily sketches
can be combined into a monthly count of distinct users without touching the data again, and
a count can be split over many machines.

Later versions refine the estimate rather than the registers. HyperLogLog++ (Google) uses
64-bit hashes, a correction table where the raw estimate and the count of empty registers
meet, and a compact form for sketches that are still nearly empty. For whether an item was
seen at all, see the [Bloom filter](../bloom-filter/); for how often each item occurs, the
[Count-Min sketch](../count-min-sketch/).
