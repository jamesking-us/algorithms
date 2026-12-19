## The idea

The greatest common divisor of two numbers, their gcd, is the largest number that divides
both. Euclid's algorithm finds it without factoring either number. Divide `a` by `b` and
keep the remainder. Then do the same with `b` and that remainder, and go on until the
remainder is 0. The last number that was divided by is the gcd.

The row `remainders` shows the whole computation. It starts with `a` and `b`. The bar
labelled `current pair` covers the two numbers being divided. Each step writes the
remainder of that pair in the next place and moves the bar one place to the right, so every
number in the row is the remainder of the two before it. The row ends with 0, and the
number just before it, in orange, is the answer.

**A common factor of 21** takes three divisions: 1071 divided by 462 leaves 147, 462
divided by 147 leaves 21, and 147 divided by 21 leaves nothing.

## Why it works

Write the division as `a = q × b + r`. A number that divides both `a` and `b` also divides
`r`, because `r = a − q × b`. A number that divides both `b` and `r` also divides `a`. So
the pair `a, b` and the pair `b, r` have exactly the same common divisors, and therefore
the same greatest one.

That is the invariant: the gcd of the current pair never changes while the bar moves. At
the end the pair is some number `g` and 0. Every number divides 0, so the gcd of that pair
is `g` itself.

The algorithm always ends, because each remainder is smaller than the number it was
divided by and none is negative.

No special case is needed when the first number is the smaller one. In
**The smaller number first**, 462 divided by 1071 leaves 462. The first step only swaps the
two numbers, and the run continues as before, one division longer.

## Cost

Once the larger number of the pair comes first, a remainder is always less than half of
the number two places before it. So the numbers at least halve every two steps, and the
count of divisions is at most about `2 × log₂(min(a, b))`. This is why the row falls like
a staircase and never like a ramp.

The slowest inputs are consecutive Fibonacci numbers. Every quotient is 1, so each
remainder is only the difference of the pair, and the row walks down through all the
Fibonacci numbers. **Consecutive Fibonacci numbers: the worst case** needs 14 divisions for
987 and 610. No pair with a larger number below 1597 needs more when the larger number
comes first. Lamé's theorem puts it this way: the count of divisions is never more than
five times the count of decimal digits of the smaller number.

**Nothing in common** is a more typical pair: 1000 and 381 take 7 divisions to reach a gcd
of 1. Two numbers with gcd 1 are called coprime. When `b` divides `a`, one division is
enough.

These counts assume that a division takes constant time. For numbers of thousands of
digits the divisions themselves are the cost.

## Pitfalls

- **Subtracting instead of dividing.** Euclid's own version replaces the larger number by
  the difference of the two. It is correct, but for 1000000 and 1 it takes a million steps.
  The remainder does all those subtractions at once.
- **Negative numbers.** The sign of `a % b` for negative operands differs between
  languages: Python follows the divisor, while C++, Java and C# follow the dividend. Take
  absolute values first.
- **Zero.** The gcd of `a` and 0 is `a`: the loop does not run at all. The gcd of 0 and 0
  is 0 by convention, although every number divides both.
- **Overflow in the least common multiple.** It is `a × b / gcd(a, b)`. Computed in that
  order the product can overflow when the answer would fit. Divide first:
  `a / gcd(a, b) × b`.

## In practice

Most standard libraries have it: `math.gcd` in Python, `std::gcd` in C++,
`BigInteger.GreatestCommonDivisor` in .NET, `BigInteger.gcd` in Java and `big.Int.GCD` in Go.
C, Rust and JavaScript leave it to the programmer or to a library, such as Rust's
`num-integer`. It reduces
fractions to lowest terms, gives the least common multiple, and decides whether two
numbers are coprime, which is the question asked when RSA keys are made.

The extended version of the algorithm also reports how the gcd is made from `a` and `b`,
and that gives modular inverses. Where division is slow, the binary gcd algorithm gets the
same answer with shifts and subtractions only.
