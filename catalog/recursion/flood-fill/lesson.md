## The idea

Paint the start cell. Then look at its four neighbours, above, right, below and left, and
for each one that is open and not yet painted, do exactly the same thing from there. That is
the whole algorithm. The function calls itself, and walls and painted cells are what stop it.

Orange cells belong to calls that have started and not yet returned. Together they are the
call stack, and they always form one unbroken trail from the start cell to the cell being
painted now. A cell turns green when its call returns. The number in a cell is the depth of
the call that painted it: how many calls were open at that moment.

## Why it works

Two statements hold throughout:

- every painted cell is joined to the start by painted cells, because a cell is only ever
  painted from a painted neighbour;
- when a cell turns green, each of its four neighbours is a wall or is painted, because the
  call looked at all four before it returned.

At the end every painted cell is green. So the painted region has no open, unpainted cell
next to it, which means nothing reachable was missed. And nothing unreachable was painted.

It also stops: a cell is marked as painted before its neighbours are visited, so no cell is
painted twice.

## Cost

Each cell of the region is painted once and looks at four neighbours: `O(n)` time for a
region of `n` cells.

The cost that matters is the call stack. It can grow as deep as the region is large. In
**A winding corridor** all 39 cells are on the stack at once. **An open room** is the
surprise: 35 cells, and the recursion still goes 34 deep, because always trying "up" first
makes the trail snake through the room instead of spreading out.

## Pitfalls

- **Mark before you recurse.** If a cell is only marked after its neighbours return, two
  neighbouring cells call each other for ever.
- **Stack overflow.** A photograph has millions of pixels, and recursion a million calls
  deep crashes in most languages. Keep the waiting cells in your own stack or queue instead.
- **Four neighbours or eight.** In **A pond with a shore** some shore cells touch only at
  their corners. With four neighbours the paint stays inside. With eight it would leak out.
- **Filling with the colour that is already there.** Code that recognises "painted" by the
  colour alone never sees any progress and does not stop. Check for that case first.

## In practice

This is the paint-bucket tool of every drawing program, and the way Minesweeper opens an
empty area. Run it from every unpainted cell and it counts the separate regions of a map.
Real implementations fill whole horizontal runs at a time (scanline fill) and use an
explicit stack. On a graph the same recursion is called depth-first search.
