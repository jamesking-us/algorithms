## The idea

Counting in binary from 3 to 4 changes three bits at once: `011` becomes `100`. A Gray code
is an order of all `2ⁿ` bit patterns in which each pattern differs from the one before it in
exactly one bit.

The reflected Gray code is built by recursion on the number of bits. The code for `n − 1`
bits fills the top half of the table. The bottom half is the same list in reverse order, a
mirror image. Then one more bit is put in front: 0 for every row of the top half, 1 for every
row of the bottom half.

In the table, the call stack shows `gray(bits)` going down to 0 bits and then building on
the way back up. On each return the rows of the bottom half are copied from the top half in
mirror order, and then the new column on the left is filled with 0s and 1s.

Once the table is full, the last two columns check it. `code` is the row's bits read as a
binary number. `xor` is `i XOR (i >> 1)` for row `i`, a direct formula for the `i`th Gray
code. The two columns agree on every row. In each row the one bit that differs from the row
above is highlighted.

## Why it works

Suppose the list for `n − 1` bits changes one bit per step. In the top half nothing has
changed but a leading 0, so it still changes one bit per step. The bottom half is the same
list backwards with a leading 1, and a list read backwards still changes one bit per step.
That leaves the seam between the halves. The last row of the top half and the first row of
the bottom half are copies of the same `n − 1` bits, so they differ only in the leading bit.

The same mirror argument gives the formula. Bit `j` of the code is bit `j` of `i` XOR bit
`j + 1` of `i`. Going from `i` to `i + 1` flips a run of trailing 1s and one 0. Each pair of
neighbouring bits in that run changes together, so their XOR stays the same. Only the pair at
the top of the run changes, so only one bit of the code flips.

The list is also cyclic. The last row is `1` followed by zeros and the first row is all
zeros, so they too differ in one bit.

## Cost

The table has `2ⁿ` rows of `n` bits, so building it takes `n · 2ⁿ` writes, and the recursion
is only `n + 1` calls deep. **Two bits** fills 4 rows, **Three bits** 8 and **Four bits** 16.
With the formula, any single code costs one shift and one XOR, without building the list.

Decoding goes the other way. The index is the XOR of the code with every right shift of
itself: `i = g ^ (g >> 1) ^ (g >> 2) ^ ...`. That takes `log n` steps if the shifts double
each time.

## Pitfalls

- **Copying the top half in the same order** instead of reversed. The seam then changes
  more than one bit: with three bits, `010` is followed by `100`.
- **Mixing up the code and its index.** `i ^ (i >> 1)` gives the code for index `i`, but
  turning a code back into its index needs the whole chain of shifts, not one.
- **Bit order.** The leading bit added by the recursion is the most significant one. Putting
  it on the right gives a valid Gray code, but a different one from the formula.
- **Many Gray codes exist.** Many other orders also change one bit per step, for example
  ones that flip the bits in a different order. Only the reflected code matches `i ^ (i >> 1)`.

## In practice

Rotary and linear encoders print a Gray code on the disk or strip, so that a reading taken
during a change is off by at most one step instead of jumping wildly. Asynchronous FIFOs pass
their read and write pointers between clock domains in Gray code for the same reason: a
pointer caught mid-change is still a valid neighbouring value. Karnaugh maps order their rows
and columns in Gray code so that neighbouring cells differ in one variable. The bit that
changes at step `i` is the lowest set bit of `i`, which is also the disk moved at step `i` in
the [Tower of Hanoi](../tower-of-hanoi/).
