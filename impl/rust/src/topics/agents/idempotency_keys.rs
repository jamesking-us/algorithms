//! Idempotency keys: a client that gets no reply cannot tell whether its request was lost or only the
//! answer, so it sends the request again. A server that keeps a table of keys looks the key up first: a
//! key it has seen is answered from the stored result, and the side effect is not repeated. A key that is
//! still being worked on makes the duplicate wait, a key reused with other arguments is refused, and a key
//! that has expired is a new request again. The client and its lost replies are a script.

use algoviz::prelude::*;

const TIME: usize = 0; // the columns of the client's attempts
const KEY: usize = 1;
const SERVER: usize = 2;
const REPLY: usize = 3;
const AMOUNT: usize = 0; // the columns of the server's key table
const RECEIPT: usize = 1;
const EXPIRES: usize = 2;
const PAID: usize = 0; // the columns of the ledger
const AT: usize = 1;
const NUMBER: usize = 2;

#[allow(dead_code)]
struct Handled {
    did: &'static str, // what the server did: "act", "same", "wait" or "clash"
    receipt: i64,      // 0 if refused
    reply_time: i64,
}

/// A payment service: every charge it performs is a row of the ledger.
struct Server {
    keys: TracedGrid,
    ledger: TracedGrid,
    t: Tracer,
    work: i64,
    ttl: i64,
    names: Vec<String>, // one entry per row of the key table
    amounts: Vec<i64>,
    receipts: Vec<i64>,
    finished: Vec<i64>, // when the charge is done and its result stored
    live: Vec<bool>,    // false once the key has expired
    charges: Vec<i64>,  // the operation behind each row of the ledger
    charged: i64,
}

impl Server {
    /// A charge takes `work`; a key is remembered for `ttl` after its charge is finished.
    fn new(keys: TracedGrid, ledger: TracedGrid, t: &Tracer, work: i64, ttl: i64) -> Server {
        Server {
            keys,
            ledger,
            t: t.clone(),
            work,
            ttl,
            names: Vec::new(),
            amounts: Vec::new(),
            receipts: Vec::new(),
            finished: Vec::new(),
            live: Vec::new(),
            charges: Vec::new(),
            charged: 0,
        }
    }

    /// Serve one request.
    fn handle(&mut self, now: i64, op: i64, key: &str, amount: i64) -> Handled {
        if key.is_empty() {
            // no key: every request is new
            let receipt = self.charge(now, op, amount);
            return Handled { did: "act", receipt, reply_time: now + self.work };
        }
        let Some(row) = self.find(key, now) else {
            let receipt = self.charge(now, op, amount);
            let row = self.keys.add_labelled_row(key);
            self.names.push(key.to_string());
            self.amounts.push(amount);
            self.receipts.push(receipt);
            self.finished.push(now + self.work);
            self.live.push(true);
            self.keys.set(row, AMOUNT, amount);
            self.keys.set(row, RECEIPT, receipt);
            self.keys.set(row, EXPIRES, now + self.work + self.ttl);
            return Handled { did: "act", receipt, reply_time: now + self.work };
        };
        self.keys.get(row, AMOUNT);
        if self.amounts[row] != amount {
            // the same key for a different request: a client bug
            self.t.note(format!(
                "Key {key} was first used to pay {}, not {amount}: the server refuses a key reused for a different \
                 request",
                self.amounts[row]
            ));
            return Handled { did: "clash", receipt: 0, reply_time: now };
        }
        self.keys.get(row, RECEIPT);
        if now < self.finished[row] {
            // the first request is still running
            self.t.note(format!(
                "Key {key} is still being worked on: the duplicate waits until time {} and gets the first request's \
                 result",
                self.finished[row]
            ));
            return Handled { did: "wait", receipt: self.receipts[row], reply_time: self.finished[row] };
        }
        Handled { did: "same", receipt: self.receipts[row], reply_time: now }
    }

    /// The row of a key that is still remembered, if any. Keys past their time are forgotten first.
    fn find(&mut self, key: &str, now: i64) -> Option<usize> {
        let mut found = None;
        for row in 0..self.names.len() {
            if !self.live[row] {
                continue;
            }
            if self.finished[row] + self.ttl <= now {
                self.live[row] = false;
                self.keys.set_text(row, EXPIRES, "gone");
            } else if self.names[row] == key {
                found = Some(row);
            }
        }
        found
    }

    /// The side effect: take the money and write it in the ledger. Return the receipt number.
    fn charge(&mut self, now: i64, op: i64, amount: i64) -> i64 {
        let receipt = 101 + self.charges.len() as i64;
        let row = self.ledger.add_labelled_row(&format!("op {op}"));
        self.ledger.set(row, PAID, amount);
        self.ledger.set(row, AT, now);
        self.ledger.set(row, NUMBER, receipt);
        let repeated = self.charges.contains(&op);
        self.charges.push(op);
        self.charged += amount;
        self.t.set("charged in total", self.charged);
        if repeated {
            for column in 0..=NUMBER {
                self.ledger.mark(row, column, "rejected");
            }
            self.t.note(format!(
                "Operation {op} has been charged a second time: the server could not know this request was a retry"
            ));
        }
        receipt
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Charged");
    t.legend("visited", "Answered from the key table");
    t.legend("frontier", "Reply lost");
    t.legend("target", "Refused");
    t.legend("rejected", "Charged twice");
    let mut attempts = t.table("attempts", NO_LABELS, &["time", "key", "server", "reply"]);
    let keys = t.table("key table", NO_LABELS, &["amount", "receipt", "expires"]);
    let ledger = t.table("ledger", NO_LABELS, &["amount", "time", "receipt"]);
    let mut server = Server::new(keys, ledger, t, input["work"].as_i64(), input["ttl"].as_i64());
    t.set("charged in total", 0);
    for attempt in input["attempts"].as_array() {
        let now = attempt["time"].as_i64();
        let op = attempt["op"].as_i64();
        let amount = attempt["amount"].as_i64();
        let key = attempt["key"].as_str();
        t.set("time", now);
        let row = attempts.add_labelled_row(&format!("op {op}: pay {amount}"));
        attempts.set(row, TIME, now);
        attempts.set_text(row, KEY, if key.is_empty() { "-" } else { key });
        let handled = server.handle(now, op, key, amount);
        attempts.set_text(row, SERVER, handled.did);
        attempts.mark(
            row,
            SERVER,
            match handled.did {
                "act" => "done",
                "clash" => "target",
                _ => "visited",
            },
        );
        if handled.did == "clash" {
            attempts.set_text(row, REPLY, "err");
            attempts.mark(row, REPLY, "target");
        } else if attempt["lost"].as_bool() {
            attempts.set_text(row, REPLY, "lost");
            attempts.mark(row, REPLY, "frontier");
        } else {
            attempts.set(row, REPLY, handled.receipt);
        }
    }
    let mut ops = Vec::new();
    let mut twice = Vec::new();
    for &op in &server.charges {
        if !ops.contains(&op) {
            ops.push(op);
        } else if !twice.contains(&op) {
            twice.push(op);
        }
    }
    let summary = format!(
        "{} charges for {}{}",
        server.charges.len(),
        ops.len(),
        if ops.len() == 1 { " operation" } else { " operations" }
    );
    if twice.is_empty() {
        t.note(format!("{summary}: every operation was paid exactly once"));
        return;
    }
    let names: Vec<String> = twice.iter().map(|op| format!("op {op}")).collect();
    t.note(format!("{summary}: {} paid more than once", names.join(", ")));
}
