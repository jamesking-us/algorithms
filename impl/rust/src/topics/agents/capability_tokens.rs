//! Capability tokens with caveats, in the style of macaroons. A token is an identifier, a list of
//! caveats and one signature. The service signs the identifier with a root key only it knows, and each
//! caveat added after that is signed with the previous signature as the key. Anyone holding a token can
//! add a caveat (attenuate it), since that needs only the current signature, but cannot remove one: that
//! would need the signature from before it, which the token no longer carries. To check a request the
//! service recomputes the chain from its root key, compares the result with the token's signature, and
//! then requires every caveat to hold.
//!
//! The signature here is a stand-in for HMAC built from the 32-bit FNV-1a hash, which is not a secure
//! message authentication code: the chaining is the real mechanism, the hash is not.

use algoviz::prelude::*;

const CHAIN: usize = 0; // the columns of the token table
const SERVICE: usize = 1;
const CHECK: usize = 2;

fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2166136261;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619);
    }
    h
}

/// The stand-in for HMAC(key, message).
fn mac(key: u32, message: &str) -> u32 {
    fnv1a(&format!("{key:08x}:{message}"))
}

/// A signature folded to four hex digits for display.
fn short_form(signature: u32) -> String {
    format!("{:04x}", (signature >> 16) ^ (signature & 0xFFFF))
}

struct Request {
    op: String,
    path: String,
    time: i64,
    drop: Option<usize>, // the caveat the holder removes before presenting the token
}

/// Does the request satisfy the caveat? A caveat the service does not understand fails.
fn holds(caveat: &str, request: &Request) -> bool {
    let (kind, value) = match caveat.find(' ') {
        Some(space) => (&caveat[..space], &caveat[space + 1..]),
        None => (caveat, ""),
    };
    if kind == "path" {
        return request.path.starts_with(value);
    }
    if kind == "op" {
        return request.op == value;
    }
    if kind == "expires" {
        return request.time < value.parse::<i64>().unwrap();
    }
    false
}

struct Token {
    table: TracedGrid,
    identifier: String,
    caveats: Vec<String>,
    signature: u32,
}

impl Token {
    /// The service mints a token: the identifier, signed with the root key. Row 0 of the table is the
    /// identifier and row k + 1 caveat k.
    fn new(mut table: TracedGrid, root_key: u32, identifier: &str, t: &Tracer) -> Token {
        let signature = mac(root_key, identifier);
        let row = table.add_labelled_row(&format!("id {identifier}"));
        table.set_text(row, CHAIN, &short_form(signature));
        t.note(format!("The service signs the identifier {identifier} with its root key"));
        Token { table, identifier: identifier.to_string(), caveats: Vec::new(), signature }
    }

    /// Add a caveat, signed with the current signature as the key. No root key is needed.
    fn attenuate(&mut self, caveat: &str) {
        self.signature = mac(self.signature, caveat);
        self.caveats.push(caveat.to_string());
        let row = self.table.add_labelled_row(caveat);
        self.table.set_text(row, CHAIN, &short_form(self.signature));
    }
}

/// The service recomputes the chain over the caveats presented (all but the dropped one) and compares it
/// with the signature, then checks each caveat against the request.
fn verify(token: &mut Token, root_key: u32, request: &Request, t: &Tracer) -> bool {
    let table = &mut token.table;
    let caveats = &token.caveats;
    let n = caveats.len();
    let mut expected = mac(root_key, &token.identifier);
    table.set_text(0, SERVICE, &short_form(expected));
    let mut last = 0;
    for k in 0..n {
        if Some(k) == request.drop {
            table.clear(k + 1, SERVICE);
            table.set_text(k + 1, CHECK, "removed");
            table.mark(k + 1, CHECK, "rejected");
            continue;
        }
        expected = mac(expected, &caveats[k]);
        table.set_text(k + 1, SERVICE, &short_form(expected));
        last = k + 1;
    }
    if expected != token.signature {
        table.mark(last, SERVICE, "rejected");
        for k in 0..n {
            if Some(k) != request.drop {
                // no caveat is looked at
                table.clear(k + 1, CHECK);
                table.mark(k + 1, CHECK, "idle");
            }
        }
        t.note(format!(
            "The service's chain ends in {} but the token carries {}: the caveats have been altered, so the request \
             is denied",
            short_form(expected),
            short_form(token.signature)
        ));
        return false;
    }
    table.mark(last, SERVICE, "done");
    let mut failed: Vec<String> = Vec::new();
    for k in 0..n {
        let caveat = &caveats[k];
        if holds(caveat, request) {
            table.set_text(k + 1, CHECK, "holds");
            table.mark(k + 1, CHECK, "done");
        } else {
            table.set_text(k + 1, CHECK, "fails");
            table.mark(k + 1, CHECK, "rejected");
            failed.push(format!("'{caveat}'"));
        }
    }
    if failed.is_empty() {
        t.note("The signature matches and every caveat holds: allowed");
    } else {
        let mut list = String::new();
        for i in 0..failed.len() {
            list += if i == 0 { "" } else { " and " };
            list += &failed[i];
        }
        t.note(format!(
            "The signature matches, but {list}{}: denied",
            if failed.len() == 1 { " fails" } else { " fail" }
        ));
    }
    failed.is_empty()
}

/// Mint a token, attenuate it with the caveats in order, and check each request. A request may present
/// the token with one caveat removed. Return whether each was allowed.
fn capability(
    root_key: u32,
    identifier: &str,
    caveats: &[String],
    added_by: &[String],
    requests: &[Request],
    t: &Tracer,
) -> Vec<bool> {
    let table = t.table("token", NO_LABELS, &["chain", "service", "check"]);
    let mut token = Token::new(table, root_key, identifier, t);
    let mut holder = "service".to_string();
    for k in 0..caveats.len() {
        if added_by[k] != holder {
            holder = added_by[k].clone();
            t.note(format!("The token passes to the {holder}, which can add caveats with the signature alone"));
        }
        token.attenuate(&caveats[k]);
    }
    t.set("signature", short_form(token.signature));
    let mut results = Vec::new();
    for request in requests {
        t.set("request", format!("{} {} at {}", request.op, request.path, request.time));
        if let Some(drop) = request.drop {
            t.note(format!(
                "The holder deletes the caveat '{}' and presents the rest with the same signature",
                caveats[drop]
            ));
        }
        results.push(verify(&mut token, root_key, request, t));
    }
    results
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Holds");
    t.legend("rejected", "Fails");
    let mut caveats = Vec::new();
    let mut added_by = Vec::new();
    for c in input["caveats"].as_array() {
        caveats.push(c["caveat"].as_str().to_string());
        added_by.push(c["by"].as_str().to_string());
    }
    let mut requests = Vec::new();
    for r in input["requests"].as_array() {
        requests.push(Request {
            op: r["op"].as_str().to_string(),
            path: r["path"].as_str().to_string(),
            time: r["time"].as_i64(),
            drop: if r.contains("drop") && r["drop"].as_i64() >= 0 { Some(r["drop"].as_usize()) } else { None },
        });
    }
    capability(input["root_key"].as_i64() as u32, input["id"].as_str(), &caveats, &added_by, &requests, t);
}
