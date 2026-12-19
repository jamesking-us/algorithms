//! Run topics and write their traces.
//!
//! Usage: algoviz-runner <manifest>
//! Each manifest line is: topic-id <TAB> input-name <TAB> input-path <TAB> output-path

// Topics are teaching code that mirrors the other languages line for line, so an index loop that
// reads like the textbook (and like the Python) is preferred to an iterator chain.
#![allow(clippy::needless_range_loop)]

use std::fs::{self, File};
use std::io::BufWriter;
use std::panic::{self, AssertUnwindSafe};
use std::path::Path;
use std::process::ExitCode;

use algoviz::{Json, TopicFn, Tracer};

/// The topics, one module per file under src/topics/, listed by build.rs: adding a topic is
/// adding its file. `TOPICS` pairs each id with its `run`.
mod topics {
    include!(concat!(env!("OUT_DIR"), "/topics.rs"));
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 2 {
        eprintln!("usage: algoviz-runner <manifest>");
        return ExitCode::from(2);
    }
    let manifest = match fs::read_to_string(&args[1]) {
        Ok(text) => text,
        Err(error) => {
            eprintln!("cannot read {}: {error}", args[1]);
            return ExitCode::FAILURE;
        }
    };
    for line in manifest.lines().filter(|line| !line.trim().is_empty()) {
        let parts: Vec<&str> = line.split('\t').collect();
        let [topic, input_name, input_path, output_path] = parts[..] else {
            eprintln!("bad manifest line: {line}");
            return ExitCode::FAILURE;
        };
        let Some(&(_, run)) = topics::TOPICS.iter().find(|(id, _)| *id == topic) else {
            eprintln!("unknown topic: {topic}");
            return ExitCode::FAILURE;
        };
        if let Err(error) = run_one(topic, input_name, input_path, output_path, run) {
            eprintln!("{topic} {input_name}: {error}");
            return ExitCode::FAILURE;
        }
    }
    ExitCode::SUCCESS
}

fn run_one(topic: &str, input_name: &str, input_path: &str, output_path: &str, run: TopicFn) -> Result<(), String> {
    let text = fs::read_to_string(input_path).map_err(|e| format!("cannot read {input_path}: {e}"))?;
    let input = Json::parse(&text)?;
    if let Some(dir) = Path::new(output_path).parent() {
        fs::create_dir_all(dir).map_err(|e| format!("cannot create {}: {e}", dir.display()))?;
    }
    let out = File::create(output_path).map_err(|e| format!("cannot write {output_path}: {e}"))?;
    let tracer = Tracer::new(BufWriter::new(out));
    tracer.header(topic, input_name);
    // A topic reports bad input by panicking; the panic message has already been printed.
    panic::catch_unwind(AssertUnwindSafe(|| run(&input, &tracer))).map_err(|_| "the topic panicked".to_string())?;
    tracer.flush().map_err(|e| format!("cannot write {output_path}: {e}"))
}

#[cfg(test)]
mod tests {
    use std::path::{Path, PathBuf};

    use super::*;

    fn root() -> PathBuf {
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../..")
    }

    fn rust_source(id: &str) -> String {
        format!("impl/rust/src/topics/{}.rs", id.replace('-', "_"))
    }

    /// Every topic file names a topic of the catalog, whose `sources` lists that file.
    #[test]
    fn every_topic_is_in_the_catalog() {
        assert!(!topics::TOPICS.is_empty());
        for (id, _) in topics::TOPICS {
            let path = root().join("catalog").join(id).join("topic.json");
            let text = fs::read_to_string(&path).unwrap_or_else(|_| panic!("{id}: there is no {}", path.display()));
            let topic = Json::parse(&text).unwrap();
            assert_eq!(topic["id"].as_str(), *id);
            assert_eq!(
                topic["sources"]["rust"].as_str(),
                rust_source(id),
                "{id}: the rust entry of sources"
            );
        }
    }

    /// Every catalog entry for Rust has its topic file.
    #[test]
    fn every_rust_source_in_the_catalog_is_a_topic() {
        let mut stack = vec![root().join("catalog")];
        while let Some(dir) = stack.pop() {
            for entry in fs::read_dir(&dir).unwrap() {
                let path = entry.unwrap().path();
                if path.is_dir() {
                    stack.push(path);
                } else if path.file_name().is_some_and(|name| name == "topic.json") {
                    let topic = Json::parse(&fs::read_to_string(&path).unwrap()).unwrap();
                    if let Some(source) = topic["sources"].get("rust") {
                        let id = topic["id"].as_str();
                        assert_eq!(source.as_str(), rust_source(id), "{id}: the rust entry of sources");
                        assert!(
                            topics::TOPICS.iter().any(|(known, _)| *known == id),
                            "{id}: no {}",
                            source.as_str()
                        );
                    }
                }
            }
        }
    }
}
