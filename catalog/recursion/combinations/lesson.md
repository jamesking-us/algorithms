## The idea

A combination is a choice of `k` values out of `n` where order does not matter: from
1, 2, 3, 4, 5, the choice 1, 3, 4 is the same as 4, 1, 3. To list each choice once, always
pick the values in the order they appear in the array. Then every combination has exactly one
way to be picked.

The recursion makes one decision per call: which value comes next. `choose(start, need)`
tries each position from `start` onwards in turn. It pushes that value on the **chosen**
stack, marks it in the array, and calls itself for the positions after it with `need` one
smaller. When `need` reaches 0, the stack holds one combination, and the `latest` variable
shows it. Coming back, the value is popped and the next position takes its place.

The `candidates` bar covers the positions the current call may still pick from. The bar
`too few left` appears when the call gives up early: if only two values remain but three are
still needed, nothing from here on can succeed, so the loop stops. That early stop is the
pruning.

## Why it works

Each call is handed a prefix, the values on the stack, and lists every combination that
begins with it. Its loop picks the next value at each later position in turn. Two different
positions give two different next values, so no combination is listed twice. Every
combination, written in array order, is some prefix followed by a next value, so none is
missed.

The pruning only cuts branches that cannot finish. With `need` values still to pick and
fewer than `need` positions left, no choice completes the combination. Cutting there removes
dead calls and nothing else.

## Cost

There are `C(n, k) = n! / (k! (n − k)!)` combinations, and writing each out takes `k` steps,
so the output alone costs `k · C(n, k)`. The pruning keeps the number of calls close to the
number of results:

| Input | Combinations | Calls | Calls without pruning |
|---|---|---|---|
| **5 choose 3** | 10 | 20 | 26 |
| **6 choose 4: pruning cuts off late starts** | 15 | 35 | 57 |
| **Every pair of six values** | 15 | 21 | 22 |
| **Choose all four: one way, much pruning** | 1 | 5 | 16 |

Without pruning the search visits every increasing selection of up to `k` values, which is
`2ⁿ` calls when `k = n`. With it, every call lies on the way to at least one combination.
The stack never holds more than `k` values, and the call stack is `k + 1` frames deep.

## Pitfalls

- **Starting the next call at `start + 1` instead of `i + 1`.** The next value must come
  after the one just chosen, not after the first candidate, or combinations repeat.
- **Forgetting to pop.** The next value is then added to a stack that still holds the old
  one.
- **Storing the stack itself** instead of a copy when a combination is found. All the stored
  results then change together.
- **Repeated values** in the input give repeated combinations. Sort the values and skip a
  value equal to the one just tried at the same depth.
- **Counting with factorials.** `n!` overflows long before `C(n, k)` does. Multiply and
  divide step by step: `C(n, j) = C(n, j − 1) · (n − j + 1) / j`.

## In practice

Listing combinations is the brute-force step behind many search and testing tasks: trying
every group of `k` features, every team of `k` players, every pair of test parameters. Python
offers `itertools.combinations`, which yields them in the same order as here. When `C(n, k)`
is too large to list, the same recursion turns into a sampler, or into a search with stronger
pruning, such as stopping when a partial sum already exceeds a budget. The skeleton of
"choose, go deeper, undo" is the same one used by [permutations and
subsets](../permutations-and-subsets/) and [N-Queens](../n-queens/).
