## The idea

Instead of searching for garbage now and then, keep track all the time of how many references
point to each object. The note beside each object, `rc=2`, is its **reference count**; the tags
`x` and `y` are the program's variables, and each named arrow is a field of an object.

- Storing a reference into a variable or a field adds 1 to the count of the object it now
  points to, and subtracts 1 from the count of the object it pointed to before.
- When a count reaches 0, nothing can reach the object any more, so it is freed at once. Before
  it goes, each of its own fields is cleared, which subtracts 1 from each object it pointed to,
  and those may reach 0 in turn. The call stack shows these nested `free` calls.

The order inside an assignment matters: add 1 to the new object before subtracting 1 from the
old one, so that `x = x` does not free the object halfway through.

## Why it works

The invariant is that an object's count equals the number of variables and fields that point
to it. Every pointer write keeps it true, so a count of 0 means the object is unreachable
and can be freed safely. In **Cascade**, `y = x` makes `A`'s count 2; dropping `x` brings it to
1 and nothing happens; dropping `y` brings it to 0, and freeing `A` releases `B` and `C`, and
freeing `B` releases `D` and `E`. In **Shared**, `C` is held by both `A` and `B`, so freeing `A`
only lowers `C`'s count, and `C` goes when `B` lets go of it.

The converse is false: an unreachable object need not have a count of 0. In **Cycle leaks**,
`A`, `B` and `C` point round in a ring. Once `x` and `y` are dropped, no variable reaches them,
but each is still pointed to by the one before it, so every count stays at 1 and they are never
freed: a **leak**. A **weak reference** is one that is not counted. In **Weak back-pointer**,
`C.owner` points back to its parent `P` without adding to `P`'s count, so dropping `x` frees `P`;
the weak reference is then set to null rather than left dangling, and `C` lives on because `Q`
still holds it.

## Cost

Each pointer write costs O(1) extra work, spread evenly through the run instead of gathered into
pauses, and memory is reused the moment it becomes free. But freeing one object can set off a
cascade as long as the structure it heads: releasing the root of a large tree is O(n) at once.
Every object needs room for its count, and in a multithreaded program every count change must be
an atomic operation, which is slow when many threads share objects.

## Pitfalls

- **Cycles.** Doubly linked lists, parent pointers in trees and observer lists all make cycles.
  Break them with weak references, or add a tracing collector that finds them.
- **Releasing before retaining.** `x = y` done as "release the old, retain the new" frees the
  object when `x` and `y` already point to the same one with a count of 1.
- **Forgetting a decrement** leaks; **one decrement too many** frees an object that is still in
  use. Done by hand, as in COM or C reference counting, both are easy mistakes.
- **Long cascades.** Freeing a million-node list can take long enough to be noticed, or overflow
  the stack if done recursively.

## In practice

CPython counts references on every object and runs a separate cycle detector for the cycles.
Swift and Objective-C insert the count changes at compile time (ARC) and leave cycles to the
programmer, who marks back-pointers `weak`. C++'s `std::shared_ptr` and `std::weak_ptr`, and
Rust's `Rc`, `Arc` and `Weak`, are reference-counted pointers in a library. File systems count
the hard links to each file and delete it when the count reaches 0.
