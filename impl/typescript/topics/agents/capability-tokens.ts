// Capability tokens with caveats, in the style of macaroons. A token is an identifier, a list of
// caveats and one signature. The service signs the identifier with a root key only it knows, and each
// caveat added after that is signed with the previous signature as the key. Anyone holding a token can
// add a caveat (attenuate it), since that needs only the current signature, but cannot remove one: that
// would need the signature from before it, which the token no longer carries. To check a request the
// service recomputes the chain from its root key, compares the result with the token's signature, and
// then requires every caveat to hold.
//
// The signature here is a stand-in for HMAC built from the 32-bit FNV-1a hash, which is not a secure
// message authentication code: the chaining is the real mechanism, the hash is not.
import type { TracedGrid, Tracer } from '#algoviz';

const CHAIN = 0; // the columns of the token table
const SERVICE = 1;
const CHECK = 2;

function fnv1a(text: string): number {
  let h = 2166136261;
  for (const ch of text) {
    h = (h ^ ch.codePointAt(0)!) >>> 0;
    h = Math.imul(h, 16777619) >>> 0;
  }
  return h;
}

/** The stand-in for HMAC(key, message). */
function mac(key: number, message: string): number {
  return fnv1a(`${key.toString(16).padStart(8, '0')}:${message}`);
}

/** A signature folded to four hex digits for display. */
function short(signature: number): string {
  return ((signature >>> 16) ^ (signature & 0xFFFF)).toString(16).padStart(4, '0');
}

/** Does the request satisfy the caveat? A caveat the service does not understand fails. */
function holds(caveat: string, op: string, path: string, time: number): boolean {
  const space = caveat.indexOf(' ');
  const kind = space < 0 ? caveat : caveat.slice(0, space);
  const value = space < 0 ? '' : caveat.slice(space + 1);
  if (kind === 'path') {
    return path.startsWith(value);
  }
  if (kind === 'op') {
    return op === value;
  }
  if (kind === 'expires') {
    return time < Number(value);
  }
  return false;
}

class Token {
  table: TracedGrid;
  identifier: string;
  caveats: string[] = [];
  signature: number;

  /** The service mints a token: the identifier, signed with the root key. Row 0 of the table is
   * the identifier and row k + 1 caveat k. */
  constructor(table: TracedGrid, rootKey: number, identifier: string, t: Tracer) {
    this.table = table;
    this.identifier = identifier;
    this.signature = mac(rootKey, identifier);
    const row = table.addRow(`id ${identifier}`);
    table.setText(row, CHAIN, short(this.signature));
    t.note(`The service signs the identifier ${identifier} with its root key`);
  }

  /** Add a caveat, signed with the current signature as the key. No root key is needed. */
  attenuate(caveat: string): void {
    this.signature = mac(this.signature, caveat);
    this.caveats.push(caveat);
    const row = this.table.addRow(caveat);
    this.table.setText(row, CHAIN, short(this.signature));
  }
}

/** The service recomputes the chain over the caveats presented (all but `dropped`, -1 for none)
 * and compares it with the signature, then checks each caveat against the request. */
function verify(token: Token, rootKey: number, dropped: number, op: string, path: string, time: number, t: Tracer): boolean {
  const table = token.table;
  let expected = mac(rootKey, token.identifier);
  table.setText(0, SERVICE, short(expected));
  let last = 0;
  for (const [k, caveat] of token.caveats.entries()) {
    if (k === dropped) {
      table.clear(k + 1, SERVICE);
      table.setText(k + 1, CHECK, 'removed');
      table.mark(k + 1, CHECK, 'rejected');
      continue;
    }
    expected = mac(expected, caveat);
    table.setText(k + 1, SERVICE, short(expected));
    last = k + 1;
  }
  if (expected !== token.signature) {
    table.mark(last, SERVICE, 'rejected');
    for (let k = 0; k < token.caveats.length; k++) {
      if (k !== dropped) { // no caveat is looked at
        table.clear(k + 1, CHECK);
        table.mark(k + 1, CHECK, 'idle');
      }
    }
    t.note(`The service's chain ends in ${short(expected)} but the token carries ${short(token.signature)}: `
      + 'the caveats have been altered, so the request is denied');
    return false;
  }
  table.mark(last, SERVICE, 'done');
  const failed: string[] = [];
  for (const [k, caveat] of token.caveats.entries()) {
    if (holds(caveat, op, path, time)) {
      table.setText(k + 1, CHECK, 'holds');
      table.mark(k + 1, CHECK, 'done');
    } else {
      table.setText(k + 1, CHECK, 'fails');
      table.mark(k + 1, CHECK, 'rejected');
      failed.push(`'${caveat}'`);
    }
  }
  if (failed.length === 0) {
    t.note('The signature matches and every caveat holds: allowed');
  } else {
    t.note(`The signature matches, but ${failed.join(' and ')} ${failed.length === 1 ? 'fails' : 'fail'}: denied`);
  }
  return failed.length === 0;
}

interface Request {
  op: string;
  path: string;
  time: number;
  drop?: number;
}

/** Mint a token, attenuate it with the caveats in order, and check each request. A request may
 * present the token with one caveat removed ("drop", its index). Return whether each was allowed. */
function capability(rootKey: number, identifier: string, caveats: string[], addedBy: string[], requests: Request[],
  t: Tracer): boolean[] {
  const table = t.table('token', [], ['chain', 'service', 'check']);
  const token = new Token(table, rootKey, identifier, t);
  let holder = 'service';
  for (const [k, caveat] of caveats.entries()) {
    if (addedBy[k] !== holder) {
      holder = addedBy[k];
      t.note(`The token passes to the ${holder}, which can add caveats with the signature alone`);
    }
    token.attenuate(caveat);
  }
  t.set('signature', short(token.signature));
  const results: boolean[] = [];
  for (const request of requests) {
    t.set('request', `${request.op} ${request.path} at ${request.time}`);
    const dropped = request.drop ?? -1;
    if (dropped >= 0) {
      t.note(`The holder deletes the caveat '${caveats[dropped]}' and presents the rest with the same `
        + 'signature');
    }
    results.push(verify(token, rootKey, dropped, request.op, request.path, request.time, t));
  }
  return results;
}

interface Input {
  root_key: number;
  id: string;
  caveats: { by: string; caveat: string }[];
  requests: Request[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Holds');
  t.legend('rejected', 'Fails');
  const caveats = input.caveats.map((c) => c.caveat);
  const addedBy = input.caveats.map((c) => c.by);
  capability(input.root_key, input.id, caveats, addedBy, input.requests, t);
}
