"""Run topics and write their traces.

Usage: python3 runner.py <manifest>

Each manifest line is: topic-id <TAB> input-name <TAB> input-path <TAB> output-path
"""

import importlib
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from algoviz import Tracer  # noqa: E402


def load_topic(topic_id: str):
    """`sorting/quick-sort` is implemented by the module `topics.sorting.quick_sort`."""
    return importlib.import_module("topics." + topic_id.replace("/", ".").replace("-", "_"))


def main() -> None:
    for line in Path(sys.argv[1]).read_text(encoding="utf-8").splitlines():
        if not line.strip():
            continue
        topic_id, input_name, input_path, output_path = line.split("\t")
        data = json.loads(Path(input_path).read_text(encoding="utf-8"))
        Path(output_path).parent.mkdir(parents=True, exist_ok=True)
        with open(output_path, "w", encoding="utf-8") as out:
            tracer = Tracer(out)
            tracer.header(topic_id, input_name)
            load_topic(topic_id).run(data, tracer)


if __name__ == "__main__":
    main()
