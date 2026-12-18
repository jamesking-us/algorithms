## The idea

When a model calls a tool, the arguments arrive as a JSON object, and with streaming they
arrive in pieces as the model writes them. The pieces are cut wherever the transport
happened to cut them: in the middle of a key, between a backslash and the character it
escapes, between two digits of a number. A client that waits for the whole object before
looking at it cannot show progress, cannot start work early, and learns of a broken call
only at the end. An **incremental parser** reads the stream one character at a time and
always knows where it is.

Its memory is small: a **state** (for example "inside a string", "after a backslash",
"among the digits of a number", "expecting a colon"), a **stack** with one entry for every
object or array that is still open, and a few positions. Because that is all it needs, it can
stop after any character and continue with the next one whenever it comes.

The `stream` table has a row per fragment and a cell per character, marked as each is read.
`open containers` is the stack. The `fields` table has a row for each top-level argument the
tool expects, with a status: `-` not seen yet, `part` arriving, `done` complete, and `cut` or
`bad` if the stream ended or broke inside it. `chars` is the length of the value so far.
`complete fields` counts the arguments that can be used already.

Nothing here comes from a model. The fragments are written in the input, with the cuts placed
to be awkward. The parser is real: it accepts exactly the JSON grammar, and a parser of this
kind sits inside every client that shows a tool call while it streams.

## Why it works

JSON was designed so that one character of lookahead is enough. Whatever state the parser is
in, the next character either continues the current token, ends it, or cannot appear there
at all. A cut in the stream therefore changes nothing: the parser's state after `"say \` is
"after a backslash" whether or not the fragment ended there.

A top-level field is complete when its value ends while the stack holds only the outer
object. For strings, literals, arrays and objects the value's own last character says so. A
number is different: `1` might be the whole number or the start of `12`, and only the
character after it can tell.

- **clean-object**: the fragments end between tokens. `path`, `line` and `text` turn to
  `done` one after another, and the closing brace empties the stack.
- **cuts-inside-tokens**: fragments end after a backslash, in the middle of the key `line`,
  between the digits of `12` and inside `true`. The parser carries its state across each cut.
  After the fragment that ends in `1` the field `line` still reads `part`: the caption points
  out that more digits may follow, and the next fragment brings the `2`.
- **cut-off**: the stream stops after `"lines": [3, 1`. The stack still holds two containers.
  `path` is complete and usable; `lines` is marked `cut` and must be thrown away, since `1`
  might have become `15` and the array might have had more items.
- **malformed**: `"force": True`. JSON's literal is `true`, so the capital T cannot start a
  value. The parser rejects the call at character 27 and says what it expected, without
  waiting for the rest.

## Cost

O(1) work per character and O(n) for a stream of n characters, however it is cut. The memory
is the stack, O(d) for nesting depth d, plus whatever values the caller keeps. Parsing the
whole buffer again after every fragment, which is the easy way to write this, costs O(n²)
over the stream.

## Pitfalls

- **These fragments are scripted.** Real streams are cut by the model's tokens and by the
  transport, which are no kinder than the cuts shown, but nothing here measures how any
  service chunks its output.
- **A complete field is not a valid call.** The parser checks the grammar, not the schema: a
  required field may be missing, or `line` may hold a string. Validate against the tool's
  schema before running anything, and treat the values as untrusted input.
- **Do not act on a partial call that has side effects.** Showing `path` while the rest
  arrives is harmless. Starting to delete the file is not, because the stream can still turn
  out to be malformed or be cut off.
- **Numbers at the end of a fragment.** Treating `1` as final because the fragment ended is
  the classic bug of hand-written streaming parsers.
- **Characters are not bytes.** A network cut can fall inside a multi-byte character. Decode
  the bytes incrementally first; this topic starts from characters and uses plain ASCII.
- **Repairing instead of rejecting** (closing the open containers of a cut-off stream and
  running the call) guesses at what the model meant. It is sometimes done for display and
  should not be done for execution.
- **Limit the depth and the length.** A stream that opens brackets for ever grows the stack
  without bound.

## In practice

Model APIs that stream tool calls send the arguments as a sequence of partial JSON strings,
and client libraries assemble them with a parser of this kind, often exposing the partly
built object so that an interface can show the call taking shape. The same technique parses
large files that do not fit in memory and network protocols that deliver data in packets.
The grammar the parser follows is the one the **Recursive descent parsing** topic in the
strings module walks with function calls; here the call stack has become an explicit stack
so that the parser can pause. **Constrained decoding for structured output** in the language
models module attacks the same problem from the other side: it restricts the model so that
malformed output cannot be produced in the first place, which removes the fourth input but
not the third.
