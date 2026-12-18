"""Bisecting a history, delta debugging, three-way merge, coverage-guided fuzzing, trigram code search,
Merkle tree sync, incremental builds, the typosquat check and the text CRDT, each checked against an
independent reference."""

import functools
import io
import itertools
import json

from hypothesis import assume, example, given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p8_devtools import (build_graph, editing_session, failing_input, files_and_query, fuzz_target, history,
                                 package_names, three_versions, two_copies)
from topics.developer_tools import (coverage_guided_fuzzing, delta_debugging, git_bisect, incremental_build,
                                    merkle_tree_sync, text_crdt, three_way_merge, trigram_code_search, typosquat_check)

seeds = st.integers(min_value=0, max_value=2**63)


def recorded(run, data: dict) -> list[dict]:
    """The events a topic records for an input."""
    out = io.StringIO()
    run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


# -- bisecting a commit history ------------------------------------------------------------


def run_bisect(data: dict) -> tuple[int, int, int]:
    t = Tracer.none()
    table = t.table("history", ["verdict", "test number"], [str(c) for c in range(data["commits"])])
    return git_bisect.bisect(table, data["commits"], data["first_bad"], data["untestable"], data["flaky"], t)


@given(seeds)
def test_bisect_ends_where_testing_every_commit_would(seed):
    data = history(Prng(seed))
    data["flaky"] = []
    n = data["commits"]
    # Test every commit, oldest first: the answer lies between the last pass and the first failure.
    verdicts = ["pass"] + [
        "skip" if c in data["untestable"] else "fail" if c >= data["first_bad"] else "pass" for c in range(1, n - 1)
    ] + ["fail"]
    last_pass = max(c for c in range(n) if verdicts[c] == "pass" and all(v != "fail" for v in verdicts[:c]))
    first_fail = min(c for c in range(n) if verdicts[c] == "fail")
    good, bad, tests = run_bisect(data)
    if n > 1 and verdicts[0] == "pass":
        assert (good, bad) == (last_pass, first_fail)
        assert good < data["first_bad"] <= bad
    assert tests <= n - 2 if n > 2 else tests == 0


@given(st.integers(2, 200), st.data())
def test_bisect_without_skips_finds_the_commit_in_logarithmic_tests(commits, data):
    first_bad = data.draw(st.integers(1, commits - 1))
    good, bad, tests = run_bisect({"commits": commits, "first_bad": first_bad, "untestable": [], "flaky": []})
    assert (good, bad) == (first_bad - 1, first_bad)
    assert tests <= (commits - 2).bit_length()  # ceil(log2(commits - 1))


@given(seeds)
def test_bisect_history_on_screen_matches_the_test(seed):
    data = history(Prng(seed))
    events = recorded(git_bisect.run, data)
    shown = {e["c"]: e["text"] for e in events if e["op"] == "grid.text"}
    for commit, verdict in shown.items():
        if 0 < commit < data["commits"] - 1:
            assert verdict == git_bisect.run_test(commit, data["first_bad"], data["untestable"], data["flaky"])
    counts = [e["value"] for e in events if e["op"] == "var" and e["name"] == "tests run"]
    assert counts == list(range(1, len(counts) + 1))


def test_one_wrong_verdict_sends_bisect_to_the_wrong_commit():
    good, bad, _ = run_bisect({"commits": 16, "first_bad": 5, "untestable": [], "flaky": [7]})
    assert bad - good == 1 and bad != 5


# -- delta debugging -----------------------------------------------------------------------


def contains_in_order(candidate: list[str], trigger: list[str]) -> bool:
    """Does `trigger` occur in `candidate` as a subsequence? Checked by consuming an iterator."""
    rest = iter(candidate)
    return all(any(element == wanted for element in rest) for wanted in trigger)


@given(seeds)
def test_ddmin_result_still_fails_and_no_element_can_be_removed(seed):
    data = failing_input(Prng(seed))
    elements, trigger = data["elements"], data["trigger"]
    assert delta_debugging.fails(elements, trigger) == contains_in_order(elements, trigger)
    assume(contains_in_order(elements, trigger))
    reducer = delta_debugging.Reducer(elements, trigger, Tracer.none())
    kept = reducer.ddmin()
    assert kept == sorted(set(kept)) and all(0 <= i < len(elements) for i in kept)
    result = [elements[i] for i in kept]
    assert contains_in_order(result, trigger)
    for i in range(len(result)):
        assert not contains_in_order(result[:i] + result[i + 1:], trigger)
    # For a trigger that must occur in order, the only input with nothing to spare is the trigger itself.
    assert result == trigger


@given(st.lists(st.sampled_from("abc"), min_size=1, max_size=9), st.lists(st.sampled_from("abc"), min_size=1, max_size=3))
def test_ddmin_never_runs_more_tests_than_there_are_subsets(elements, trigger):
    assume(contains_in_order(elements, trigger))
    events = recorded(delta_debugging.run, {"elements": elements, "trigger": trigger})
    tests = [e["value"] for e in events if e["op"] == "var" and e["name"] == "tests run"]
    assert tests == list(range(1, len(tests) + 1))
    assert len(tests) <= 2 ** len(elements)
    rows = sum(1 for e in events if e["op"] == "grid.add_row")
    assert rows == len(tests)


def test_ddmin_on_an_input_that_passes_reduces_nothing():
    events = recorded(delta_debugging.run, {"elements": ["a", "b"], "trigger": ["c"]})
    assert sum(1 for e in events if e["op"] == "grid.add_row") == 1


# -- three-way merge -----------------------------------------------------------------------


def run_merge(base: str, ours: str, theirs: str) -> tuple[str, int]:
    t = Tracer.none()
    merged = t.text("merged", "")
    conflicts = three_way_merge.merge(t.text("base", base), t.text("ours", ours), t.text("theirs", theirs), merged, t)
    return merged.to_string(), conflicts


def longest_common(a: str, b: str) -> int:
    """The length of a longest common subsequence, by memoised recursion."""
    @functools.cache
    def longest(i: int, j: int) -> int:
        if i == len(a) or j == len(b):
            return 0
        if a[i] == b[j]:
            return 1 + longest(i + 1, j + 1)
        return max(longest(i + 1, j), longest(i, j + 1))
    return longest(0, 0)


lines = st.text(alphabet="ABCX", max_size=9)


@given(lines, lines)
def test_alignment_is_a_longest_common_subsequence(base, side):
    match = three_way_merge.align(base, side)
    pairs = [(i, j) for i, j in enumerate(match) if j >= 0]
    assert all(base[i] == side[j] for i, j in pairs)
    assert [j for _, j in pairs] == sorted({j for _, j in pairs})
    assert len(pairs) == longest_common(base, side)


@given(lines, lines)
def test_merge_with_an_unchanged_side_takes_the_other(base, other):
    assert run_merge(base, base, other) == (other, 0)
    assert run_merge(base, other, base) == (other, 0)
    assert run_merge(base, other, other) == (other, 0)


@given(seeds)
def test_merge_of_separated_edits_applies_both_and_overlapping_ones_conflict(seed):
    # Build the three versions from a plan, region by region, so that the right answer is known
    # without aligning anything: unique lines keep the alignment unambiguous.
    prng = Prng(seed)
    fresh = iter("abcdefghijklmnopqrstuvwxyz0123456789")
    base = ours = theirs = expected = ""
    expected_conflicts = 0
    for _ in range(1 + prng.next_int(5)):
        stable = next(fresh)
        old = "".join(next(fresh) for _ in range(prng.next_int(3)))
        new_a = "".join(next(fresh) for _ in range(prng.next_int(3)))
        new_b = "".join(next(fresh) for _ in range(prng.next_int(3)))
        kind = prng.next_int(5)
        mine, yours = [(old, old), (new_a, old), (old, new_b), (new_a, new_a), (new_a, new_b)][kind]
        base += stable + old
        ours += stable + mine
        theirs += stable + yours
        if mine == yours or yours == old:
            expected += stable + mine
        elif mine == old:
            expected += stable + yours
        else:
            expected += stable + "<" + mine + "|" + yours + ">"
            expected_conflicts += 1
    assert run_merge(base, ours, theirs) == (expected, expected_conflicts)


@given(seeds)
def test_merge_on_screen_is_the_merge_returned_and_does_not_depend_on_which_side_is_ours(seed):
    data = three_versions(Prng(seed))
    merged, conflicts = run_merge(data["base"], data["ours"], data["theirs"])
    events = recorded(three_way_merge.run, data)
    shown = "".join(e["text"] for e in events if e["op"] == "text.append" and e["id"] == "merged")
    assert shown == merged
    assert merged.count("<") == merged.count(">") == merged.count("|") == conflicts
    # Swapping the sides gives the same merge, with the two halves of each conflict swapped.
    mirrored, mirrored_conflicts = run_merge(data["base"], data["theirs"], data["ours"])
    assert mirrored_conflicts == conflicts
    if conflicts == 0:
        assert mirrored == merged


def test_an_edit_beside_a_deletion_is_reported_as_a_conflict():
    assert run_merge("ABCDE", "ABXDE", "ABCE") == ("AB<XD|C>E", 1)


# -- coverage-guided fuzzing ---------------------------------------------------------------


def fuzz_by_lists(data: dict) -> tuple[int, int, list[str]]:
    """The same fuzzer on lists of characters, drawing from the generator in the same order."""
    prng = Prng(data["seed"])

    def depth(candidate: list[str]) -> int:
        d = 0
        for check in data["checks"]:
            if candidate[check["at"]:check["at"] + len(check["text"])] != list(check["text"]):
                return d
            d += 1
        return d

    corpus = [list(data["first_input"])]
    best = depth(corpus[0])
    runs = 0
    while runs < data["budget"] and best < len(data["checks"]):
        runs += 1
        child = list(corpus[prng.next_int(len(corpus))])
        if data["dictionary"] and prng.next_int(2) == 1:
            word = data["dictionary"][prng.next_int(len(data["dictionary"]))]
            at = prng.next_int(len(child) - len(word) + 1)
            child[at:at + len(word)] = list(word)
        else:
            at = prng.next_int(len(child))
            child[at] = data["alphabet"][prng.next_int(len(data["alphabet"]))]
        if depth(child) > best:
            best = depth(child)
            if data["guided"]:
                corpus.append(child)
    return runs, best, ["".join(entry) for entry in corpus]


def run_fuzz(data: dict) -> tuple[int, int, list[str]]:
    t = Tracer.none()
    size = len(data["first_input"])
    return coverage_guided_fuzzing.fuzz(
        data["first_input"], data["checks"], data["alphabet"], data["dictionary"], data["guided"], data["budget"],
        Prng(data["seed"]), t.text("input", data["first_input"]), t.table("coverage", ["run"], [""] * (len(data["checks"]) + 1)),
        t.table("corpus", [], [""] * (size + 1)), t)


@given(seeds)
def test_fuzzer_matches_a_fuzzer_on_plain_lists(seed):
    data = fuzz_target(Prng(seed))
    runs, deepest, corpus = run_fuzz(data)
    assert (runs, deepest, corpus) == fuzz_by_lists(data)
    passed = [coverage_guided_fuzzing.checks_passed(entry, data["checks"]) for entry in corpus]
    assert passed == sorted(set(passed))  # every input kept got further than all before it
    assert deepest == max(passed) if data["guided"] else len(corpus) == 1
    assert runs <= data["budget"]


@given(seeds)
def test_fuzzer_trace_shows_the_corpus_and_the_coverage(seed):
    data = fuzz_target(Prng(seed))
    runs, deepest, corpus = run_fuzz(data)
    events = recorded(coverage_guided_fuzzing.run, data)
    assert sum(1 for e in events if e["op"] == "grid.add_row" and e["id"] == "corpus") == len(corpus)
    covered = [e["c"] for e in events if e["op"] == "grid.set" and e["id"] == "coverage"]
    assert covered == list(range(deepest + 1))
    assert [e["value"] for e in events if e["op"] == "var" and e["name"] == "runs"][-1:] in ([runs], [])


def test_guidance_finds_what_blind_mutation_cannot():
    data = {"first_input": "....", "checks": [{"at": i, "text": c} for i, c in enumerate("cafe")], "alphabet": "abcdef",
            "dictionary": [], "guided": True, "budget": 400, "seed": 3}
    assert run_fuzz(data)[1] == 4
    assert run_fuzz({**data, "guided": False})[1] <= 1


# -- trigram code search -------------------------------------------------------------------


@given(seeds)
def test_trigram_search_matches_reading_every_file(seed):
    data = files_and_query(Prng(seed))
    contents, query = data["contents"], data["query"]
    index = trigram_code_search.build_index(contents)
    t = Tracer.none()
    candidates, matches = trigram_code_search.search(
        query, contents, index, t.table("posting lists", [], data["names"]), t.table("files", data["names"], ["match"]), t)
    assert matches == [f for f, content in enumerate(contents) if query in content]
    pieces = {query[i:i + 3] for i in range(len(query) - 2)}
    having_all = [f for f, content in enumerate(contents) if all(piece in content for piece in pieces)]
    assert set(matches) <= set(candidates) <= set(having_all)
    if matches or len(query) < 3:
        assert candidates == having_all  # the search only stops early when nothing can match


@given(st.lists(st.text(alphabet="ab_", max_size=10), min_size=1, max_size=5))
def test_index_lists_exactly_the_files_that_hold_each_trigram(contents):
    index = trigram_code_search.build_index(contents)
    for piece in ("".join(p) for p in itertools.product("ab_", repeat=3)):
        assert index.get(piece, []) == [f for f, content in enumerate(contents) if piece in content]


@given(st.lists(st.integers(0, 20), max_size=10), st.lists(st.integers(0, 20), max_size=10))
def test_intersect_matches_set_intersection(a, b):
    a, b = sorted(set(a)), sorted(set(b))
    assert trigram_code_search.intersect(a, b) == sorted(set(a) & set(b))


def test_all_trigrams_present_but_not_adjacent_is_a_false_positive():
    contents = ["reader = open(path)", "def read_header(sock):"]
    t = Tracer.none()
    candidates, matches = trigram_code_search.search(
        "reader", contents, trigram_code_search.build_index(contents), t.table("posting lists", [], ["a", "b"]),
        t.table("files", ["a", "b"], ["match"]), t)
    assert (candidates, matches) == ([0, 1], [0])


# -- Merkle tree sync ----------------------------------------------------------------------


def run_sync(data: dict) -> tuple[merkle_tree_sync.Sync, merkle_tree_sync.HashTree, merkle_tree_sync.HashTree]:
    t = Tracer.none()
    ours = merkle_tree_sync.HashTree(data["names"], data["ours"])
    theirs = merkle_tree_sync.HashTree(data["names"], data["theirs"])
    sync = merkle_tree_sync.Sync(ours, theirs, merkle_tree_sync.draw(ours, data["names"], t.nodes("our tree", "tree")), t)
    sync.compare(ours.root)
    return sync, ours, theirs


@given(seeds)
def test_sync_finds_the_leaves_whose_whole_path_to_the_root_differs(seed):
    data = two_copies(Prng(seed))
    sync, ours, theirs = run_sync(data)
    count = len(ours.hash)
    parent = [-1] * count
    for node in range(count):
        if ours.left[node] >= 0:
            parent[ours.left[node]] = node
            parent[ours.right[node]] = node

    def differs_up_to_the_root(node: int) -> bool:
        while node >= 0:
            if ours.hash[node] == theirs.hash[node]:
                return False
            node = parent[node]
        return True

    reached = [node for node in range(count) if parent[node] < 0 or differs_up_to_the_root(parent[node])]
    assert sync.compared == len(reached)
    expected = sorted(ours.file[node] for node in reached if ours.left[node] < 0 and ours.hash[node] != theirs.hash[node])
    assert sync.differing == expected
    truly = [i for i in range(len(data["names"])) if data["ours"][i] != data["theirs"][i]]
    assert set(sync.differing) <= set(truly)  # equal files are never reported, whatever the hashes do
    if not truly:
        assert sync.compared == 1


@given(seeds)
def test_tree_has_one_leaf_per_file_in_order_and_a_root_over_all(seed):
    data = two_copies(Prng(seed))
    tree = merkle_tree_sync.HashTree(data["names"], data["ours"])
    n = len(data["names"])
    leaves = [node for node in range(len(tree.hash)) if tree.left[node] < 0]
    assert [tree.file[node] for node in leaves] == list(range(n))
    assert len(tree.hash) == 2 * n - 1 and tree.root == 2 * n - 2
    assert all(0 <= h < 65536 for h in tree.hash)

    def height(node: int) -> int:
        return 0 if tree.left[node] < 0 else 1 + max(height(tree.left[node]), height(tree.right[node]))
    assert height(tree.root) == (n - 1).bit_length()


def test_sync_counts_for_sixteen_files():
    names = [chr(ord("a") + i) for i in range(16)]
    same = ["v1"] * 16
    one = same[:10] + ["v2"] + same[11:]
    sync, _, _ = run_sync({"names": names, "ours": same, "theirs": one})
    assert (sync.differing, sync.compared) == ([10], 9)
    spread = ["v2" if i in (1, 6, 8, 15) else "v1" for i in range(16)]
    sync, _, _ = run_sync({"names": names, "ours": same, "theirs": spread})
    assert (sync.differing, sync.compared) == ([1, 6, 8, 15], 23)


def test_fnv1a_matches_known_values():
    for module in (merkle_tree_sync, incremental_build):
        assert module.fnv1a("") == 0x811C9DC5
        assert module.fnv1a("a") == 0xE40C292C
        assert module.fnv1a("foobar") == 0xBF9CF968
        assert module.hex4(module.fold16(0xBF9CF968)) == format(0xBF9C ^ 0xF968, "04x")


# -- incremental build ---------------------------------------------------------------------


def exact_build(needs: list[list[int]], sources: list[str]) -> tuple[list, list]:
    """A build that keeps whole values in place of hashes: a target's output is its source without
    the comment together with the outputs of its inputs, and its key is the same with the full source."""
    @functools.cache
    def output(v: int):
        return (sources[v].split("#")[0].rstrip(" "), tuple(output(u) for u in needs[v]))
    keys = [(sources[v], tuple(output(u) for u in needs[v])) for v in range(len(sources))]
    return keys, [output(v) for v in range(len(sources))]


def hashed(value) -> int:
    """The hash the topic would give an exact output."""
    return incremental_build.compile_target(value[0], [hashed(inner) for inner in value[1]])


@given(seeds)
def test_incremental_build_rebuilds_what_changed_and_ends_like_a_full_build(seed):
    data = build_graph(Prng(seed))
    n = len(data["sources"])
    needs = [[u for u, v in data["graph"]["edges"] if v == target] for target in range(n)]
    order = incremental_build.build_order(n, needs)
    assert sorted(order) == list(range(n))
    assert all(order.index(u) < order.index(v) for u, v in data["graph"]["edges"])
    edited = data["edit"]["target"]
    after = list(data["sources"])
    after[edited] = data["edit"]["source"]
    old_keys, old_outputs = exact_build(needs, data["sources"])
    new_keys, new_outputs = exact_build(needs, after)
    # Leave out the rare input on which two different values share a 16-bit hash.
    values = set(old_outputs) | set(new_outputs)
    assume(len({hashed(value) for value in values}) == len(values))
    key_values = set(old_keys) | set(new_keys)
    assume(len({incremental_build.input_hash(k[0], [hashed(o) for o in k[1]]) for k in key_values}) == len(key_values))

    t = Tracer.none()
    g = t.graph("targets", data["graph"])
    table = t.table("hashes", [str(v) for v in range(n)], ["a", "b", "c", "d"])
    keys, outputs = incremental_build.full_build(order, needs, data["sources"])
    assert outputs == [hashed(value) for value in old_outputs]
    by_timestamp = data["rule"] == "timestamp"
    rebuilt, result = incremental_build.incremental_build(g, table, order, needs, after, keys, outputs, edited, by_timestamp)
    assert result == [hashed(value) for value in new_outputs]  # the same as building everything again
    if by_timestamp:
        downstream = {edited}
        for v in order:
            if any(u in downstream for u in needs[v]):
                downstream.add(v)
        assert rebuilt == [v in downstream for v in range(n)]
    else:
        assert rebuilt == [new_keys[v] != old_keys[v] for v in range(n)]
        # Early cut-off: a target is rebuilt only if its own source changed or an input's output did.
        for v in range(n):
            changed_input = any(new_outputs[u] != old_outputs[u] for u in needs[v])
            assert rebuilt[v] == (after[v] != data["sources"][v] or changed_input)


@given(st.text(alphabet="ab #", max_size=12))
def test_without_comment_drops_the_comment_and_the_spaces_before_it(source):
    assert incremental_build.without_comment(source) == source.split("#")[0].rstrip(" ")


def test_a_comment_only_edit_is_cut_off_by_hashes_but_not_by_timestamps():
    from pathlib import Path
    root = Path(__file__).resolve().parents[3] / "catalog" / "developer-tools" / "incremental-build" / "inputs"
    for name, expected in (("comment-only-edit", "1 of 7"), ("comment-only-edit-by-timestamp", "7 of 7"),
                           ("edit-to-one-module", "3 of 7"), ("edit-to-a-shared-leaf", "7 of 7")):
        events = recorded(incremental_build.run, json.loads((root / f"{name}.json").read_text(encoding="utf-8")))
        assert [e["value"] for e in events if e["op"] == "var" and e["name"] == "targets rebuilt"] == [expected]


# -- typosquat check -----------------------------------------------------------------------


def distance_by_recursion(a: str, b: str) -> int:
    """Edit distance from its definition, memoised."""
    @functools.cache
    def d(i: int, j: int) -> int:
        if i == 0 or j == 0:
            return i + j
        return min(d(i - 1, j) + 1, d(i, j - 1) + 1, d(i - 1, j - 1) + (a[i - 1] != b[j - 1]))
    return d(len(a), len(b))


names = st.text(alphabet="abcd", max_size=7)


@given(names, names)
def test_edit_distance_matches_the_recursive_definition_and_the_bounds_are_below_it(a, b):
    t = Tracer.none()
    table = t.table("distance", [""] + list(a), [""] + list(b))
    distance = typosquat_check.edit_distance(a, b, table)
    assert distance == distance_by_recursion(a, b)
    assert typosquat_check.length_gap(a, b) <= typosquat_check.letter_gap(a, b) <= distance
    assert typosquat_check.letter_gap(a, b) == typosquat_check.letter_gap(b, a)


@given(seeds)
def test_typosquat_verdict_matches_a_check_without_the_filters(seed):
    data = package_names(Prng(seed))
    proposed, registry, limit = data["proposed"], data["registry"], data["max_distance"]
    t = Tracer.none()
    verdict, nearest, distance = typosquat_check.check(proposed, registry, limit, t.table("registry", registry, ["a", "b", "c"]), t)
    distances = [distance_by_recursion(proposed, name) for name in registry]
    if proposed in registry:
        assert (verdict, nearest, distance) == ("known", registry.index(proposed), 0)
    elif min(distances) <= limit:
        assert (verdict, nearest, distance) == ("near", distances.index(min(distances)), min(distances))
    else:
        assert (verdict, nearest) == ("unknown", -1)


@given(seeds)
def test_typosquat_filters_only_skip_names_that_are_too_far(seed):
    data = package_names(Prng(seed))
    events = recorded(typosquat_check.run, data)
    skipped = {e["r"] for e in events if e["op"] == "grid.mark" and e["id"] == "registry" and e["state"] == "rejected"}
    for row in skipped:
        assert distance_by_recursion(data["proposed"], data["registry"][row]) > data["max_distance"]
    tables = [e["id"] for e in events if e["op"] == "grid.new" and e["id"] != "registry"]
    assert len(tables) == len(set(tables))


# -- text CRDT -----------------------------------------------------------------------------


def play(data: dict) -> text_crdt.Session:
    """Run a script the way the topic does, without the final deliveries."""
    session = text_crdt.Session(data["start"], Tracer.none())
    for step in data["steps"]:
        by = "AB".index(step["to"] if step["do"] == "deliver" else step["at"])
        if step["do"] == "deliver":
            session.deliver(step["operation"] - 1, by)
        elif step["do"] == "insert":
            session.made(session.replicas[by].type(step["position"], step["char"]), by)
        else:
            session.made(session.replicas[by].erase(step["position"]), by)
    return session


def text_by_tree(start: str, operations: list) -> str:
    """The text the operations define, with no replica and no order of arrival: every character is a
    child of the one it was put after, children are read from the largest identity down, and the
    text is the tree read parent first, leaving out what was deleted."""
    children: dict[int, list[tuple[int, str]]] = {text_crdt.START: []}
    previous = text_crdt.START
    for k, char in enumerate(start):
        identity = (k + 1) * text_crdt.SITES
        children[previous] = [(identity, char)]
        children[identity] = []
        previous = identity
    deleted = set()
    for operation in operations:
        if operation.insert:
            children.setdefault(operation.reference, []).append((operation.identity, operation.char))
            children.setdefault(operation.identity, [])
        else:
            deleted.add(operation.reference)

    def read(identity: int) -> str:
        out = ""
        for child, char in sorted(children[identity], reverse=True):
            out += ("" if child in deleted else char) + read(child)
        return out
    return read(text_crdt.START)


@given(seeds, st.randoms(use_true_random=False))
def test_replicas_converge_on_the_text_the_operations_define_in_any_delivery_order(seed, random):
    data = editing_session(Prng(seed))
    session = play(data)
    expected = text_by_tree(data["start"], session.operations)
    pending = [(number, to) for number in range(len(session.operations)) for to in range(2)]
    random.shuffle(pending)
    for number, to in pending:
        session.deliver(number, to)
    a, b = session.replicas
    assert a.text() == b.text() == expected
    assert (a.ids, a.chars, a.deleted) == (b.ids, b.chars, b.deleted)  # tombstones included
    assert not a.waiting and not b.waiting
    assert len(set(a.ids)) == len(a.ids)


@given(seeds)
def test_a_replica_shows_its_own_edits_at_once_and_the_trace_ends_converged(seed):
    data = editing_session(Prng(seed))
    events = recorded(text_crdt.run, data)
    reads = {"A reads": None, "B reads": None}
    for e in events:
        if e["op"] == "var" and e["name"] in reads:
            reads[e["name"]] = e["value"]
    assert reads["A reads"] == reads["B reads"]
    assert reads["A reads"] == text_by_tree(data["start"], play(data).operations)
    # What a user types appears where they typed it, before anything is exchanged.
    replica = text_crdt.Replica(1, "abc", Tracer.none())
    replica.type(1, "x")
    replica.erase(1)
    replica.type(0, "y")
    assert replica.text() == "yxbc"


def test_an_insert_after_a_deleted_character_keeps_its_place():
    session = play({"start": "abc", "steps": [
        {"do": "delete", "at": "A", "position": 2}, {"do": "insert", "at": "B", "position": 2, "char": "X"},
        {"do": "deliver", "operation": 2, "to": "A"}, {"do": "deliver", "operation": 1, "to": "B"}]})
    assert [replica.text() for replica in session.replicas] == ["aXc", "aXc"]


def test_an_operation_waits_for_the_character_it_refers_to():
    session = play({"start": "", "steps": [
        {"do": "insert", "at": "A", "position": 0, "char": "h"}, {"do": "insert", "at": "A", "position": 1, "char": "i"},
        {"do": "deliver", "operation": 2, "to": "B"}]})
    assert session.replicas[1].text() == "" and len(session.replicas[1].waiting) == 1
    session.deliver(0, 1)
    assert session.replicas[1].text() == "hi" and not session.replicas[1].waiting
