// LZ77 compression: replace a stretch of text that occurred a little earlier with a reference back to it.
import type { TracedText, Tracer } from '#algoviz';

const WINDOW = 8; // how far back a match may start; real compressors look back tens of thousands of characters

// A token says: copy `length` characters starting `offset` back from the end of what has
// been written so far, then write the character `literal`.
type Token = [number, number, string];

/** A token as it is shown in the output. */
function written(token: Token): string {
  const [offset, length, literal] = token;
  return `(${offset},${length},${literal})`;
}

/** Turn the text into tokens, each a copy of something in the window followed by one new character. */
function compress(source: TracedText, output: TracedText): Token[] {
  const n = source.size();
  const tokens: Token[] = [];
  let position = 0; // everything before this is encoded
  while (position < n) {
    if (position > 0) {
      source.range('window', Math.max(0, position - WINDOW), position - 1);
    }
    // Find the longest stretch starting in the window that repeats what starts at position.
    // It may run on past position, into the very text it is being compared with.
    const limit = n - 1 - position; // the last character is kept back to end the token
    let bestOffset = 0;
    let bestLength = 0;
    for (let offset = 1; offset <= Math.min(WINDOW, position); offset++) { // nearest first, so that it wins a tie
      let length = 0;
      while (length < limit && source.equal(position - offset + length, source, position + length)) {
        length += 1;
      }
      if (length > bestLength) {
        bestOffset = offset;
        bestLength = length;
      }
    }
    if (bestLength > 0) {
      source.range('match', position - bestOffset, position - bestOffset + bestLength - 1);
    }
    const literal = source.get(position + bestLength);
    const token: Token = [bestOffset, bestLength, literal];
    tokens.push(token);
    output.append(written(token));
    for (let i = position; i < position + bestLength + 1; i++) {
      source.mark(i, 'done');
    }
    if (bestLength > 0) {
      source.range('match', 0, -1);
    }
    position += bestLength + 1;
  }
  if (n > 1) {
    source.range('window', 0, -1);
  }
  return tokens;
}

/** Rebuild the text from the tokens. */
function decompress(tokens: Token[], output: TracedText, decoded: TracedText): string {
  let at = 0; // where the current token starts in the output
  for (const token of tokens) {
    const [offset, length, literal] = token;
    output.range('token', at, at + written(token).length - 1);
    at += written(token).length;
    for (let k = 0; k < length; k++) {
      // One character at a time: when length > offset this reads characters written a moment ago.
      const ch = decoded.get(decoded.size() - offset);
      decoded.append(ch);
    }
    decoded.append(literal);
  }
  return decoded.toString();
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  const source = t.text('input', input.text);
  const output = t.text('output', '');
  const tokens = compress(source, output);
  const decoded = t.text('decoded', '');
  decompress(tokens, output, decoded);
}
