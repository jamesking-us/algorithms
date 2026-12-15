"""Context compaction, prompt caching, the repo map, tool search, search-and-replace edits, permission
rules and Myers diff, each checked against an independent reference."""

import fnmatch
import io
import json
import re

import numpy as np
from hypothesis import example, given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p7_context import catalogue, conversation, repository, session
from topics.agents import permission_rules, search_replace_edit, tool_search
from topics.language_models import context_compaction, prompt_caching, repo_map
from topics.strings import myers_diff

seeds = st.integers(min_value=0, max_value=2**63)


def recorded(run, data: dict) -> list[dict]:
    """The events a topic records for an input."""
    out = io.StringIO()
    run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


# -- context compaction --------------------------------------------------------------------


def compact_by_lists(data: dict) -> tuple[list[int], int]:
    """The same three strategies on a plain list of blocks that is rebuilt at every step. Return
    the tokens each turn's slot ends up holding and the number of decisions lost."""
    blocks = []  # (slot, tokens, decisions carried, is a cleared-able tool result)
    lost = 0
    folded = -1
    for i, turn in enumerate(data["turns"]):
        blocks.append((i, turn["tokens"], [i] if "decision" in turn else [], turn["kind"] == "tool"))
        cut = i - data["keep_recent"]
        over = sum(b[1] for b in blocks) > data["threshold"]
        if data["strategy"] == "summarise" and over and cut > folded:
            old = [b for b in blocks if b[0] <= cut]
            kept = [d for b in old for d in b[2]]
            blocks = [b for b in blocks if b[0] > cut]
            if kept:
                blocks.insert(0, (cut, data["summary_line_tokens"] * len(kept), kept, False))
            folded = cut
        elif data["strategy"] == "clear-tool-results" and over:
            edited = []
            for b in blocks:
                if b[0] <= cut and b[3] and b[1] > data["placeholder_tokens"]:
                    lost += len(b[2])
                    b = (b[0], data["placeholder_tokens"], [], True)
                edited.append(b)
            blocks = edited
        while sum(b[1] for b in blocks) > data["window"] and blocks[0][0] < i:
            lost += len(blocks[0][2])
            blocks = blocks[1:]
    held = [0] * len(data["turns"])
    for slot, tokens, _, _ in blocks:
        held[slot] = tokens
    return held, lost


@given(seeds)
def test_compaction_matches_a_list_rebuilt_every_turn(seed):
    data = conversation(Prng(seed))
    context = context_compaction.converse(data, Tracer.none())
    held, lost = compact_by_lists(data)
    assert context.held == held
    assert context.lost == lost
    assert context.total == sum(held)


@given(seeds)
def test_context_fits_the_window_after_every_turn(seed):
    data = conversation(Prng(seed))
    events = recorded(context_compaction.run, data)
    sizes = [e["value"] for e in events if e["op"] == "var" and e["name"] == "context tokens"]
    assert len(sizes) == len(data["turns"])
    assert all(size <= data["window"] for size in sizes)
    # The array on screen always adds up to the context size shown.
    bars = [0] * len(data["turns"])
    for e in events:
        if e["op"] == "array.set":
            bars[e["i"]] = e["value"]
        elif e["op"] == "var" and e["name"] == "context tokens":
            assert sum(bars) == e["value"]


@given(seeds)
def test_summaries_lose_no_decision_unless_the_window_overflows(seed):
    data = conversation(Prng(seed))
    data["strategy"] = "summarise"
    data["window"] = 10**6
    assert context_compaction.converse(data, Tracer.none()).lost == 0


# -- prompt caching ------------------------------------------------------------------------


def bill_by_comparing_blocks(data: dict) -> tuple[int, int]:
    """Bill the session with a cache that stores the block lists themselves, not their hashes.
    A block is its name and its text, as in the key: the generator can draw the same text twice
    with different token counts, and the cache cannot tell those apart."""
    def content(blocks: list) -> list:
        return [(name, text) for name, text, _ in blocks]

    stored = []  # [content of the blocks, expires]
    total = 0
    uncached = 0
    for request in data["requests"]:
        now = request["at"]
        blocks = request["blocks"]
        stored = [entry for entry in stored if entry[1] > now]
        mine = content(blocks)
        hit = 0
        for entry in stored:
            if len(entry[0]) <= len(mine) and entry[0] == mine[: len(entry[0])]:
                hit = max(hit, len(entry[0]))
        for entry in stored:
            if len(entry[0]) == hit and entry[0] == mine[:hit]:
                entry[1] = now + data["ttl"]
        if hit < len(blocks):
            stored.append([mine, now + data["ttl"]])
        read = sum(block[2] for block in blocks[:hit])
        written = sum(block[2] for block in blocks[hit:])
        total += read * data["prices"]["cache_read"] + written * data["prices"]["cache_write"]
        uncached += (read + written) * data["prices"]["input"]
    return total, uncached


@given(seeds)
@example(1924)  # the same system text drawn twice with different token counts
def test_cache_bill_matches_a_cache_of_whole_block_lists(seed):
    data = session(Prng(seed))
    assert prompt_caching.serve(data["requests"], data["prices"], data["ttl"], Tracer.none()) == bill_by_comparing_blocks(data)


@given(st.text(alphabet=st.characters(min_codepoint=32, max_codepoint=126), max_size=40))
def test_fnv1a_matches_known_values_and_is_incremental(text):
    assert prompt_caching.fnv1a(prompt_caching.FNV_OFFSET, "") == 0x811C9DC5
    assert prompt_caching.fnv1a(prompt_caching.FNV_OFFSET, "a") == 0xE40C292C
    assert prompt_caching.fnv1a(prompt_caching.FNV_OFFSET, "foobar") == 0xBF9CF968
    half = len(text) // 2
    whole = prompt_caching.fnv1a(prompt_caching.FNV_OFFSET, text)
    assert prompt_caching.fnv1a(prompt_caching.fnv1a(prompt_caching.FNV_OFFSET, text[:half]), text[half:]) == whole
    assert 0 <= whole < 2**32


@given(seeds)
def test_an_unchanged_growing_session_reads_all_but_the_new_blocks(seed):
    prng = Prng(seed)
    blocks = [["system", "rules", 1 + prng.next_int(50)]]
    requests = []
    for k in range(2 + prng.next_int(6)):
        blocks = blocks + [["user", f"message {k}", 1 + prng.next_int(30)]]
        requests.append({"at": k, "blocks": blocks})
    events = recorded(prompt_caching.run, {"prices": {"input": 10, "cache_write": 12, "cache_read": 1}, "ttl": 5, "requests": requests})
    read = [e["value"] for e in events if e["op"] == "grid.set" and e["id"] == "bill" and e["r"] == prompt_caching.READ]
    written = [e["value"] for e in events if e["op"] == "grid.set" and e["id"] == "bill" and e["r"] == prompt_caching.WRITTEN]
    assert read[0] == 0
    for k in range(1, len(requests)):
        assert read[k] == sum(block[2] for block in requests[k - 1]["blocks"])
        assert written[k] == requests[k]["blocks"][-1][2]


# -- repo map ------------------------------------------------------------------------------


def pagerank_by_solving(n: int, edges: list, restart: list[float]) -> np.ndarray:
    """The stationary ranks from the linear system r = (1 - d) p + d (M r + stranded p), solved directly."""
    d = repo_map.DAMPING
    out = [sum(1 for u, _ in edges if u == f) for f in range(n)]
    p = np.array(restart)
    move = np.zeros((n, n))  # move[v][u]: the share of u's rank that goes to v
    for u, v in edges:
        move[v][u] += 1.0 / out[u]
    for u in range(n):
        if out[u] == 0:
            move[:, u] = p
    return np.linalg.solve(np.eye(n) - d * move, (1.0 - d) * p)


@given(seeds)
def test_repo_map_ranks_match_the_linear_system_and_the_map_is_a_prefix_within_budget(seed):
    data = repository(Prng(seed))
    t = Tracer.none()
    g = t.graph("repo", data["graph"])
    n = g.size()
    tokens = [repo_map.count_words(outline) for outline in data["outlines"]]
    assert tokens == [len(outline.split()) for outline in data["outlines"]]
    maps = repo_map.build_maps(g, data["outlines"], data["budget"], data["conversations"], t)
    for conversation_, chosen in zip(data["conversations"], maps):
        files = conversation_["files"]
        restart = repo_map.restart_weights(n, files)
        assert abs(sum(restart) - 1.0) < 1e-12
        rank = repo_map.personalised_pagerank(g, restart, t)
        assert np.allclose(rank, pagerank_by_solving(n, data["graph"]["edges"], restart), atol=2e-3)
        assert abs(sum(rank) - 1.0) < 1e-9
        order = sorted(range(n), key=lambda f: (-rank[f], f))
        assert repo_map.by_rank(rank) == order
        candidates = [f for f in order if f not in files]
        assert chosen == candidates[: len(chosen)]
        assert sum(tokens[f] for f in chosen) <= data["budget"]
        if len(chosen) < len(candidates):
            assert sum(tokens[f] for f in chosen) + tokens[candidates[len(chosen)]] > data["budget"]


def test_repo_map_follows_the_conversation():
    data = json.loads(open_input("language-models/repo-map", "conversation-moves"))
    t = Tracer.none()
    g = t.graph("repo", data["graph"])
    auth_map, cart_map = repo_map.build_maps(g, data["outlines"], data["budget"], data["conversations"], t)
    labels = [node["label"] for node in data["graph"]["nodes"]]
    assert [labels[f] for f in auth_map] == ["util", "db", "token", "hash"]
    assert [labels[f] for f in cart_map] == ["util", "db", "price", "stock"]


def open_input(topic: str, name: str) -> str:
    from pathlib import Path

    root = Path(__file__).resolve().parents[3]
    return (root / "catalog" / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8")


# -- tool search ---------------------------------------------------------------------------


@given(seeds)
def test_tool_search_matches_set_intersection_and_a_library_sort(seed):
    data = catalogue(Prng(seed))
    ignore = set(data["ignore"])
    names = [tool["name"] for tool in data["tools"]]
    up_front = sum(tool["tokens"] for tool in data["tools"])
    expected_search = 0
    expected_served = 0
    for task in data["tasks"]:
        query = set(task["query"].split()) - ignore
        scores = []
        for tool in data["tools"]:
            words = set(re.split(r"[ _]+", tool["name"] + " " + tool["description"])) - ignore - {""}
            scores.append(len(query & words))
        loaded = [k for k in sorted(range(len(scores)), key=lambda k: (-scores[k], k))[: data["top_k"]] if scores[k] > 0]
        assert tool_search.best_matches(scores, data["top_k"]) == loaded
        expected_search += data["search_tool_tokens"] + sum(data["tools"][k]["tokens"] for k in loaded)
        expected_served += names.index(task["needs"]) in loaded
    result = tool_search.compare(data, Tracer.none())
    assert result == (up_front * len(data["tasks"]), expected_search, expected_served)


@given(st.lists(st.sampled_from(["a", "the", "read", "file", "run", "x_y"]), max_size=12))
def test_terms_are_the_distinct_kept_words_in_order(words):
    kept = [w for part in words for w in part.split("_") if w not in ("a", "the")]
    assert tool_search.terms(" ".join(words), ["a", "the"]) == list(dict.fromkeys(kept))


# -- search-and-replace edits --------------------------------------------------------------


def occurrences(text: str, search: str) -> list[int]:
    """Every position where `search` occurs, overlapping ones included."""
    return [m.start() for m in re.finditer("(?=" + re.escape(search) + ")", text)]


code = st.text(alphabet="ab =(", max_size=24)


@given(code, st.lists(st.tuples(code.filter(lambda s: len(s) <= 5), code.filter(lambda s: len(s) <= 6)), min_size=1, max_size=4), st.data())
def test_edits_apply_exactly_when_the_search_text_occurs_once(file, edits, data):
    # Make some search texts pieces of the file, so that matches are common.
    edits = [
        (file[i: i + 1 + len(search)], replace) if file and (i := data.draw(st.integers(0, len(file) - 1))) % 3 else (search, replace)
        for search, replace in edits
    ]
    t = Tracer.none()
    traced = t.text("file", file)
    counts = search_replace_edit.apply_all(traced, [{"search": s, "replace": r} for s, r in edits], t)
    expected = file
    for (search, replace), count in zip(edits, counts):
        found = occurrences(expected, search)
        assert count == min(len(found), 2)
        if len(found) == 1:
            expected = expected[: found[0]] + replace + expected[found[0] + len(search):]
    assert traced.to_string() == expected


@given(code, code.filter(lambda s: len(s) <= 4))
def test_find_matches_reports_the_first_two_occurrences(file, search):
    t = Tracer.none()
    assert search_replace_edit.find_matches(t.text("file", file), t.text("search", search)) == occurrences(file, search)[:2]


# -- permission rules ----------------------------------------------------------------------

STRICTNESS = {"deny": 2, "ask": 1, "allow": 0}
plain = st.text(alphabet="abg ./-", max_size=6)
rules_strategy = st.lists(
    st.fixed_dictionaries({
        "effect": st.sampled_from(["allow", "ask", "deny"]),
        "tool": st.sampled_from(["bash", "read", "edit", "*"]),
        "pattern": st.tuples(plain, st.booleans()).map(lambda p: p[0] + ("*" if p[1] else "")),
    }),
    max_size=8,
)
calls_strategy = st.lists(st.fixed_dictionaries({"tool": st.sampled_from(["bash", "read", "edit"]), "arg": plain}), min_size=1, max_size=8)


@given(rules_strategy, calls_strategy, st.sampled_from(["allow", "ask", "deny"]))
def test_strictest_matching_rule_decides_and_fnmatch_agrees_on_patterns(rules, calls, mode):
    decisions = permission_rules.evaluate(rules, mode, calls, Tracer.none())
    for call, (effect, rule) in zip(calls, decisions):
        matching = [
            r for r, candidate in enumerate(rules)
            if fnmatch.fnmatchcase(call["tool"], candidate["tool"]) and fnmatch.fnmatchcase(call["arg"], candidate["pattern"])
        ]
        if not matching:
            assert (effect, rule) == (mode, -1)
        else:
            strictest = max(STRICTNESS[rules[r]["effect"]] for r in matching)
            assert STRICTNESS[effect] == strictest
            assert rule == next(r for r in matching if rules[r]["effect"] == effect)


@given(rules_strategy, calls_strategy, st.sampled_from(["allow", "ask", "deny"]))
def test_permission_counts_on_screen_add_up(rules, calls, mode):
    events = recorded(permission_rules.run, {"mode": mode, "rules": rules, "calls": calls})
    last = {}
    for e in events:
        if e["op"] == "var":
            last[e["name"]] = e["value"]
    assert last.get("allowed", 0) + last.get("approvals asked", 0) + last.get("denied", 0) == len(calls)
    decided = [e for e in events if e["op"] == "grid.mark"]
    assert len(decided) == len(calls)  # exactly one coloured cell per call
    assert sorted(e["c"] for e in decided) == list(range(len(calls)))


# -- Myers diff ----------------------------------------------------------------------------


def lcs_length(a: str, b: str) -> int:
    row = [0] * (len(b) + 1)
    for ca in a:
        new = [0]
        for j, cb in enumerate(b):
            new.append(row[j] + 1 if ca == cb else max(row[j + 1], new[j]))
        row = new
    return row[len(b)]


letters = st.text(alphabet="ABC", max_size=12)


@given(letters, letters)
def test_myers_script_is_valid_and_as_short_as_the_lcs_allows(a, b):
    script = myers_diff.diff(a, b, Tracer.none())
    assert "".join(c for action, c in script if action != "insert") == a
    assert "".join(c for action, c in script if action != "delete") == b
    edits = sum(1 for action, _ in script if action != "keep")
    assert edits == len(a) + len(b) - 2 * lcs_length(a, b)


@given(letters, letters)
def test_myers_path_on_screen_runs_from_corner_to_corner(a, b):
    events = recorded(myers_diff.run, {"a": a, "b": b})
    path = [(e["r"], e["c"]) for e in events if e["op"] == "grid.mark" and e["state"] == "path"]
    assert path[0] == (len(b), len(a)) and path[-1] == (0, 0)
    for (r1, c1), (r2, c2) in zip(path, path[1:]):
        assert (r1 - r2, c1 - c2) in ((1, 1), (1, 0), (0, 1))
        if (r1 - r2, c1 - c2) == (1, 1):
            assert a[c2] == b[r2]  # a diagonal step keeps a shared character
    # Every cell that is drawn is inside the grid, and shows the number of edits that reach it.
    for e in events:
        if e["op"] == "grid.set" and e["id"] == "edit graph":
            assert 0 <= e["r"] <= len(b) and 0 <= e["c"] <= len(a)
    last = [e["value"] for e in events if e["op"] == "var" and e["name"] == "edits"][-1]
    assert last == len(a) + len(b) - 2 * lcs_length(a, b)
