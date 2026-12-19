//! Tests for the tracer library itself: Prng and fmath against the shared vectors, JSON, events,
//! and the calls behind spec/tracer-vectors.json.

use std::fs;
use std::path::PathBuf;

use algoviz::prelude::*;

fn spec(name: &str) -> Json {
    let path = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../../spec").join(name);
    Json::parse(&fs::read_to_string(&path).unwrap_or_else(|e| panic!("cannot read {}: {e}", path.display()))).unwrap()
}

/// The events of a trace, without their line numbers.
fn events(t: &Tracer) -> Vec<Json> {
    t.output()
        .lines()
        .map(|line| {
            let event = Json::parse(line).unwrap();
            let fields = event.as_object();
            assert_eq!(fields.last().unwrap().0, "line", "line comes last: {line}");
            assert!(fields.last().unwrap().1.as_i64() > 0);
            Json::Object(fields[..fields.len() - 1].to_vec())
        })
        .collect()
}

/// Equal as JSON values: key order is irrelevant and 1 is 1.0, as in tools/algoviz.py.
fn same(a: &Json, b: &Json) -> bool {
    match (a, b) {
        (Json::Int(_) | Json::Real(_), Json::Int(_) | Json::Real(_)) => {
            let (x, y) = (a.as_f64(), b.as_f64());
            (x - y).abs() <= 1e-9_f64.max(1e-9 * x.abs().max(y.abs()))
        }
        (Json::Array(x), Json::Array(y)) => x.len() == y.len() && x.iter().zip(y).all(|(p, q)| same(p, q)),
        (Json::Object(x), Json::Object(y)) => {
            x.len() == y.len() && x.iter().all(|(k, v)| b.get(k).is_some_and(|w| same(v, w)))
        }
        _ => a == b,
    }
}

#[test]
fn prng_matches_the_shared_vectors() {
    let spec = spec("prng-vectors.json");
    assert!(!spec["vectors"].is_empty());
    for vector in spec["vectors"].as_array() {
        let seed: u64 = vector["seed"].as_str().parse().unwrap();
        let mut a = Prng::new(seed);
        for expected in vector["next_u64"].as_array() {
            assert_eq!(a.next_u64(), expected.as_str().parse::<u64>().unwrap());
        }
        let mut b = Prng::new(seed);
        for expected in vector["next_int_100"].as_array() {
            assert_eq!(b.next_int(100), expected.as_i64());
        }
        let mut c = Prng::new(seed);
        for expected in vector["next_double"].as_array() {
            assert_eq!(c.next_double().to_bits(), expected.as_f64().to_bits());
        }
        let mut d = Prng::new(seed);
        let mut items: Vec<i64> = (0..10).collect();
        d.shuffle(&mut items);
        assert_eq!(items, vector["shuffle_0_to_9"].as_i64_vec());
        let mut g = Prng::new(seed);
        for expected in vector["next_gaussian"].as_array() {
            assert_eq!(g.next_gaussian().to_bits(), expected.as_f64().to_bits());
        }
    }
}

#[test]
fn next_int_returns_the_type_of_its_bound() {
    let mut a = Prng::new(7);
    let mut b = Prng::new(7);
    let index: usize = a.next_int(10usize);
    assert_eq!(index as i64, b.next_int(10i64));
}

#[test]
fn fmath_matches_the_shared_vectors_bit_for_bit() {
    let spec = spec("fmath-vectors.json");
    let functions = &spec["functions"];
    type Function = fn(f64) -> f64;
    let cases: [(&str, Function); 6] = [
        ("exp", fmath::exp),
        ("log", fmath::log),
        ("sin", fmath::sin),
        ("cos", fmath::cos),
        ("tanh", fmath::tanh),
        ("sigmoid", fmath::sigmoid),
    ];
    for (name, f) in cases {
        assert!(!functions[name].is_empty(), "no vectors for {name}");
        for entry in functions[name].as_array() {
            let (x, expected) = (entry[0].as_f64(), entry[1].as_f64());
            assert_eq!(
                f(x).to_bits(),
                expected.to_bits(),
                "{name}({x:?}) = {:?}, expected {expected:?}",
                f(x)
            );
        }
    }
}

#[test]
fn json_round_trip() {
    let text =
        r#"{"a":[1,-2,3.5,true,false,null],"s":"q\"\\\n\u00e9\ud83d\ude00","o":{"k":1e-7},"big":12345678901234}"#;
    let value = Json::parse(text).unwrap();
    assert_eq!(value["a"][0].as_i64(), 1);
    assert_eq!(value["a"][1], Json::Int(-2));
    assert_eq!(value["a"][2].as_f64(), 3.5);
    assert!(value["a"][3].as_bool());
    assert!(value["a"][5].is_null());
    assert_eq!(value["s"].as_str(), "q\"\\\né😀");
    assert_eq!(value["o"]["k"].as_f64(), 1e-7);
    assert_eq!(value["big"].as_i64(), 12345678901234);
    assert!(value["missing"].is_null());
    let again = Json::parse(&value.dump()).unwrap();
    assert_eq!(again, value);
    assert_eq!(again.dump(), value.dump());
    assert!(Json::parse("[1,2").is_err());
    assert!(Json::parse("{} x").is_err());
}

#[test]
fn numbers_and_strings_are_written_as_json() {
    let cases: Vec<(Json, &str)> = vec![
        (Json::from(3), "3"),
        (Json::from(-7i64), "-7"),
        (Json::from(2.5), "2.5"),
        (Json::from(3.0), "3.0"),
        (Json::from(-0.0), "-0.0"),
        (Json::from(0.1 + 0.2), "0.30000000000000004"),
        (Json::from(1e-7), "1e-7"),
        (Json::from(1e300), "1e300"),
        (Json::from(f64::MIN_POSITIVE), "2.2250738585072014e-308"),
        (
            Json::from("tab\there \"q\" \\ \u{1} ∞"),
            r#""tab\there \"q\" \\ \u0001 ∞""#,
        ),
        (Json::from(vec![Some(1), None]), "[1,null]"),
    ];
    for (value, text) in cases {
        assert_eq!(value.dump(), text);
        assert!(same(&Json::parse(text).unwrap(), &value));
    }
}

#[test]
#[should_panic(expected = "finite")]
fn a_trace_refuses_nan() {
    Json::from(f64::NAN).dump();
}

#[test]
fn events_carry_the_caller_line() {
    let t = Tracer::in_memory();
    let mut a = t.array("a", vec![3, 1, 2]);
    let line = line!() + 1;
    assert!(a.less(1, 0));
    a.swap(0, 1);
    assert_eq!(a.values(), &[1, 3, 2]);
    let lines: Vec<Json> = t.output().lines().map(|l| Json::parse(l).unwrap()).collect();
    assert_eq!(lines.len(), 3);
    assert_eq!(lines[1]["op"].as_str(), "array.compare");
    assert_eq!(lines[1]["line"].as_i64(), line as i64);
    assert_eq!(lines[2]["line"].as_i64(), line as i64 + 1);

    let silent = Tracer::none();
    let mut b = silent.array("b", vec![2, 1]);
    b.swap(0, 1);
    assert_eq!(b.values(), &[1, 2]);
    assert_eq!(silent.output(), "");
}

#[test]
fn pause_skips_events() {
    let t = Tracer::in_memory();
    t.note("one");
    t.pause();
    t.note("two");
    t.resume();
    t.note("three");
    let texts: Vec<String> = events(&t).iter().map(|e| e["text"].as_str().to_string()).collect();
    assert_eq!(texts, ["one", "three"]);
}

#[test]
#[should_panic(expected = "already used by a array")]
fn an_id_names_one_kind_of_structure() {
    let t = Tracer::in_memory();
    let _a = t.array("x", vec![1]);
    let _q = t.queue::<i64>("x");
}

#[test]
fn general_events() {
    let t = Tracer::in_memory();
    t.legend("done", "Alive");
    t.set("n", 3);
    t.set("s", "x");
    t.set("list", vec![1.5, 2.0]);
    t.set("gone", Json::Null);
    t.enter("f", &[("lo", 0.into()), ("name", "b".into())]);
    t.exit();
    let expected = [
        r#"{"op":"legend","state":"done","name":"Alive"}"#,
        r#"{"op":"var","name":"n","value":3}"#,
        r#"{"op":"var","name":"s","value":"x"}"#,
        r#"{"op":"var","name":"list","value":[1.5,2]}"#,
        r#"{"op":"var","name":"gone","value":null}"#,
        r#"{"op":"call","name":"f","args":{"lo":0,"name":"b"}}"#,
        r#"{"op":"return"}"#,
    ];
    let got = events(&t);
    assert_eq!(got.len(), expected.len());
    for (event, text) in got.iter().zip(expected) {
        assert!(same(event, &Json::parse(text).unwrap()), "{event} != {text}");
    }
}

#[test]
fn structures_record_what_is_done_to_them() {
    let t = Tracer::in_memory();
    let mut text = t.text("s", "abc");
    text.splice(1, 1, "XY");
    text.insert(0, ">");
    text.remove(4, 1);
    text.set(0, '<');
    assert_eq!(text.as_str(), "<aXY");
    text.clear();
    assert_eq!(text.size(), 0);

    let mut grid = t.grid("g", &Json::parse(r#"{"cells": ["..#", "..."]}"#).unwrap());
    assert!(grid.is_wall(0, 2));
    let open: Vec<usize> = grid.neighbors(grid.cell(1, 2)).collect();
    assert_eq!(open, [grid.cell(1, 1)]);
    grid.set_real(1, 1, 2.75);
    assert_eq!(grid.value(1, 1), 2);
    let mut table = t.table("log", NO_LABELS, &["a", "b"]);
    assert_eq!(table.add_labelled_row("first"), 0);
    table.set_text(0, 1, "∞");

    let mut nodes = t.nodes("tree", "tree");
    let root = nodes.create(5);
    let left = nodes.create_labelled(2, "two");
    nodes.set_left(root, left);
    assert_eq!(nodes.left(root), Some(left));
    nodes.set_left(root, None);
    assert_eq!(nodes.left(root), None);
    nodes.pointer("root", root);
    nodes.pointer("cur", None);
    let b = nodes.create_keys(vec![10, 20]);
    nodes.set_children(b, vec![root, left]);
    assert_eq!(nodes.key(b, 1), 20);
    nodes.free(left);

    let mut buckets = t.buckets("table", 3);
    buckets.put(1, 7);
    buckets.put_value_labelled(1, 8, 80, "eight");
    assert_eq!(buckets.key(1, 1), 8);
    assert_eq!(buckets.value(1, 1), 80);
    buckets.remove(1, 0);
    buckets.resize(5);
    assert_eq!(buckets.count(), 5);

    let mut pegs = t.pegs("towers", &["A", "B", "C"], 3);
    pegs.move_disc(0, 2);
    assert_eq!((pegs.top(0), pegs.top(2), pegs.height(0)), (2, 1, 2));

    let mut pq = t.priority_queue::<usize>("pq");
    pq.push(4, 1.0);
    pq.push(2, 1);
    pq.push(9, 0.5);
    assert_eq!([pq.pop(), pq.pop(), pq.pop()], [9, 2, 4]);

    let ops: Vec<String> = events(&t).iter().map(|e| e["op"].as_str().to_string()).collect();
    assert_eq!(ops.iter().filter(|op| *op == "text.splice").count(), 5);
    assert!(ops.contains(&"grid.add_row".to_string()));
    assert!(ops.contains(&"nodes.children".to_string()));
    assert!(ops.contains(&"pegs.move".to_string()));
}

/// The calls behind spec/tracer-vectors.json, as in impl/python/tests/test_tracer_extensions.py.
fn record_extensions(t: &Tracer) {
    let mut g = t.empty_graph_with_layout("history", true, "layers");
    let a = g.add_node("A");
    let b = g.add_node_at("B", 0.5, 0.25);
    g.add_edge(a, b);
    let c = g.add_node("C");
    g.add_weighted_edge(b, c, 2.5);
    g.add_edge(a, c);
    g.remove_edge(a, b);
    assert_eq!(g.size(), 3);
    assert_eq!(
        g.edges(),
        &[
            Edge {
                u: 1,
                v: 2,
                weight: 2.5
            },
            Edge {
                u: 0,
                v: 2,
                weight: 1.0
            }
        ]
    );
    let next: Vec<usize> = g.neighbors(a).collect();
    assert_eq!(next, [2]);

    let spec = Json::parse(r#"{"directed":false,"nodes":[{"label":"X"},{"label":"Y"}],"edges":[[0,1]]}"#).unwrap();
    let mut h = t.graph_with_layout("h", &spec, "layers-down");
    h.remove_edge(1, 0);
    assert!(h.edges().is_empty());

    let options = PlotOptions {
        log_y: true,
        y_range: Some((1.0, 1000.0)),
        steps: &["queue"],
    };
    let chart = t.plot_with("chart", &["cost", "queue"], "step", "size", &options);
    chart.add("queue", 1, 4);
    chart.reference("budget", 250.5);
    chart.clear_reference("budget");

    let plane = t.plane(
        "region",
        &Json::parse(r#"{"x_min":0,"x_max":1,"y_min":0,"y_max":1}"#).unwrap(),
    );
    plane.set_field_scaled(2, 2, |x, y| x + y, false, 0, 4);
    plane.path_fill("box", &[(0.25, 0.25), (0.75, 0.25), (0.75, 0.75)], false, "tree", true);

    let mut q = t.symbol_queue("ready");
    q.push("P1");
    q.push("P2");
    assert_eq!(q.pop(), "P1");
    let mut words = t.symbol_list("words");
    words.append("cat");
    let mut jobs = t.symbol_priority_queue("jobs");
    jobs.push("b", 2);
    jobs.push("a", 2);
    jobs.push("c", 1);
    assert_eq!(jobs.pop(), "c");
    assert_eq!(jobs.pop(), "a");

    let mut counts = t.labelled_array("counts", vec![3, 0, 2], &["a", "b", "c"]);
    counts.swap(0, 2);
}

#[test]
fn extensions_match_the_shared_vectors() {
    let t = Tracer::in_memory();
    record_extensions(&t);
    let expected = spec("tracer-vectors.json");
    let expected = expected["events"].as_array();
    let got = events(&t);
    assert_eq!(got.len(), expected.len());
    for (event, want) in got.iter().zip(expected) {
        assert!(same(event, want), "got {event}\nexpected {want}");
    }
}
