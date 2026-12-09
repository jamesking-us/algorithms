## The idea

Sort the numbers one digit at a time, starting with the **last** digit. First reorder them by
their ones digit, then by their tens digit, then by their hundreds digit. Each pass must
keep numbers with the same digit in the order they already have. After the pass for the
leading digit the numbers are sorted.

Each pass is a counting sort on one digit: count how often each digit occurs, turn the
counts into the starting position of each digit's block, place every number into `output`,
copy `output` back, and clear the counts for the next pass.

The Variables panel shows `place`: 1 for the ones digit, 10 for the tens, 100 for the
hundreds. `count` has ten entries, one per digit. Bars placed into `output` during the
current pass are blue. The height of a bar shows the whole number, so read the digits from
the labels above the bars.

## Why it works

After the pass for `place`, the array is sorted by the digits from that place down, as if
the higher digits were not there. Take two numbers after the tens pass. If their tens digits
differ, the pass put them in the right order. If they are the same, the pass left them as
they were, and the ones pass had already ordered them. The same argument carries every
later pass.

This is why each pass must be **stable**, and why it starts from the last digit: the most
important digit has to have the final say.

## Cost

With `n` numbers of at most `d` digits in base `b`: `d` passes, each `O(n + b)`, so
`O(d(n + b))` time and `O(n + b)` extra memory. No two numbers are ever compared, and the
order of the input does not matter: **Already sorted** does the same work as **Two-digit
values**.

A larger base means fewer passes but a larger `count` array. Base 10 is used here because it
is easy to read; real implementations often take a byte at a time, base 256.

Choose **One to three digits**. A short number has zeros in the places it lacks, so in the
hundreds pass most of the numbers are counted under digit 0.

## Pitfalls

- **An unstable pass.** If a pass reorders numbers with the same digit, the work of the
  earlier passes is lost.
- **Starting from the first digit with the same loop.** That needs a different algorithm,
  which sorts each digit's block separately.
- **Negative numbers.** The digit arithmetic assumes non-negative values. Add an offset, or
  sort the negatives separately.
- **Overflow in `place`.** With fixed-width integers the last `place * 10` can overflow when
  the largest value is near the limit, and the loop test then goes wrong.

## In practice

Radix sort is used for large arrays of integers and for fixed-length keys such as dates or
identifiers, where it can be faster than any comparison sort. It needs keys that split into
digits, and a second array. The method is older than computers: punched-card sorting
machines handled one column per pass, and operators sorted decks last column first.
