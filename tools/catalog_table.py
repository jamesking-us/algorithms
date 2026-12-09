"""Rewrite the catalog table in ROADMAP.md from catalog/modules.json.

    python3 tools/catalog_table.py

The table sits between the `<!-- catalog:start -->` and `<!-- catalog:end -->` markers, and the
totals line after it is rewritten too. Topics already in the catalog are not marked: the
catalog itself (`algoviz.py coverage`) is the record of what exists.
"""

from __future__ import annotations

import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main() -> None:
    modules = json.loads((ROOT / "catalog" / "modules.json").read_text(encoding="utf-8"))["modules"]
    rows = ["| Module | Tier 1 | Tier 2 | Tier 3 |", "|---|---|---|---|"]
    totals = [0, 0, 0]
    for module in modules:
        cells = []
        for tier in (1, 2, 3):
            titles = [t["title"] for t in module["topics"] if t["tier"] == tier]
            totals[tier - 1] += len(titles)
            cells.append(" · ".join(titles) or "—")
        rows.append(f"| **{module['letter']}. {module['name']}** | " + " | ".join(cells) + " |")
    path = ROOT / "ROADMAP.md"
    text = path.read_text(encoding="utf-8")
    text = re.sub(
        r"(<!-- catalog:start -->\n).*?(\n<!-- catalog:end -->)",
        lambda m: m.group(1) + "\n".join(rows) + m.group(2),
        text,
        flags=re.S,
    )
    total = sum(totals)
    text = re.sub(
        r"\*\*Totals:\*\* .*?\*\*\d+ topics\*\*, which is\n\d+ implementations",
        f"**Totals:** {totals[0]} Tier 1 + {totals[1]} Tier 2 + {totals[2]} Tier 3 = **{total} topics**, which is\n{4 * total} implementations",
        text,
        flags=re.S,
    )
    path.write_text(text, encoding="utf-8")
    print(f"{total} topics in {len(modules)} modules")


if __name__ == "__main__":
    main()
