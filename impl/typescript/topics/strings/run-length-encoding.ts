// Run-length encoding: write each run of a repeated character as its length followed by the character.
import type { TracedText, Tracer } from '#algoviz';

/**
 * Replace every run of equal characters with its length in decimal and the character.
 *
 * The text must not contain digits, or the decoder could not tell a count from a character.
 */
function encode(source: TracedText, encoded: TracedText): string {
  const n = source.size();
  let start = 0; // where the current run begins
  while (start < n) {
    const ch = source.get(start);
    let length = 1;
    while (start + length < n && source.equal(start + length, source, start)) {
      length += 1;
    }
    source.range('run', start, start + length - 1);
    encoded.append(String(length) + ch);
    for (let i = start; i < start + length; i++) {
      source.mark(i, 'done');
    }
    start += length;
  }
  if (n > 0) {
    source.range('run', 0, -1);
  }
  return encoded.toString();
}

/** Read a count, digit by digit, then the character it applies to, and write the run out again. */
function decode(encoded: TracedText, decoded: TracedText, t: Tracer): string {
  let count = 0;
  let token = 0; // where the current count begins
  for (let k = 0; k < encoded.size(); k++) {
    const ch = encoded.get(k);
    if ('0' <= ch && ch <= '9') {
      count = count * 10 + (ch.charCodeAt(0) - '0'.charCodeAt(0));
      t.set('count', count);
    } else {
      encoded.range('token', token, k);
      decoded.append(ch.repeat(count));
      count = 0;
      token = k + 1;
    }
  }
  if (encoded.size() > 0) {
    encoded.range('token', 0, -1);
  }
  return decoded.toString();
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Encoded');
  const source = t.text('input', input.text);
  const encoded = t.text('encoded', '');
  encode(source, encoded);
  const decoded = t.text('decoded', '');
  decode(encoded, decoded, t);
  t.set('count', null);
  t.note(`${source.size()} characters became ${encoded.size()}`);
}
