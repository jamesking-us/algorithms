## The idea

A recursive function solves a problem by calling itself on a smaller one. It has two
parts. The base case is an input small enough to answer directly. The recursive case
reduces the input a step towards the base case and builds its answer from the answer to
the smaller problem.

The factorial of `n` is the product of the numbers from 1 to `n`. Recursively,
`factorial(n)` is `n × factorial(n − 1)`, and `factorial(0)` is 1.

What makes this work is the call stack. Every call gets a frame of its own, with its own
copy of the parameters and local variables and a note of where to continue. When a
function makes a call, its frame stays on the stack, paused, until that call returns.

The Call stack panel shows the frames, the newest on top. In the row `results`, the place
`k` receives what the call for `k` returned, and the pointer `n` marks the call that is
running.

**Factorial of 5** has two phases. On the way down, `factorial(5)` calls `factorial(4)`,
which calls `factorial(3)`, and so on to `factorial(0)`. Six frames are stacked and
nothing has been multiplied: each frame is waiting for the call it made. Then the base
case returns 1 and the stack unwinds. Each frame in turn wakes up, multiplies and returns,
and `results` fills from left to right: 1, 1, 2, 6, 24, 120.

**Sum of six values** has the same shape on an array. `sum_from(i)` is `values[i]` plus
`sum_from(i + 1)`, and the base case is the position past the end, where the sum is 0. The
row `sums` fills from right to left: 0, 9, 14, 15, 19, 20, 23.

## Why it works

The reasoning has the form of the code. The base case is correct by inspection. If the
call on the smaller input returns the right answer, the recursive case combines it into
the right answer. And every call moves towards the base case: `n` goes down by one, `i`
goes up by one. So the chain of calls ends, and every answer along it is right.

The stack fits recursion because calls finish in the opposite order to the one they
started in. The last call made is the first to return, so its frame is always on top.

Frames also explain how one piece of code can be in progress many times at once. In the
sum, each call reads `first` before it calls and uses it after the call returns. Seven
calls are in progress at the deepest point, and each has its own `first`.

## Cost

`factorial(n)` makes `n + 1` calls, and each does a constant amount of work: `O(n)` time.

It also takes `O(n)` memory, which a loop would not. At the deepest point `n + 1` frames
exist at once. **Sum of twenty values: twenty-one calls deep** stacks 21 frames before the
first addition happens. A loop does the same sum with one variable.

## Pitfalls

- **No base case, or steps that miss it.** `factorial(-1)` moves away from 0 and never
  stops. The calls pile up until the stack is full. Python raises `RecursionError`, Java
  throws `StackOverflowError`, and C++ and C# programs normally crash.
- **Depth that grows with the input.** The stack is small. Python stops at 1000 frames by
  default, and elsewhere the limit is typically some tens of thousands. One level for each
  element, as in `sum_from`, breaks on long inputs. Recursion whose depth grows with the
  logarithm of the input, as in binary search or a balanced tree, is safe.
- **Relying on the compiler to remove the recursion.** Some languages turn a call that is
  the very last action of a function into a jump. Python, Java and C# do not, and C++
  compilers are not required to. The two functions here would not qualify in any case:
  each still has work to do after its call returns.
- **Overflow of the answer.** 13! does not fit in a signed 32-bit integer and 21! does not
  fit in a signed 64-bit one. The factorial overflows the number long before it overflows
  the stack.

## In practice

Nobody computes factorials or sums this way: a loop is shorter and uses no stack. The
examples are small so that the mechanism can be seen.

Recursion is the natural tool when the data is recursive: trees, nested documents,
directories, expressions to be parsed. It is also the form of divide and conquer and of
backtracking. When the depth could be large, the same algorithm can be written as a loop
with a stack that the program manages itself.

The Call stack panel is what a debugger shows when a program is paused, and what a stack
trace prints when it fails.
