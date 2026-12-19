## The idea

A hash set answers "is this key here?". A **hash map**, also called a dictionary, keeps a
**value** with every key and answers "what is stored under this key?". It is the same table:
each entry simply carries two things instead of one.

Here the keys are words and the values are counts, and the map is used for its classic job:
counting how often each word of a sentence occurs. On screen an entry reads `the: 3`.

A word is not a number, so the first step is a **hash function** that turns it into one, its
**hash code**. This one starts from 0 and, for each letter in turn, multiplies by 31 and adds
the letter's character code, keeping the lowest 31 bits. The Variables panel shows the result
and what becomes of it: `cat: 98262 mod 8 = 6` means the hash code of "cat" is 98262, and its
remainder after dividing by the 8 buckets sends it to bucket 6.

## Why it works

The entry for a word can only be in the bucket its hash code names, and there is never more
than one entry for a word. So both operations look at a single chain:

- **Increment:** search the chain. If the word has an entry, add one to its value: watch the
  count change in place. If not, append a new entry with the count 1.
- **Get:** search the chain and return the value, or report that there is no entry.

This relies on the hash function giving the same code for the same word every time, and it
is fast only if different words usually get different buckets. **Anagrams** shows why the
function multiplies as it goes: each position gets a different weight, so "tea", "eat" and
"ate" have different codes although they are made of the same letters. A function that only
added the letters up would send every anagram of a word to the same bucket.

**Entries here are compared by hash code alone**, and the word on screen is only a label.
That is a shortcut. With this function no two words of up to five lowercase letters share a
code, but there are more seven-letter words than 31-bit numbers, so some words must. A real
map stores the key itself in the entry and, when two hash codes are equal, compares the
keys before deciding it has found the right entry. Without that, two different words with
one code would be counted as the same word.

## Cost

| Operation | Average | Worst case |
|---|---|---|
| Get, increment | O(1) | O(n) |
| Counting the n words of a text | O(n) | O(n²) |

Hashing reads every letter, so "constant" here means a constant number of steps per letter
of the key, whatever the number of entries.

The worst case is every word in one bucket. **Collisions** shows it in miniature: "a",
"dog", "ran" and "fox" all leave remainder 6 when their hash codes are divided by 7. Looking
up "cow", which was never counted, compares it with all four before giving up.

This map keeps the number of buckets it was given, so its chains lengthen as words are
added. A real map grows and rehashes, exactly as in separate chaining.

## Pitfalls

- **Comparing hash codes instead of keys.** Equal keys always have equal codes, but equal
  codes do not mean equal keys.
- **A hash function that ignores part of the key**, or the order of its parts. Keys that
  differ only in what was ignored all collide.
- **Arithmetic that overflows.** Multiplying by 31 soon exceeds 32 bits, and languages
  disagree about what happens then: Python's integers just grow, Java's wrap round, and in
  C++ overflowing a signed integer is undefined. This code computes in 64 bits (TypeScript
  in doubles, which are exact at this size) and masks the result to 31 bits after every step,
  so all eight versions agree.
- **Confusing "no entry" with "zero".** `get` reports a missing word differently from a
  word whose count happens to be 0.
- **Changing a key that is in the map.** Its hash code changes and the entry is stranded.
- **Relying on order.** Entries come out in bucket order, which means nothing and changes
  when the table grows.

## In practice

Seven of the eight languages have this structure built in: Python's `dict`, C++'s
`std::unordered_map`, C#'s `Dictionary<TKey, TValue>`, Java's `HashMap`, TypeScript's (that
is, JavaScript's) `Map`, Go's `map` and Rust's `HashMap` in `std::collections`. C's standard
library has none, so C programs write their own or use a library. All of them compare keys,
not just hash codes. Python's `dict` and JavaScript's `Map` also remember the order in which
keys were inserted; `std::unordered_map`, Java's and Rust's `HashMap` and Go's `map` promise
no order at all.

Java's `String.hashCode` is this same polynomial with the multiplier 31, wrapping in 32
bits. Python deliberately hashes strings differently in every run of a program, so that
nobody can prepare keys that all collide.

Counting is common enough to have shortcuts: `collections.Counter` in Python,
`counts[word]++` in C++, and `counts.merge(word, 1, Integer::sum)` in Java.
