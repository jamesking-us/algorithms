## The idea

A **piece table** never changes text that has been written. It keeps two buffers:

- the **original** buffer, the file as it was loaded, which is never modified;
- the **add** buffer, which every typed character is appended to, and which only grows.

The document itself is a list of **pieces**. Each piece says "these characters of that
buffer": which buffer, where in it, and how many. Reading the pieces in order reads the
document. An edit changes only the list: it splits a piece in two, links in a new piece, or
unlinks some.

On screen the two buffers are rows of character tiles at the top. Below them each piece is a
node in a linked list holding what a real piece table stores: its length, with a note naming
its buffer and where in it the piece starts (`orig 0`, `add 6`). When a walk visits a piece, its span is
highlighted in its buffer as `piece`. `document` shows the text the pieces spell.

## Why it works

Everything rests on one step: **make a piece boundary at a position**. Walk the list from
`head`, subtracting each piece's length from the position, until the position falls inside a
piece. If it falls exactly at the start of a piece, there is already a boundary there.
Otherwise replace the piece by two: one for its characters before the position, one for those
from it on. Both point into the same buffer; no character is copied.

- **Insert** text at a position: append the text to the add buffer, make a boundary at the
  position, and link one new piece for the appended text into the gap. In **Insert in the
  middle splits a piece; at the end it does not**, inserting `brown_` at 8 cuts the single
  piece `a_quick_fox` into `a_quick_` and `fox` and links `brown_` between them. Inserting
  `es` at the very end needs no cut: the walk runs off the end and the new piece goes last.
- **Delete** a range: make a boundary at its end, then one at its start, and unlink every
  piece between them. In **Delete across pieces: cut where needed, unlink between**,
  deleting `and_two_` from `one_and_two_three` cuts `two_three` into `two_` and `three`; the
  start of the range is already a boundary. Then `and_` and `two_` are unlinked and freed.
  Their characters stay in the buffers.
- **Delete inside one piece: it splits, and the middle goes** cuts `abcdefghij` twice, into
  `abc`, `defg` and `hij`, and unlinks `defg`.

**Several edits: the add buffer only grows** shows why this is safe to undo: every version of
the document is just a different list of pieces over the same two buffers, which never change
underneath them. Each insert adds to the end of the add buffer, wherever in the document it
lands.

## Cost

| Operation | Time |
|---|---|
| Find the piece holding a position | O(p), for p pieces, in a list |
| Insert or delete, once found | O(1) relinking, plus appending the inserted text |
| Read the whole document | O(n) |

Space is the original text, everything ever typed, and the list of pieces. The number of
pieces grows with the number of edits, not with the length of the text. Real implementations
keep the pieces in a balanced tree that records lengths, which makes finding a position
O(log p).

## Pitfalls

- **Empty pieces.** A cut at the very start or end of a piece must not create a piece of length
  0. Check for an existing boundary first, as here.
- **Cutting in the wrong order.** For a delete, cut at the end first: cutting at the start first
  is also fine, but then the end position must be found again in the changed list.
- **A piece for every keystroke.** Typing a word one letter at a time would make one piece per
  letter. Editors notice that the new text continues the last piece, in the add buffer as well
  as in the document, and lengthen that piece instead.
- **Freeing the buffers.** Deleted text stays in the buffers. That is what makes undo cheap, but
  a long editing session keeps everything it ever saw.

## In practice

Piece tables go back to a text editor that Robert Boyer and J Strother Moore wrote in Edinburgh in
1972-3. The Bravo editor at Xerox PARC took up the idea, and then Microsoft Word, which used one
for fast saving. AbiWord uses one, and Visual Studio Code's text buffer is a **piece tree**: a
piece table whose pieces sit in a red-black tree keyed by length and line count.

Because the original file is never changed, it can be memory-mapped instead of read, which
makes opening very large files fast. Undo and redo can keep old piece lists, which are small.
Compare the gap buffer, which is simpler and very fast for edits in one place, and the rope,
which balances a tree of the text itself.
