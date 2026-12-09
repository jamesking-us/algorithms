## The idea

A stack is a pile. A new value goes on top (**push**) and only the top value can be taken
off (**pop**), so the value that went on last comes off first: last in, first out (LIFO).
**Peek** looks at the top value without removing it.

This stack lives in an array of fixed capacity. On screen each bar is a slot of the array
and its height is the number it holds. The label `top` is under the newest value. The line
marked `in use` runs under the slots that belong to the stack, from slot 0 up to `top`; the
bars beyond it are dimmed.

## Why it works

The stack is always the slots `0` to `top`, oldest at the bottom. That is all the state
there is: one array and one number.

- **Push:** move `top` one slot to the right and write the value there.
- **Pop:** read the value under `top` and move `top` one slot to the left.

Neither looks at any other slot. In **Last in, first out: watch top**, 4, 9 and 2 are pushed
and the pops return 2, then 9.

Pop does not erase anything. The popped value stays in its slot; the slot is simply outside
the stack now, so its bar is dimmed. The next push writes over it: in the same input, 7 goes
into the slot where 9 still stands.

Two cases need a check. When `top` is at the last slot there is no room, and a push is
refused: **Push onto a full stack is refused**. When there is no value at all, `top` is -1,
and a pop or a peek is refused: **Pop from an empty stack is refused**. An empty stack has no
`top` label and no `in use` line, so nothing on screen is dimmed; whatever numbers the slots
still show are leftovers.

## Cost

| Operation | Time |
|---|---|
| Push | O(1) |
| Pop | O(1) |
| Peek | O(1) |

Space is the capacity chosen at the start, whether it is used or not.

## Pitfalls

- **Overflow and underflow.** Pushing onto a full stack or popping an empty one must be
  checked. In C++, writing past the end of the array or reading slot -1 is undefined
  behaviour.
- **Off by one.** Here `top` is the index of the newest value and starts at -1. Another
  common convention makes it the number of values, starting at 0. Either works; mixing them
  does not.
- **Trusting what a slot shows.** A slot beyond `top` may hold an old value. It is not part
  of the stack.

## In practice

The best-known stack is the call stack: each function call pushes its local variables and
the return pops them, and a "stack overflow" is that stack running out of its fixed space.
Stacks also drive undo, bracket matching, expression evaluation and depth-first search.

The standard library stacks grow instead of refusing. C++ has `std::stack` and C# has
`Stack<T>`. In Java, `ArrayDeque` (`push`, `pop`, `peek`) is preferred to the older `Stack`
class. In Python a list is a stack: `append` pushes and `pop` pops.
