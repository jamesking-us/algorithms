// Idempotency keys: a client that gets no reply cannot tell whether its request was lost or only the
// answer, so it sends the request again. A server that keeps a table of keys looks the key up first: a
// key it has seen is answered from the stored result, and the side effect is not repeated. A key that is
// still being worked on makes the duplicate wait, a key reused with other arguments is refused, and a key
// that has expired is a new request again. The client and its lost replies are a script.
import type { TracedGrid, Tracer } from '#algoviz';

const TIME = 0; // the columns of the client's attempts
const KEY = 1;
const SERVER = 2;
const REPLY = 3;
const AMOUNT = 0; // the columns of the server's key table
const RECEIPT = 1;
const EXPIRES = 2;
const PAID = 0; // the columns of the ledger
const AT = 1;
const NUMBER = 2;

/** A payment service: every charge it performs is a row of the ledger. */
class Server {
  readonly keys: TracedGrid;
  readonly ledger: TracedGrid;
  readonly t: Tracer;
  readonly work: number; // how long a charge takes
  readonly ttl: number; // how long a key is remembered after its charge is finished
  readonly names: string[] = []; // one entry per row of the key table
  readonly amounts: number[] = [];
  readonly receipts: number[] = [];
  readonly finished: number[] = []; // when the charge is done and its result stored
  readonly live: boolean[] = []; // false once the key has expired
  readonly charges: number[] = []; // the operation behind each row of the ledger
  charged = 0;

  constructor(keys: TracedGrid, ledger: TracedGrid, t: Tracer, work: number, ttl: number) {
    this.keys = keys;
    this.ledger = ledger;
    this.t = t;
    this.work = work;
    this.ttl = ttl;
  }

  /** The row of a key that is still remembered, or -1. Keys past their time are forgotten first. */
  find(key: string, now: number): number {
    let found = -1;
    for (let row = 0; row < this.names.length; row++) {
      if (!this.live[row]) {
        continue;
      }
      if (this.finished[row] + this.ttl <= now) {
        this.live[row] = false;
        this.keys.setText(row, EXPIRES, 'gone');
      } else if (this.names[row] === key) {
        found = row;
      }
    }
    return found;
  }

  /** The side effect: take the money and write it in the ledger. Return the receipt number. */
  charge(now: number, op: number, amount: number): number {
    const receipt = 101 + this.charges.length;
    const row = this.ledger.addRow(`op ${op}`);
    this.ledger.set(row, PAID, amount);
    this.ledger.set(row, AT, now);
    this.ledger.set(row, NUMBER, receipt);
    const repeated = this.charges.includes(op);
    this.charges.push(op);
    this.charged += amount;
    this.t.set('charged in total', this.charged);
    if (repeated) {
      for (let column = 0; column <= NUMBER; column++) {
        this.ledger.mark(row, column, 'rejected');
      }
      this.t.note(`Operation ${op} has been charged a second time: the server could not know this request was a retry`);
    }
    return receipt;
  }

  /** Serve one request. Return what the server did ("act", "same", "wait" or "clash"), the receipt
   * (0 if refused) and the time of the reply. */
  handle(now: number, op: number, key: string, amount: number): [string, number, number] {
    if (key === '') {
      // no key: every request is new
      return ['act', this.charge(now, op, amount), now + this.work];
    }
    let row = this.find(key, now);
    if (row < 0) {
      const receipt = this.charge(now, op, amount);
      row = this.keys.addRow(key);
      this.names.push(key);
      this.amounts.push(amount);
      this.receipts.push(receipt);
      this.finished.push(now + this.work);
      this.live.push(true);
      this.keys.set(row, AMOUNT, amount);
      this.keys.set(row, RECEIPT, receipt);
      this.keys.set(row, EXPIRES, now + this.work + this.ttl);
      return ['act', receipt, now + this.work];
    }
    this.keys.get(row, AMOUNT);
    if (this.amounts[row] !== amount) {
      // the same key for a different request: a client bug
      this.t.note(
        `Key ${key} was first used to pay ${this.amounts[row]}, not ${amount}: the server refuses a key ` +
          'reused for a different request',
      );
      return ['clash', 0, now];
    }
    this.keys.get(row, RECEIPT);
    if (now < this.finished[row]) {
      // the first request is still running
      this.t.note(
        `Key ${key} is still being worked on: the duplicate waits until time ${this.finished[row]} ` +
          "and gets the first request's result",
      );
      return ['wait', this.receipts[row], this.finished[row]];
    }
    return ['same', this.receipts[row], now];
  }
}

interface Attempt {
  time: number;
  op: number;
  key: string;
  amount: number;
  lost: boolean;
}

interface Input {
  work: number;
  ttl: number;
  attempts: Attempt[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Charged');
  t.legend('visited', 'Answered from the key table');
  t.legend('frontier', 'Reply lost');
  t.legend('target', 'Refused');
  t.legend('rejected', 'Charged twice');
  const attempts = t.table('attempts', [], ['time', 'key', 'server', 'reply']);
  const keys = t.table('key table', [], ['amount', 'receipt', 'expires']);
  const ledger = t.table('ledger', [], ['amount', 'time', 'receipt']);
  const server = new Server(keys, ledger, t, input.work, input.ttl);
  t.set('charged in total', 0);
  for (const attempt of input.attempts) {
    const now = attempt.time;
    const op = attempt.op;
    const key = attempt.key;
    t.set('time', now);
    const row = attempts.addRow(`op ${op}: pay ${attempt.amount}`);
    attempts.set(row, TIME, now);
    attempts.setText(row, KEY, key !== '' ? key : '-');
    const [did, receipt] = server.handle(now, op, key, attempt.amount);
    attempts.setText(row, SERVER, did);
    attempts.mark(row, SERVER, did === 'act' ? 'done' : did === 'clash' ? 'target' : 'visited');
    if (did === 'clash') {
      attempts.setText(row, REPLY, 'err');
      attempts.mark(row, REPLY, 'target');
    } else if (attempt.lost) {
      attempts.setText(row, REPLY, 'lost');
      attempts.mark(row, REPLY, 'frontier');
    } else {
      attempts.set(row, REPLY, receipt);
    }
  }
  const ops: number[] = [];
  const twice: number[] = [];
  for (const op of server.charges) {
    if (!ops.includes(op)) {
      ops.push(op);
    } else if (!twice.includes(op)) {
      twice.push(op);
    }
  }
  const summary = `${server.charges.length} charges for ${ops.length} ${ops.length === 1 ? 'operation' : 'operations'}`;
  if (twice.length > 0) {
    t.note(`${summary}: ${twice.map((op) => 'op ' + String(op)).join(', ')} paid more than once`);
  } else {
    t.note(`${summary}: every operation was paid exactly once`);
  }
}
