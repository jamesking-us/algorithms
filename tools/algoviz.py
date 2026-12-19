#!/usr/bin/env python3
"""Build, record, check and export traces.

    tools/algoviz.py record   [filter]            Regenerate golden traces from Python.
    tools/algoviz.py check    [filter] [--langs]  Run every language and compare with golden.
    tools/algoviz.py fuzz     [filter] [--runs N] Compare all languages on generated inputs.
    tools/algoviz.py export   <dir>    [filter]   Write the trace bundles the site loads.
    tools/algoviz.py coverage                     Print the topic x language matrix.

`filter` is a substring of the topic id, e.g. `sorting/` or `quicksort`.
"""

from __future__ import annotations

import argparse
import json
import math
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CATALOG = ROOT / "catalog"
BUILD = ROOT / "build"
LANGS = ["python", "cpp", "csharp", "java", "typescript", "go", "rust", "c"]
W = max(len(lang) for lang in LANGS)  # column width for a language name
TOLERANCE = 1e-9


# -- catalog ---------------------------------------------------------------------------


def topics(filter: str | None = None) -> list[dict]:
    found = []
    for path in sorted(CATALOG.rglob("topic.json")):
        topic = json.loads(path.read_text(encoding="utf-8"))
        topic["dir"] = path.parent
        expected = path.parent.relative_to(CATALOG).as_posix()
        if topic["id"] != expected:
            sys.exit(f"{path}: id is {topic['id']!r} but the directory says {expected!r}")
        if filter is None or filter in topic["id"]:
            found.append(topic)
    return found


def input_path(topic: dict, input_id: str) -> Path:
    return topic["dir"] / "inputs" / f"{input_id}.json"


def golden_path(topic: dict, input_id: str) -> Path:
    return topic["dir"] / "golden" / f"{input_id}.jsonl"


# -- building and running each language ------------------------------------------------


def sh(cmd: list[str], **kwargs) -> None:
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, **kwargs)
    if result.returncode != 0:
        sys.stdout.write(result.stdout)
        sys.stderr.write(result.stderr)
        sys.exit(f"command failed: {' '.join(str(c) for c in cmd)}")


def build(lang: str) -> None:
    if lang == "cpp":
        sh(["cmake", "-S", "impl/cpp", "-B", "build/cpp", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"])
        sh(["cmake", "--build", "build/cpp"])
    elif lang == "csharp":
        sh(["dotnet", "build", "impl/csharp/Algoviz/Algoviz.csproj", "-c", "Release",
            "-o", "build/csharp", "--nologo", "-v", "quiet"])
    elif lang == "java":
        sh(["gradle", "-p", "impl/java", "-q", "classes"])
    elif lang == "rust":
        sh(["cargo", "build", "--release", "--quiet", "--manifest-path", "impl/rust/Cargo.toml",
            "--target-dir", "build/rust"])
    elif lang == "c":
        sh(["cmake", "-S", "impl/c", "-B", "build/c", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"])
        sh(["cmake", "--build", "build/c", "--target", "algoviz-runner"])
    elif lang == "typescript":
        pass  # Node runs the .ts files directly, stripping the types; `npm test` type-checks them.
    elif lang == "go":
        # topics_gen.go registers every package under impl/go/topics. fmahash=n stops the compiler
        # fusing x*y + z into one multiply-add (it does on arm64), which would change the digits.
        sh(["go", "-C", "impl/go", "generate", "./cmd/algoviz-runner"])
        sh(["go", "-C", "impl/go", "build", "-gcflags=algoviz/...=-d=fmahash=n",
            "-o", "../../build/go/algoviz-runner", "./cmd/algoviz-runner"])


def runner(lang: str) -> list[str]:
    return {
        "python": [sys.executable, "impl/python/runner.py"],
        "cpp": ["build/cpp/algoviz-runner"],
        "csharp": ["dotnet", "build/csharp/Algoviz.dll"],
        "java": ["java", "-cp", "impl/java/build/classes/java/main", "algoviz.Runner"],
        "rust": ["build/rust/release/algoviz-runner"],
        "c": ["build/c/algoviz-runner"],
        "typescript": ["node", "impl/typescript/algoviz/runner.ts"],
        "go": ["build/go/algoviz-runner"],
    }[lang]


def run(lang: str, jobs: list[tuple[str, str, Path]], tag: str = "run") -> dict[tuple[str, str], Path]:
    """Run (topic id, input name, input path) jobs in one process; return the trace paths."""
    out_dir = BUILD / "traces" / tag / lang
    out_dir.mkdir(parents=True, exist_ok=True)
    outputs = {}
    lines = []
    for topic_id, name, path in jobs:
        out = out_dir / topic_id / f"{name}.jsonl"
        out.parent.mkdir(parents=True, exist_ok=True)
        if out.exists():
            out.unlink()
        outputs[(topic_id, name)] = out
        lines.append(f"{topic_id}\t{name}\t{path}\t{out}")
    manifest = out_dir / "manifest.tsv"
    manifest.write_text("\n".join(lines) + "\n", encoding="utf-8")
    sh(runner(lang) + [str(manifest)])
    return outputs


def preset_jobs(selected: list[dict], lang: str) -> list[tuple[str, str, Path]]:
    return [
        (topic["id"], entry["id"], input_path(topic, entry["id"]))
        for topic in selected
        if lang in topic.get("sources", {})
        for entry in topic["inputs"]
    ]


# -- reading and comparing traces ------------------------------------------------------


def read_trace(path: Path) -> tuple[dict, list[dict]]:
    with open(path, encoding="utf-8") as f:
        rows = [json.loads(line) for line in f if line.strip()]
    if not rows or rows[0].get("trace") != 1:
        raise ValueError(f"{path}: missing trace header")
    return rows[0], rows[1:]


def canonical(header: dict, events: list[dict]) -> tuple[dict, list[dict]]:
    header = {k: v for k, v in header.items() if k != "lang"}
    return header, [{k: v for k, v in e.items() if k != "line"} for e in events]


def same(a, b) -> bool:
    if isinstance(a, bool) or isinstance(b, bool):
        return a is b
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return math.isclose(a, b, rel_tol=TOLERANCE, abs_tol=TOLERANCE)
    if isinstance(a, dict) and isinstance(b, dict):
        return a.keys() == b.keys() and all(same(a[k], b[k]) for k in a)
    if isinstance(a, list) and isinstance(b, list):
        return len(a) == len(b) and all(same(x, y) for x, y in zip(a, b))
    return type(a) is type(b) and a == b


def difference(expected: tuple[dict, list[dict]], actual: tuple[dict, list[dict]]) -> str | None:
    """Describe the first difference between two canonical traces, or None."""
    if not same(expected[0], actual[0]):
        return f"header differs: expected {expected[0]}, got {actual[0]}"
    for index, (e, a) in enumerate(zip(expected[1], actual[1])):
        if not same(e, a):
            return f"event {index} differs:\n      expected {json.dumps(e)}\n      got      {json.dumps(a)}"
    if len(expected[1]) != len(actual[1]):
        return f"expected {len(expected[1])} events, got {len(actual[1])}"
    return None


def write_jsonl(path: Path, header: dict, events: list[dict]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        for row in [header, *events]:
            f.write(json.dumps(row, ensure_ascii=False) + "\n")


# -- commands --------------------------------------------------------------------------


def cmd_record(args) -> None:
    selected = topics(args.filter)
    outputs = run("python", preset_jobs(selected, "python"))
    for topic in selected:
        keep = {f"{entry['id']}.jsonl" for entry in topic["inputs"]}
        golden_dir = topic["dir"] / "golden"
        if golden_dir.exists():
            for stale in golden_dir.glob("*.jsonl"):
                if stale.name not in keep:
                    stale.unlink()
    for (topic_id, name), path in outputs.items():
        header, events = canonical(*read_trace(path))
        topic = next(t for t in selected if t["id"] == topic_id)
        write_jsonl(golden_path(topic, name), header, events)
        print(f"recorded {topic_id} {name}: {len(events)} events")


def check(selected: list[dict], langs: list[str]) -> dict[str, dict[tuple[str, str], Path]]:
    """Compare every language with the golden traces. Exit on any difference."""
    failures = 0
    all_outputs = {}
    for lang in langs:
        jobs = preset_jobs(selected, lang)
        if not jobs:
            continue
        build(lang)
        outputs = run(lang, jobs)
        all_outputs[lang] = outputs
        bad = 0
        for (topic_id, name), path in outputs.items():
            topic = next(t for t in selected if t["id"] == topic_id)
            golden = golden_path(topic, name)
            if not golden.exists():
                problem = "no golden trace; run `tools/algoviz.py record`"
            else:
                try:
                    problem = difference(canonical(*read_trace(golden)), canonical(*read_trace(path)))
                except (ValueError, json.JSONDecodeError) as error:
                    problem = f"unreadable trace: {error}"
            if problem:
                bad += 1
                print(f"FAIL {lang:{W}} {topic_id} {name}\n    {problem}")
        print(f"{lang:{W}} {len(outputs) - bad}/{len(outputs)} traces match golden")
        failures += bad
    if failures:
        sys.exit(f"{failures} trace(s) do not match")
    return all_outputs


def cmd_check(args) -> None:
    check(topics(args.filter), args.langs)


def cmd_fuzz(args) -> None:
    """Generate inputs with impl/python/fuzzing/ and require identical traces from all languages."""
    sys.path.insert(0, str(ROOT / "impl" / "python"))
    from algoviz import Prng
    from fuzzing import GENERATORS

    selected = topics(args.filter)
    fuzz_dir = BUILD / "fuzz-inputs"
    jobs_by_topic: dict[str, list[tuple[str, str, Path]]] = {}
    missing = [topic["id"] for topic in selected if topic["id"] not in GENERATORS]
    if missing:
        sys.exit("no fuzz generator in impl/python/fuzzing/ for: " + ", ".join(missing))
    for topic in selected:
        prng = Prng(args.seed)
        jobs = []
        for index in range(args.runs):
            path = fuzz_dir / topic["id"] / f"fuzz-{index}.json"
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(json.dumps(GENERATORS[topic["id"]](prng)), encoding="utf-8")
            jobs.append((topic["id"], f"fuzz-{index}", path))
        jobs_by_topic[topic["id"]] = jobs

    # Python is the reference: every other language present for a topic must match it, and so
    # each other. It runs even when --langs leaves it out.
    reference = run("python", [job for topic in selected for job in jobs_by_topic[topic["id"]]], tag="fuzz")
    print(f"{'python':{W}} generated {len(reference)} reference traces")
    failures = 0
    for lang in args.langs:
        if lang == "python":
            continue
        jobs = [
            job
            for topic in selected
            if lang in topic.get("sources", {})
            for job in jobs_by_topic[topic["id"]]
        ]
        if not jobs:
            continue
        build(lang)
        outputs = run(lang, jobs, tag="fuzz")
        bad = 0
        for key, path in outputs.items():
            problem = difference(canonical(*read_trace(reference[key])), canonical(*read_trace(path)))
            if problem:
                bad += 1
                print(f"FAIL {lang:{W}} {key[0]} {key[1]}\n    {problem}")
        print(f"{lang:{W}} {len(outputs) - bad}/{len(outputs)} fuzz traces match Python")
        failures += bad
    if failures:
        sys.exit(f"{failures} fuzz trace(s) do not match")


def cmd_export(args) -> None:
    """Write one bundle per topic and input: the events plus each language's line numbers."""
    selected = topics(args.filter)
    outputs = check(selected, LANGS)
    out_dir = Path(args.dir).resolve()
    index = []
    for topic in selected:
        langs = [lang for lang in LANGS if lang in topic.get("sources", {})]
        for entry in topic["inputs"]:
            key = (topic["id"], entry["id"])
            header, events = canonical(*read_trace(golden_path(topic, entry["id"])))
            lines = {}
            for lang in langs:
                _, lang_events = read_trace(outputs[lang][key])
                lines[lang] = [e.get("line", 0) for e in lang_events]
            data = json.loads((topic["dir"] / "inputs" / f"{entry['id']}.json").read_text(encoding="utf-8"))
            bundle = {"topic": topic["id"], "input": entry["id"], "data": data, "events": events, "lines": lines}
            path = out_dir / topic["id"] / f"{entry['id']}.json"
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(json.dumps(bundle, separators=(",", ":"), ensure_ascii=False), encoding="utf-8")
        index.append({k: v for k, v in topic.items() if k != "dir"})
    if args.filter is None:
        write_python_archive(out_dir / "_python.zip")
        write_lab(out_dir / "_lab.json")
    print(f"exported {len(index)} topic(s) to {out_dir}")


def write_lab(path: Path) -> None:
    """Measured operation counts against input size, for the site's complexity lab."""
    import lab

    titles = {topic["id"]: topic["title"] for topic in topics(None)}
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps({"labs": lab.build(titles)}, separators=(",", ":"), ensure_ascii=False), encoding="utf-8")


def cmd_lab(args) -> None:
    out = Path(args.out).resolve()
    write_lab(out)
    print(f"wrote {out}")


def write_python_archive(path: Path) -> None:
    """The Python tracer and every Python topic in one archive, for running a topic in the browser."""
    root = ROOT / "impl" / "python"
    path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
        for package in ("algoviz", "topics"):
            for source in sorted((root / package).rglob("*.py")):
                # A fixed timestamp, so the archive is the same whenever it is built.
                info = zipfile.ZipInfo(source.relative_to(root).as_posix(), date_time=(2020, 1, 1, 0, 0, 0))
                info.compress_type = zipfile.ZIP_DEFLATED
                archive.writestr(info, source.read_bytes())


def cmd_coverage(args) -> None:
    """One row per topic, one column per language, and how many topics each language has."""
    selected = topics(None)
    totals = dict.fromkeys(LANGS, 0)
    print(f"{'topic':44} " + " ".join(f"{lang:{W}}" for lang in LANGS))
    for topic in selected:
        cells = []
        for lang in LANGS:
            source = topic.get("sources", {}).get(lang)
            present = bool(source) and (ROOT / source).exists()
            totals[lang] += present
            cells.append(f"{'yes' if present else '-':{W}}")
        print(f"{topic['id']:44} " + " ".join(cells))
    print(f"{f'{len(selected)} topic(s)':44} " + " ".join(f"{totals[lang]:<{W}}" for lang in LANGS))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("record")
    p.add_argument("filter", nargs="?")
    p.set_defaults(func=cmd_record)

    p = sub.add_parser("check")
    p.add_argument("filter", nargs="?")
    p.add_argument("--langs", nargs="+", default=LANGS, choices=LANGS)
    p.set_defaults(func=cmd_check)

    p = sub.add_parser("fuzz")
    p.add_argument("filter", nargs="?")
    p.add_argument("--langs", nargs="+", default=LANGS, choices=LANGS)
    p.add_argument("--runs", type=int, default=20)
    p.add_argument("--seed", type=int, default=2024)
    p.set_defaults(func=cmd_fuzz)

    p = sub.add_parser("export")
    p.add_argument("dir")
    p.add_argument("filter", nargs="?")
    p.set_defaults(func=cmd_export)

    p = sub.add_parser("lab")
    p.add_argument("out", help="file to write the measurements to")
    p.set_defaults(func=cmd_lab)

    p = sub.add_parser("coverage")
    p.set_defaults(func=cmd_coverage)

    args = parser.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
