#!/usr/bin/env python3
"""Create the files for a new topic: catalog entry, lesson and a stub in each language.

    tools/new_topic.py sorting/bubble-sort "Bubble sort" --module D --tier 1

Then follow docs/adding-a-topic.md.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def pascal(segment: str) -> str:
    return "".join(word[0].upper() + word[1:] for word in segment.split("-"))


def paths(topic_id: str) -> dict[str, str]:
    """Where each language keeps the topic. The runners find topics by these names."""
    *dirs, name = topic_id.split("/")
    snake_dirs = "/".join(d.replace("-", "_") for d in dirs)
    snake = name.replace("-", "_")
    return {
        "python": f"impl/python/topics/{snake_dirs}/{snake}.py",
        "cpp": f"impl/cpp/topics/{snake_dirs}/{snake}.cpp",
        "csharp": f"impl/csharp/Topics/{'/'.join(pascal(d) for d in dirs)}/{pascal(name)}.cs",
        "java": f"impl/java/src/main/java/topics/{'/'.join(d.replace('-', '') for d in dirs)}/{pascal(name)}.java",
        "typescript": f"impl/typescript/topics/{topic_id}.ts",
        "go": f"impl/go/topics/{topic_id}/{name}.go",
        "rust": f"impl/rust/src/topics/{snake_dirs}/{snake}.rs",
        "c": f"impl/c/topics/{snake_dirs}/{snake}.c",
    }


def stubs(topic_id: str, title: str) -> dict[str, str]:
    *dirs, name = topic_id.split("/")
    namespace = ".".join(pascal(d) for d in dirs)
    package = ".".join(d.replace("-", "") for d in dirs)
    cls = pascal(name)
    return {
        "python": f'''"""{title}."""

from algoviz import Tracer


def run(input: dict, t: Tracer) -> None:
    raise NotImplementedError
''',
        "cpp": f'''// {title}.
#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {{

void run(const Json& input, Tracer& t) {{
  (void)input;
  (void)t;
}}

ALGOVIZ_TOPIC("{topic_id}", run)

}}  // namespace
''',
        "csharp": f'''// {title}.
using System.Text.Json;
using Algoviz;

namespace Topics.{namespace};

public static class {cls}
{{
    public static void Run(JsonElement input, Tracer t)
    {{
        throw new NotImplementedException();
    }}
}}
''',
        "java": f'''// {title}.
package topics.{package};

import algoviz.Json;
import algoviz.Tracer;

public final class {cls} {{
    private {cls}() {{}}

    public static void run(Json input, Tracer t) {{
        throw new UnsupportedOperationException();
    }}
}}
''',
        "typescript": f'''// {title}.
import type {{ Tracer }} from '#algoviz';

export function run(_input: unknown, _t: Tracer): void {{
  throw new Error('not implemented');
}}
''',
        "go": f'''// {title}.
package {name.replace("-", "")}

import "algoviz"

func Run(input algoviz.JSON, t *algoviz.Tracer) {{
	panic("not implemented")
}}
''',
        "rust": f'''//! {title}.

use algoviz::prelude::*;

pub fn run(_input: &Json, _t: &Tracer) {{
    unimplemented!()
}}
''',
        "c": f'''// {title}.
#include "algoviz/topic.h"

static void run(const AvJson *input, AvTracer *t) {{
  (void)input;
  (void)t;
}}

ALGOVIZ_TOPIC("{topic_id}", run);
''',
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("id", help="module-dir/topic-name, e.g. sorting/bubble-sort")
    parser.add_argument("title")
    parser.add_argument("--module", required=True, help="module letter from catalog/modules.json")
    parser.add_argument("--tier", type=int, required=True, choices=[1, 2, 3])
    args = parser.parse_args()

    topic_dir = ROOT / "catalog" / args.id
    if topic_dir.exists():
        sys.exit(f"{topic_dir} already exists")
    sources = paths(args.id)
    topic = {
        "id": args.id,
        "title": args.title,
        "module": args.module,
        "tier": args.tier,
        "summary": "TODO: one sentence.",
        "complexity": {"best": "", "average": "", "worst": "", "space": ""},
        "inputs": [{"id": "example", "title": "Example"}],
        "sources": sources,
    }
    (topic_dir / "inputs").mkdir(parents=True)
    (topic_dir / "topic.json").write_text(json.dumps(topic, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    (topic_dir / "inputs" / "example.json").write_text("{}\n", encoding="utf-8")
    (topic_dir / "lesson.md").write_text(
        "## The idea\n\n## Why it works\n\n## Cost\n\n## Pitfalls\n\n## In practice\n", encoding="utf-8")
    for lang, text in stubs(args.id, args.title).items():
        path = ROOT / sources[lang]
        path.parent.mkdir(parents=True, exist_ok=True)
        if lang == "python":
            package = path.parent
            while package != ROOT / "impl" / "python":
                (package / "__init__.py").touch()
                package = package.parent
        path.write_text(text, encoding="utf-8")
        print(f"created {sources[lang]}")
    print(f"created catalog/{args.id}/")


if __name__ == "__main__":
    main()
