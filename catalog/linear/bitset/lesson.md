## The idea

A set of small non-negative integers, say from 0 to n − 1, can be stored as n bits: bit x is
1 when x is in the set. A **bitset** packs those bits into machine words. Testing, adding and
removing an element touch one bit. Combining two sets is better still: one bitwise
instruction on a pair of words handles every element in them at once, so union, intersection
and difference cost n / w operations for w-bit words.

On screen the table holds three sets, A, B and C, each as rows of words. Each row is one word:
its bits from the highest (7) on the left to the lowest (0) on the right, a filled cell for a
1, and then the word as a number under `value`. The element held by the cell in column b of
`A word 1` is 8 × 1 + b. The words here have 8 bits so that every bit fits on screen; real
machines use 64.

## Why it works

Element x lives in word `x / w`, at bit `x % w`, and `1 << (x % w)` is a word with only that
bit set: a **mask**.

- **Add** x: OR the word with the mask. That bit becomes 1 and no other changes.
- **Remove** x: AND the word with the inverted mask, which has every bit set except that one.
- **Contains** x: shift the word right by `x % w` and look at the lowest bit.

In **Add, remove and test: one bit of one word**, adding 13 to A reads `A word 1`, ORs in bit 5
(13 = 8 + 5) and writes the word back: its value goes from 2 to 34. Removing 4 clears bit 4 of
`A word 0`. Each test reads one word and looks at one bit, marked present or absent.

**Union, intersection, difference: a word at a time** combines A and B into C with one
operation per pair of words: `A | B` for the union, `A & B` for the intersection, and
`A & ~B` for the difference (in A and not in B). Each line of C is written with a single
instruction, whatever the number of elements in the words. With 64-bit words, the union of
two sets drawn from a million possible elements takes about 16,000 instructions.

**Counting: clear the lowest set bit until none is left** counts the elements with a classic
trick: `word & (word − 1)` is the word with its lowest 1 turned off, because subtracting 1
turns that bit off and the 0s below it on, and the AND removes those again. The loop runs once
per element, not once per bit, and each bit is marked as it is counted.

## Cost

| Operation | Time |
|---|---|
| Add, remove, contains | O(1) |
| Union, intersection, difference | O(n / w) |
| Count | O(n / w) with a hardware population count; O(elements) with the loop here |
| Visit every element | O(n / w + elements) |

Space is n / w words, whatever the number of elements: one bit for each possible element. A
set of 3 elements out of a million still takes 125 KB, so a sparse set is better kept as a
sorted array or a hash set.

## Pitfalls

- **Signed shifts.** In C, C++, C#, Go, Java, Rust and TypeScript, shifting a 1 into the sign bit
  of a signed integer, or right-shifting a negative word, behaves in ways that surprise. Use
  unsigned words (`uint64_t`, `ulong`, `uint64` in Go, `u64` in Rust) or the `>>>` of Java and
  TypeScript.
- **Shifting by the word size or more.** `1 << 64` on a 64-bit word is undefined in C and C++, and
  in Java and C# the shift count wraps around. TypeScript's shifts work on 32 bits and wrap the
  count the same way; Go gives 0, and Rust panics in a debug build. Compute `x % w` first.
- **Elements outside the universe.** A bitset has a fixed size. Check the range, or grow the word
  array as Java's `BitSet` does.
- **Forgetting the extra bits.** If n is not a multiple of w, the last word has bits that stand
  for no element. Operations such as complement must keep them 0, or counts go wrong.

## In practice

Bitsets are everywhere a set of small integers is used heavily: register allocation and
data-flow analysis in compilers, free-block maps in file systems, Bloom filters, chess engines
(one 64-bit word per kind of piece, one bit per square), and bitmap indexes in databases,
where compressed forms such as Roaring bitmaps handle sparse and dense stretches.

C++ has `std::bitset<N>` (fixed size) and `std::vector<bool>`, Java has `java.util.BitSet`, C#
has `System.Collections.BitArray`, and Python's integers serve as bitsets of any size. Every
modern processor counts the 1 bits of a word in one instruction (`std::popcount`,
`Long.bitCount`, `BitOperations.PopCount`, `int.bit_count`).
