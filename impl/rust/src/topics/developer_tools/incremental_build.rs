//! Incremental build: after an edit, rebuild only what the edit can have changed. Each target's inputs
//! are its own source and the outputs of the targets it depends on. Walk the targets in dependency order;
//! if the hash of a target's inputs is the one recorded at the last build, its old output is still right (a
//! cache hit), otherwise it is rebuilt. A rebuilt target whose output comes out the same as before changes
//! nothing for the targets after it: the early cut-off. The compiler is a stand-in that hashes the source
//! without its comments.

use algoviz::prelude::*;

const KEY_WAS: usize = 0; // the columns of the table of hashes
const KEY_IS: usize = 1;
const OUTPUT_WAS: usize = 2;
const OUTPUT_IS: usize = 3;

/// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2166136261;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619); // unsigned arithmetic keeps the low 32 bits
    }
    h
}

/// Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
fn fold16(h: u32) -> i64 {
    ((h >> 16) ^ (h % 65536)) as i64
}

/// A 16-bit hash as four hexadecimal digits.
fn hex4(h: i64) -> String {
    let digits = b"0123456789abcdef";
    let mut out = String::new();
    let mut shift = 12;
    while shift >= 0 {
        out.push(digits[((h >> shift) % 16) as usize] as char);
        shift -= 4;
    }
    out
}

/// The source as the compiler sees it: without a comment that starts at "#" or the spaces before it.
fn without_comment(source: &str) -> &str {
    let bytes = source.as_bytes();
    let mut end = source.find('#').unwrap_or(source.len());
    while end > 0 && bytes[end - 1] == b' ' {
        end -= 1;
    }
    &source[..end]
}

/// The hash of everything a target is built from: its source, byte for byte, and its inputs' outputs.
fn input_hash(source: &str, inputs: &[i64]) -> i64 {
    let mut text = source.to_string();
    for &output in inputs {
        text += &format!("|{}", hex4(output));
    }
    fold16(fnv1a(&text))
}

/// Stand-in for the compiler. The output, here just its hash, depends on the source without its
/// comments and on the outputs of the inputs.
fn compile_target(source: &str, inputs: &[i64]) -> i64 {
    let mut text = format!("out:{}", without_comment(source));
    for &output in inputs {
        text += &format!("|{}", hex4(output));
    }
    fold16(fnv1a(&text))
}

/// A topological order of the targets: every target comes after the targets it depends on.
fn build_order(targets: usize, needs: &[Vec<usize>]) -> Vec<usize> {
    let mut waiting = Vec::new(); // how many of its inputs are not yet in the order
    let mut order = Vec::new();
    for v in 0..targets {
        waiting.push(needs[v].len());
        if waiting[v] == 0 {
            order.push(v);
        }
    }
    let mut done = 0;
    while done < order.len() {
        let u = order[done];
        done += 1;
        for v in 0..targets {
            if needs[v].contains(&u) {
                waiting[v] -= 1;
                if waiting[v] == 0 {
                    order.push(v);
                }
            }
        }
    }
    order
}

struct Hashes {
    keys: Vec<i64>,    // the input hash recorded for each target
    outputs: Vec<i64>, // and its output hash
}

/// Build every target.
fn full_build(order: &[usize], needs: &[Vec<usize>], sources: &[String]) -> Hashes {
    let mut built = Hashes { keys: vec![0; sources.len()], outputs: vec![0; sources.len()] };
    for &v in order {
        let mut inputs = Vec::new();
        for &u in &needs[v] {
            inputs.push(built.outputs[u]);
        }
        built.keys[v] = input_hash(&sources[v], &inputs);
        built.outputs[v] = compile_target(&sources[v], &inputs);
    }
    built
}

struct BuildResult {
    rebuilt: Vec<bool>, // which targets were rebuilt
    outputs: Vec<i64>,  // the output hash of each target
}

/// What the incremental build works from.
struct Plan<'a> {
    order: &'a [usize],
    needs: &'a [Vec<usize>],
    sources: &'a [String],
    old: &'a Hashes,
}

/// Bring every target up to date after an edit to the source of target `edited`. With `by_timestamp`
/// the rule is the older one: rebuild a target if its source or any of its inputs is newer than its output.
fn incremental_build(
    g: &TracedGraph,
    table: &mut TracedGrid,
    plan: &Plan,
    edited: usize,
    by_timestamp: bool,
) -> BuildResult {
    let Plan { order, needs, sources, old } = *plan;
    let mut result = BuildResult { rebuilt: vec![false; sources.len()], outputs: old.outputs.clone() };
    for &v in order {
        g.mark_node(v, "active");
        let mut inputs = Vec::new();
        let mut newer = v == edited; // is something this target is built from newer than its output?
        for &u in &needs[v] {
            g.inspect(u, v);
            inputs.push(result.outputs[u]);
            if result.rebuilt[u] {
                newer = true;
            }
        }
        let key = input_hash(&sources[v], &inputs);
        table.set_text(v, KEY_IS, &hex4(key));
        let stale = if by_timestamp { newer } else { key != old.keys[v] };
        if !stale {
            table.set_text(v, OUTPUT_IS, &hex4(result.outputs[v]));
            g.mark_node(v, "done"); // a cache hit: the output of the last build is reused
            continue;
        }
        result.rebuilt[v] = true;
        result.outputs[v] = compile_target(&sources[v], &inputs);
        table.set_text(v, OUTPUT_IS, &hex4(result.outputs[v]));
        if result.outputs[v] == old.outputs[v] {
            table.mark(v, OUTPUT_IS, "pivot");
            g.mark_node(v, "pivot"); // rebuilt, but nothing after it can tell
        } else {
            table.mark(v, OUTPUT_IS, "frontier");
            g.mark_node(v, "frontier");
        }
    }
    result
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Being checked");
    t.legend("done", "Cache hit: not rebuilt");
    t.legend("frontier", "Rebuilt");
    t.legend("pivot", "Rebuilt, output unchanged");
    t.legend("target", "Edited");
    let g = t.graph("targets", &input["graph"]);
    let n = g.size();
    let names: Vec<String> = (0..n).map(|v| g.label(v).to_string()).collect();
    let mut needs: Vec<Vec<usize>> = vec![Vec::new(); n]; // the targets each target depends on
    for edge in g.edges() {
        needs[edge.v].push(edge.u);
    }
    let mut sources = input["sources"].as_string_vec();
    let costs = input["costs"].as_i64_vec();
    let order = build_order(n, &needs);
    let old = full_build(&order, &needs, &sources);
    let mut table = t.table("hashes", &names, &["inputs were", "inputs are", "output was", "output is"]);
    for v in 0..n {
        table.set_text(v, KEY_WAS, &hex4(old.keys[v]));
        table.set_text(v, OUTPUT_WAS, &hex4(old.outputs[v]));
    }
    let edit = &input["edit"];
    let edited = edit["target"].as_usize();
    sources[edited] = edit["source"].as_str().to_string();
    table.mark(edited, KEY_WAS, "target");
    t.note(format!("The source of {} is edited to: {}", names[edited], sources[edited]));
    let by_timestamp = input["rule"].as_str() == "timestamp";
    let plan = Plan { order: &order, needs: &needs, sources: &sources, old: &old };
    let result = incremental_build(&g, &mut table, &plan, edited, by_timestamp);
    let mut work = 0;
    let mut count = 0;
    let mut total = 0;
    for v in 0..n {
        total += costs[v];
        if result.rebuilt[v] {
            work += costs[v];
            count += 1;
        }
    }
    let of_n = format!("{count} of {n}");
    let of_total = format!("{work} of {total}");
    t.set("targets rebuilt", of_n.as_str());
    t.set("seconds of work", of_total.as_str());
    if by_timestamp && result.outputs == old.outputs {
        t.note(format!("By timestamps {of_n} targets were rebuilt, and every output came out as it was"));
    } else if count == n {
        t.note(format!(
            "Every target is built from {}, directly or through others, so all {n} are rebuilt: nothing is saved",
            names[edited]
        ));
    } else if count == 1 && result.outputs == old.outputs {
        t.note(format!(
            "{} was rebuilt and its output did not change, so the build stops there: 1 of {n} targets, {of_total} \
             seconds",
            names[edited]
        ));
    } else {
        t.note(format!("{of_n} targets were rebuilt, {of_total} seconds; the rest were cache hits"));
    }
}
