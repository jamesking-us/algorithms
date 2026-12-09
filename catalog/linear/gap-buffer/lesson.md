## The idea

A text editor changes its text at the cursor, over and over: a letter typed, a letter
deleted, another typed. If the text is one plain array, each of those shifts every character
after the cursor. A **gap buffer** keeps the text in one array too, but with a block of
unused slots, the **gap**, sitting right at the cursor. Typing writes into the first slot of
the gap; backspace gives a slot back to the gap. Neither moves any other character.

On screen each numbered slot is one cell of the array, and the character in it hangs below
it. The slots marked as gap are free. `text` shows the text with `|` at the cursor, and `gap`
names the slots the gap covers.

## Why it works

The array always holds three parts:

- `slots[0 .. gap_start-1]`: the text before the cursor;
- `slots[gap_start .. gap_end-1]`: the gap;
- `slots[gap_end .. capacity-1]`: the text after the cursor.

So `gap_start` is the cursor, and the text is the first part followed by the third.

- **Insert** puts the character into `slots[gap_start]` and moves `gap_start` on by one: the
  gap shrinks from the left.
- **Backspace** moves `gap_start` back by one: the character before the cursor is now in the
  gap and is gone. The gap grows. In **Typing fills the gap, backspace widens it**, typing
  `helo` uses four slots, backspace frees one, and `lo` fills it again. No character ever
  moves.
- **Moving the cursor** is where the work is. To move left by one, the character just before
  the gap is carried to the slot just before the gap's end, and both ends of the gap step left.
  To move right, the character just after the gap is carried to its start. In **Moving the
  cursor carries characters across the gap** the cursor goes from the end of `the_cat_sat`
  back to position 4: seven characters cross the gap one by one, and then `fat_` is typed
  without moving anything. Moving back to the end carries the same seven across again.
- **Growing.** When the gap is used up, the next insert copies the text into an array twice
  the size, with the new, larger gap at the cursor. **The gap runs out: copy into twice the
  slots** starts with six slots: after `XY` the gap is empty, so typing `Z` first moves
  everything into twelve slots, `cd` going to the far end.

**A long jump moves every character in between** moves the cursor from the end of
`gap_buffer` to the start: all ten characters cross. Editing at the start is then free,
until the cursor jumps back to the end and they all cross again.

## Cost

| Operation | Time |
|---|---|
| Insert or delete at the cursor | O(1), amortised over the growing |
| Move the cursor by d positions | O(d) |
| Grow | O(n), with doubling amortised O(1) per insert |
| Read the text | O(n) |

Space is the text plus the gap. Edits close together are cheap; jumping between distant
places in a long file pays for every character in between.

## Pitfalls

- **Off by one at the gap's ends.** Here `gap_start` is the first free slot and `gap_end` is one
  past the last. Choose a convention and keep to it in every operation.
- **Moving characters when there is no need.** Many gap buffers move the gap lazily: only when an
  edit actually happens at the new cursor, not on every cursor movement.
- **Growing by a fixed amount.** Adding a constant number of slots makes typing a long text
  quadratic, for the same reason as with a dynamic array. Double instead.
- **Reading positions past the cursor.** The character at text position p lives at slot p only
  before the cursor; after it, it lives at slot p + (gap size).

## In practice

Emacs stores every buffer as a gap buffer, and so do many small editors and text widgets
(Scintilla, used by Notepad++, among them). Its simplicity and good locality make it a
strong choice when edits come in bursts at one place, which is what typing is. Editors that
expect many distant edits, very large files, or need cheap undo use a piece table or a rope
instead.

No standard library offers one. Java's Swing text package has a `GapContent` class behind
its text components.
