"""The Git object store, rebasing, line blame, content-defined chunking, dependency resolution, test
impact selection, the syntax-tree diff and operational transformation, each checked against an
independent reference."""

import functools
import io
import itertools
import json
from pathlib import Path

from hypothesis import assume, given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p9_vcs import (branching_history, concurrent_edits, data_and_edit, file_history, flatten, import_graph,
                            random_tree, registry, snapshots, two_trees)
from topics.developer_tools import (blame, content_defined_chunking, dependency_resolution, git_object_store,
                                    operational_transformation, rebase, syntax_tree_diff, test_impact_selection,
                                    three_way_merge)

seeds = st.integers(min_value=0, max_value=2**63)
CATALOG = Path(__file__).resolve().parents[3] / "catalog" / "developer-tools"


def recorded(run, data: dict) -> list[dict]:
    """The events a topic records for an input."""
    out = io.StringIO()
    run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def longest_common(a, b) -> int:
    """The length of a longest common subsequence, by memoised recursion."""
    @functools.cache
    def longest(i: int, j: int) -> int:
        if i == len(a) or j == len(b):
            return 0
        if a[i] == b[j]:
            return 1 + longest(i + 1, j + 1)
        return max(longest(i + 1, j), longest(i, j + 1))
    return longest(0, 0)


# -- the Git object store ------------------------------------------------------------------


def short_hash(text: str) -> str:
    """FNV-1a folded to 16 bits, written a second time: reduce over the bytes, then format."""
    h = functools.reduce(lambda h, byte: ((h ^ byte) * 16777619) & 0xFFFFFFFF, text.encode("ascii"), 2166136261)
    return f"{(h >> 16) ^ (h & 0xFFFF):04x}"


def expected_objects(history: list[dict]) -> list[str]:
    """The hashes of every object the history has to store, in order of first appearance: for each
    commit its blobs in order of file name, its tree and the commit itself."""
    hashes: list[str] = []
    commit_hash: dict[str, str] = {}
    for step in history:
        files = sorted(step["files"])
        blobs = [short_hash("blob " + content) for _, content in files]
        tree = short_hash("tree" + "".join(f" {name}={blob}" for (name, _), blob in zip(files, blobs)))
        commit = short_hash(f"commit {step['name']} tree={tree}" + "".join(f" parent={commit_hash[p]}" for p in step["parents"]))
        commit_hash[step["name"]] = commit
        for h in blobs + [tree, commit]:
            if h not in hashes:
                hashes.append(h)
    return hashes


@given(seeds)
def test_object_store_holds_one_object_per_distinct_content(seed):
    history = snapshots(Prng(seed))["commits"]
    store = git_object_store.Store(None, Tracer.none())
    git_object_store.play(history, store, Tracer.none())
    assert [git_object_store.hex4(h) for h in store.hashes] == expected_objects(history)
    assert len(set(store.contents)) == len(store.contents)
    for content, h in zip(store.contents, store.hashes):
        assert git_object_store.hex4(h) == short_hash(content)


@given(seeds)
def test_object_store_picture_shows_every_object_written_once(seed):
    data = snapshots(Prng(seed))
    events = recorded(git_object_store.run, data)
    objects = len(expected_objects(data["commits"]))
    graph = next(e for e in events if e["op"] == "graph.new")
    assert len(graph["nodes"]) == objects
    written = [e["node"] for e in events if e["op"] == "graph.node" and e["state"] == "done"]
    assert sorted(written) == list(range(objects))
    stored = [e["value"] for e in events if e["op"] == "var" and e["name"] == "objects stored"]
    assert stored == sorted(stored) and stored[-1] == objects


@given(seeds)
def test_committing_the_same_snapshot_again_writes_only_what_differs(seed):
    history = snapshots(Prng(seed))["commits"]
    store = git_object_store.Store(None, Tracer.none())
    made = git_object_store.play(history, store, Tracer.none())
    last = history[-1]
    files = [(name, content) for name, content in last["files"]]
    parents = [made[[step["name"] for step in history].index(p)] for p in last["parents"]]
    before = len(store.hashes)
    assert git_object_store.commit(store, last["name"], files, parents) == made[-1]
    assert len(store.hashes) == before  # the very same commit: nothing is written
    again = git_object_store.commit(store, "another message", files, parents)
    assert len(store.hashes) <= before + 1  # the same tree under a new message: one commit object at most
    assert again == len(store.hashes) - 1 or len(store.hashes) == before


def test_object_store_presets_share_what_the_lesson_says():
    def objects(name: str) -> int:
        store = git_object_store.Store(None, Tracer.none())
        git_object_store.play(preset("git-object-store", name)["commits"], store, Tracer.none())
        return len(store.hashes)
    assert objects("first-commit") == 5
    assert objects("one-file-changed") == 8  # one blob, one tree and one commit more
    assert objects("identical-files") == 4 + 3
    assert objects("branch-and-merge") == 12


# -- rebasing ------------------------------------------------------------------------------

letters = st.text(alphabet="ABCX", max_size=7)


@given(letters, letters)
def test_rebase_alignment_is_a_longest_common_subsequence(base, side):
    match = rebase.align(base, side)
    kept = [j for j in match if j >= 0]
    assert kept == sorted(set(kept))
    assert all(base[i] == side[j] for i, j in enumerate(match) if j >= 0)
    assert len(kept) == longest_common(base, side)


def run_replay(before: str, after: str, tip: str) -> tuple[int, str]:
    t = Tracer.none()
    strip = t.text("tip", tip)
    applied = rebase.replay(t.text("parent", before), t.text("commit", after), strip, t)
    return applied, strip.to_string()


@given(letters, letters, letters)
def test_replaying_a_commit_agrees_with_the_three_way_merge_topic(before, after, tip):
    t = Tracer.none()
    merged = t.text("merged", "")
    conflicts = three_way_merge.merge(t.text("base", before), t.text("ours", tip), t.text("theirs", after), merged, t)
    applied, result = run_replay(before, after, tip)
    assert (applied < 0) == (conflicts > 0)
    if conflicts == 0:
        assert result == merged.to_string()
        assert (applied == 0) == (result == tip)


@given(letters, letters)
def test_replaying_onto_the_commits_own_parent_gives_the_commit(before, after):
    applied, result = run_replay(before, after, before)
    assert result == after and (applied > 0) == (before != after)
    assert run_replay(before, before, after) == (0, after)  # a commit that changes nothing changes nothing


def load_history(data: dict) -> rebase.History:
    return rebase.read(data)


def ancestors(h: rebase.History, c: int) -> list[int]:
    out = []
    while c >= 0:
        out.append(c)
        c = h.parent[c]
    return out


@given(seeds)
def test_merge_base_is_the_deepest_common_ancestor(seed):
    data = branching_history(Prng(seed))
    h = load_history(data)
    a = h.names.index(data["onto"])
    b = h.names.index(data["branch"])
    shared = set(ancestors(h, a)) & set(ancestors(h, b))
    deepest = max(shared, key=lambda c: len(ancestors(h, c)))
    assert rebase.merge_base(h, a, b) == deepest


def run_rebase(data: dict) -> tuple[rebase.History, int, int]:
    h = load_history(data)
    originals = len(h.names)
    t = Tracer.none()
    onto = h.names.index(data["onto"])
    made = rebase.rebase(h, h.names.index(data["branch"]), onto, t.text("parent", ""), t.text("commit", ""),
                         t.text("tip", h.files[onto]), t)
    return h, originals, made


@given(seeds)
def test_rebase_replays_each_change_in_order_onto_the_new_base(seed):
    data = branching_history(Prng(seed))
    h, originals, made = run_rebase(data)
    onto = h.names.index(data["onto"])
    branch = h.names.index(data["branch"])
    base = max(set(ancestors(h, onto)) & set(ancestors(h, branch)), key=lambda c: len(ancestors(h, c)))
    todo = [c for c in reversed(ancestors(h, branch)) if c not in ancestors(h, base)]
    # Replay by hand with the three-way merge topic: the reference for what each new commit holds.
    tip = h.files[onto]
    expected: list[str] = []
    stopped = False
    for c in todo if base != onto else []:
        t = Tracer.none()
        merged = t.text("merged", "")
        if three_way_merge.merge(t.text("base", h.files[h.parent[c]]), t.text("ours", tip), t.text("theirs", h.files[c]), merged, t):
            stopped = True
            break
        if merged.to_string() != tip:
            tip = merged.to_string()
            expected.append(tip)
    assert h.files[originals:] == expected
    assert (made < 0) == stopped
    # The new commits form one line that starts at the new base.
    for k in range(originals, len(h.names)):
        assert h.parent[k] == (onto if k == originals else k - 1)
    if not stopped and base != onto:
        assert made == (len(h.names) - 1 if expected else onto)


@given(seeds)
def test_rebase_ids_are_the_hash_of_parent_file_and_message(seed):
    data = branching_history(Prng(seed))
    h, _, _ = run_rebase(data)
    for k in range(len(h.names)):
        message = h.names[k].rstrip("'")
        above = h.ids[h.parent[k]] if h.parent[k] >= 0 else ""
        assert h.ids[k] == short_hash(above + "|" + h.files[k] + "|" + message)


@given(seeds)
def test_rebase_picture_has_a_node_for_every_commit_made(seed):
    data = branching_history(Prng(seed))
    events = recorded(rebase.run, data)
    graph = next(e for e in events if e["op"] == "graph.new")
    made = [e["node"] for e in events if e["op"] == "graph.node" and e["state"] == "done"]
    assert sorted(made) == list(range(len(data["commits"]), len(graph["nodes"])))


def test_rebase_presets_end_as_the_lesson_says():
    h, originals, made = run_rebase(preset("rebase", "clean-rebase"))
    assert h.names[originals:] == ["c4'", "c5'"] and h.files[made] == "AXCYDEPFQH"
    h, originals, made = run_rebase(preset("rebase", "already-upstream"))
    assert h.names[originals:] == ["c5'"] and h.files[made] == "AQBXDEFG"
    h, originals, made = run_rebase(preset("rebase", "conflict-at-second"))
    assert h.names[originals:] == ["c4'"] and made == -1
    merged = preset("rebase", "merge-instead")
    h = load_history(merged)
    t = Tracer.none()
    tip = t.text("tip", h.files[2])
    m = rebase.merge(h, 4, 2, t.text("parent", ""), t.text("commit", ""), tip, t)
    assert (h.parent[m], h.other[m], h.files[m]) == (2, 4, "AXCYDEPFQH")  # the same file as the rebase gives


# -- line blame ----------------------------------------------------------------------------

words = st.sampled_from(["a=1", "a = 1", "b=2", "go()", "end"])
versions_of_a_file = st.lists(st.lists(words, max_size=6), min_size=1, max_size=5)


def run_blame(versions: list[list[str]], ignored: list[bool]) -> list[int]:
    names = [f"c{i + 1}" for i in range(len(versions))]
    t = Tracer.none()
    return blame.blame(versions, names, ignored, t.table("history", versions[-1], names), t)


@given(st.lists(words, max_size=7), st.lists(words, max_size=7))
def test_blame_alignment_is_a_longest_common_subsequence(old, new):
    match = blame.align(old, new)
    kept = [i for i in match if i >= 0]
    assert kept == sorted(set(kept))
    assert all(old[i] == new[j] for j, i in enumerate(match) if i >= 0)
    assert len(kept) == longest_common(tuple(old), tuple(new))


@given(versions_of_a_file)
def test_blame_agrees_with_annotating_forwards(versions):
    # The reference carries the owners forwards: every line of the first version belongs to the first
    # commit, and each later version keeps the owner of a line it kept and owns the lines it added.
    owners = [0] * len(versions[0])
    for c in range(1, len(versions)):
        match = blame.align(versions[c - 1], versions[c])
        owners = [owners[i] if i >= 0 else c for i in match]
    assert run_blame(versions, [False] * len(versions)) == owners


@given(st.data())
def test_blame_finds_the_start_of_each_lines_last_unbroken_stay(data):
    # Lines are numbered, so no two are alike, and versions only drop lines or add them in between:
    # then the alignment is forced, and a line is blamed on the first of the last run of versions with it.
    count = data.draw(st.integers(1, 5))
    pool = list(range(8))
    versions: list[list[str]] = []
    for _ in range(count):
        present = data.draw(st.lists(st.sampled_from(pool), unique=True, max_size=8))
        versions.append([f"line {k}" for k in sorted(present)])
    owner = run_blame(versions, [False] * count)
    for row, line in enumerate(versions[-1]):
        c = count - 1
        while c > 0 and line in versions[c - 1]:
            c -= 1
        assert owner[row] == c


@given(versions_of_a_file, st.data())
def test_ignoring_a_commit_that_rewrote_every_line_blames_as_if_it_never_happened(versions, data):
    after = data.draw(st.integers(0, len(versions) - 1))  # the reformatting commit follows this version
    assume(versions[after])
    plain = run_blame(versions, [False] * len(versions))
    restyled = [[line + ";" for line in version] for version in versions[after:]]
    with_commit = versions[:after + 1] + restyled
    ignored = [c == after + 1 for c in range(len(with_commit))]
    assert run_blame(with_commit, ignored) == [c if c <= after else c + 1 for c in plain]
    if after == len(versions) - 1:  # not ignored, the reformatting commit takes the blame for every line
        assert run_blame(with_commit, [False] * len(with_commit)) == [after + 1] * len(versions[-1])


@given(seeds)
def test_blame_table_ends_each_line_at_its_owner(seed):
    data = file_history(Prng(seed))
    events = recorded(blame.run, data)
    names = [commit["name"] for commit in data["commits"]]
    versions = [commit["lines"] for commit in data["commits"]]
    owner = run_blame(versions, [name in data["ignore"] for name in names])
    settled = {e["r"]: e["c"] for e in events if e["op"] == "grid.mark" and e["state"] == "done"}
    assert settled == dict(enumerate(owner))
    for row, c in settled.items():  # a line that was never passed on by position is in the version it is blamed on
        passed = any(e["op"] == "grid.mark" and e["r"] == row and e["state"] == "visited" for e in events)
        assert passed or versions[-1][row] in versions[c]


def test_blame_presets_blame_whom_the_lesson_says():
    def owners(name: str) -> list[int]:
        data = preset("blame", name)
        names = [commit["name"] for commit in data["commits"]]
        return run_blame([commit["lines"] for commit in data["commits"]], [n in data["ignore"] for n in names])
    assert owners("reformatted")[:3] == [2, 2, 2]
    assert owners("reformat-ignored")[:3] == [0, 0, 1]
    assert owners("deleted-and-re-added")[:3] == [0, 2, 0]


# -- content-defined chunking --------------------------------------------------------------

chunk_data = st.text(alphabet="ab -", max_size=40)


def run_content_defined(data: str, window: int, mask: int, smallest: int, largest: int) -> list[str]:
    t = Tracer.none()
    return content_defined_chunking.content_defined(data, window, mask, smallest, largest, t.text("data", data), t)


def window_hash(data: str, end: int, window: int) -> int:
    """The hash of the `window` bytes that end at position `end`, worked out from scratch."""
    h = 0
    for ch in data[max(0, end + 1 - window):end + 1]:
        h = (h * content_defined_chunking.BASE + ord(ch)) % content_defined_chunking.MODULUS
    return h


@given(chunk_data, st.integers(1, 4), st.sampled_from([1, 3, 7]), st.integers(1, 3), st.integers(0, 6))
def test_content_defined_cuts_are_where_the_window_hash_says(data, window, mask, smallest, extra):
    largest = smallest + extra
    chunks = run_content_defined(data, window, mask, smallest, largest)
    assert "".join(chunks) == data and all(chunks)
    expected: list[str] = []
    start = 0
    for i in range(len(data)):
        length = i + 1 - start
        natural = length >= smallest and window_hash(data, i, window) & mask == 0
        if natural or length == largest or i == len(data) - 1:
            expected.append(data[start:i + 1])
            start = i + 1
    assert chunks == expected
    assert all(smallest <= len(chunk) <= largest for chunk in chunks[:-1])
    assert all(len(chunk) <= largest for chunk in chunks)


@given(chunk_data, st.integers(1, 6))
def test_fixed_size_chunks_are_all_one_size_but_the_last(data, size):
    t = Tracer.none()
    chunks = content_defined_chunking.fixed_size(data, size, t.text("data", data))
    assert "".join(chunks) == data
    assert all(len(chunk) == size for chunk in chunks[:-1]) and all(1 <= len(chunk) <= size for chunk in chunks)


@given(chunk_data, chunk_data, chunk_data, st.integers(1, 4), st.sampled_from([1, 3, 7]))
def test_with_no_size_limits_cuts_depend_only_on_the_bytes_near_them(front, other_front, rest, window, mask):
    # With a smallest size of 1 and no largest size, a cut is decided by the window alone. So two
    # inputs that end in the same bytes are cut at the same places there, once the window is inside.
    def cuts_in_rest(data: str) -> list[int]:
        ends = list(itertools.accumulate(len(chunk) for chunk in run_content_defined(data, window, mask, 1, len(data) + 1)))
        offset = len(data) - len(rest)
        return [end - offset for end in ends if end - offset >= window]
    assert cuts_in_rest(front + rest) == cuts_in_rest(other_front + rest)


@given(seeds)
def test_chunking_counts_the_bytes_of_chunks_never_seen(seed):
    data = data_and_edit(Prng(seed))
    assume(data["after"] != "")
    events = recorded(content_defined_chunking.run, data)
    notes = [e["text"] for e in events if e["op"] == "note"]
    for scheme, note in zip(["fixed", "content"], notes):
        if scheme == "fixed":
            cut = lambda text: [text[i:i + data["fixed_size"]] for i in range(0, len(text), data["fixed_size"])]
        else:
            cut = lambda text: run_content_defined(text, data["window"], data["mask"], data["min_size"], data["max_size"])
        known = set(cut(data["before"]))
        fresh = [chunk for chunk in cut(data["after"]) if chunk not in known]
        assert f"lacks {len(fresh)} of the {len(cut(data['after']))} chunks" in note
        assert f"{sum(len(chunk) for chunk in fresh)} of" in note
    # On the strips, every byte of the new version ends up marked as stored or as new.
    for strip in ["fixed, after", "content, after"]:
        marked = [e for e in events if e["op"] == "text.mark" and e["id"] == strip]
        assert len(marked) == len(data["after"])


@given(seeds)
def test_chunking_of_one_version_reports_the_chunks_it_cut(seed):
    data = data_and_edit(Prng(seed))
    data["after"] = ""
    note = [e["text"] for e in recorded(content_defined_chunking.run, data) if e["op"] == "note"][-1]
    # The cuts, worked out from the definition: the window hash from scratch at every byte.
    lengths: list[int] = []
    start = 0
    for i in range(len(data["before"])):
        length = i + 1 - start
        natural = length >= data["min_size"] and window_hash(data["before"], i, data["window"]) & data["mask"] == 0
        if natural or length >= data["max_size"] or i + 1 == len(data["before"]):
            lengths.append(length)
            start = i + 1
    assert f"The same {len(data['before'])} bytes" in note
    assert f": {len(lengths)} chunks, between {min(lengths, default=0)} and {max(lengths, default=0)} bytes" in note
    assert note.endswith(f"allowed, {data['max_size']}: {lengths.count(data['max_size'])}")


def test_chunking_presets_cost_what_the_lesson_says():
    def costs(name: str) -> list[str]:
        return [e["text"] for e in recorded(content_defined_chunking.run, preset("content-defined-chunking", name))
                if e["op"] == "note"]
    front = costs("insert-at-front")
    assert "lacks 7 of the 7 chunks" in front[0] and "lacks 1 of the 8 chunks" in front[1]
    assert "4 of 27 bytes" in front[1]
    middle = costs("edit-in-the-middle")
    assert "lacks 6 of the 7 chunks" in middle[0] and "lacks 2 of the 8 chunks" in middle[1]
    assert "7 of 27 bytes" in middle[1]
    stretch = costs("no-cut-point")
    assert "lacks 7 of the 7 chunks" in stretch[0] and "lacks 3 of the 5 chunks" in stretch[1]
    assert "17 of 26 bytes" in stretch[1]


# -- dependency resolution -----------------------------------------------------------------


def resolve(data: dict, learn: bool) -> tuple[dict[str, int] | None, dependency_resolution.Resolver]:
    reg = dependency_resolution.Registry(data["packages"])
    t = Tracer.none()
    table = t.table("versions", reg.names, [str(c) for c in range(reg.newest())])
    resolver = dependency_resolution.Resolver(reg, learn, table, t.table("learned", [], ["used"]) if learn else None, t)
    if resolver.solve() is not None:
        return None, resolver
    return {reg.names[p]: resolver.version(p) for p in resolver.order}, resolver


def installs(data: dict) -> list[dict[str, int]]:
    """Every valid installation, by brute force: each package is absent or at one of its versions,
    the root is present, and every need of a present version is present and in range."""
    packages = data["packages"]
    needs = {(p["name"], r["version"]): r["needs"] for p in packages for r in p["versions"]}
    choices = [[r["version"] for r in packages[0]["versions"]]]
    choices += [[None] + [r["version"] for r in p["versions"]] for p in packages[1:]]
    valid = []
    for combination in itertools.product(*choices):
        chosen = {p["name"]: v for p, v in zip(packages, combination) if v is not None}
        if all(name in chosen and low <= chosen[name] <= high
               for package, v in chosen.items() for name, low, high in needs[(package, v)]):
            valid.append(chosen)
    return valid


@given(seeds)
def test_resolver_finds_a_valid_installation_exactly_when_one_exists(seed):
    data = registry(Prng(seed))
    valid = installs(data)
    for learn in (False, True):
        solution, _ = resolve(data, learn)
        assert (solution is not None) == bool(valid)
        if solution is not None:
            assert solution in valid


@given(seeds)
def test_learning_changes_the_work_and_not_the_answer(seed):
    data = registry(Prng(seed))
    plain, slow = resolve(data, False)
    learned, fast = resolve(data, True)
    assert plain == learned
    assert fast.attempts <= slow.attempts


@given(seeds)
def test_every_learned_conflict_is_true(seed):
    data = registry(Prng(seed))
    _, resolver = resolve(data, True)
    reg = resolver.registry
    valid = installs(data)
    for conflict in resolver.conflicts:
        together = {reg.names[q]: reg.versions[q][i] for q, i in conflict}
        assert not any(all(chosen.get(name) == v for name, v in together.items()) for chosen in valid)


@given(seeds)
def test_resolver_prefers_the_newest_version_that_can_work(seed):
    data = registry(Prng(seed))
    solution, resolver = resolve(data, True)
    assume(solution is not None)
    # The second package to be chosen gets the newest version that any valid installation gives it.
    second = resolver.registry.names[resolver.order[1]] if len(resolver.order) > 1 else None
    if second is not None:
        assert solution[second] == max(chosen[second] for chosen in installs(data) if second in chosen)


def test_resolver_presets_take_the_work_the_lesson_says():
    slow = resolve(preset("dependency-resolution", "thrashing"), False)
    fast = resolve(preset("dependency-resolution", "thrashing-learned"), True)
    assert slow[0] == fast[0] and (slow[1].attempts, fast[1].attempts) == (46, 18)
    assert sum(fast[1].used) == 1
    assert resolve(preset("dependency-resolution", "diamond-conflict"), True)[0] is None
    assert resolve(preset("dependency-resolution", "backtrack-once"), True)[0] == {"app": 1, "ui": 1, "net": 1, "cert": 1}
    assert resolve(preset("dependency-resolution", "newest-works"), True)[1].attempts == 4


# -- test impact selection -----------------------------------------------------------------


def closure(n: int, edges: list[list[int]]) -> list[list[bool]]:
    """reach[u][v]: can a change to u affect v? Warshall's algorithm on the matrix of edges."""
    reach = [[u == v for v in range(n)] for u in range(n)]
    for u, v in edges:
        reach[u][v] = True
    for k, u, v in itertools.product(range(n), repeat=3):
        if reach[u][k] and reach[k][v]:
            reach[u][v] = True
    return reach


@given(seeds)
def test_selection_is_everything_the_recorded_graph_reaches(seed):
    data = import_graph(Prng(seed))
    n = len(data["graph"]["nodes"])
    edges = data["graph"]["edges"]
    recorded_edges = [edge for edge in edges if edge not in data["unrecorded"]]
    t = Tracer.none()
    g = t.graph("files", data["graph"])
    is_test = [v in data["tests"] for v in range(n)]
    users = test_impact_selection.users_of(n, [(u, v) for u, v in recorded_edges])
    reached = test_impact_selection.select(g, users, data["changed"], is_test, t.queue("worklist"))
    assert reached == closure(n, recorded_edges)[data["changed"]]
    assert test_impact_selection.reached_from(data["changed"], users) == reached


@given(seeds)
def test_selection_trace_reports_the_tests_and_the_ones_it_missed(seed):
    data = import_graph(Prng(seed))
    n = len(data["graph"]["nodes"])
    known = closure(n, [edge for edge in data["graph"]["edges"] if edge not in data["unrecorded"]])[data["changed"]]
    really = closure(n, data["graph"]["edges"])[data["changed"]]
    events = recorded(test_impact_selection.run, data)
    marks = {}
    for e in events:
        if e["op"] == "graph.node":
            marks[e["node"]] = e["state"]
    for k, test in enumerate(data["tests"]):
        if test == data["changed"]:
            continue
        expected = "path" if known[test] else "target" if really[test] else "done"
        assert marks[test] == expected
    selected = [test for test in data["tests"] if known[test]]
    cost = sum(s for test, s in zip(data["tests"], data["seconds"]) if known[test])
    shown = {e["name"]: e["value"] for e in events if e["op"] == "var"}
    assert shown["tests selected"] == f"{len(selected)} of {len(data['tests'])}"
    assert shown["seconds to run"] == f"{cost} of {sum(data['seconds'])}"


@given(seeds)
def test_with_a_complete_graph_no_affected_test_is_skipped(seed):
    data = import_graph(Prng(seed))
    data["unrecorded"] = []
    events = recorded(test_impact_selection.run, data)
    assert not any(e["op"] == "graph.node" and e["state"] == "target" for e in events)


# -- syntax-tree diff ----------------------------------------------------------------------


def run_diff(old_spec: list, new_spec: list):
    t = Tracer.none()
    old = syntax_tree_diff.Tree(old_spec)
    new = syntax_tree_diff.Tree(new_spec)
    diff = syntax_tree_diff.Diff(old, new, syntax_tree_diff.draw(old, t.nodes("old", "tree")),
                                 syntax_tree_diff.draw(new, t.nodes("new", "tree")), t.table("script", [], ["step"]))
    return old, new, diff, diff.run()


def nested(tree, k: int) -> tuple:
    return (tree.kind[k], tree.name[k], tuple(nested(tree, child) for child in tree.children[k]))


def carry_out(old, new, edits) -> tuple:
    """Apply an edit script to the old tree, knowing the new tree only through what the script says:
    for an insert, the node's kind and name; for an insert or a move, the parent and the place among
    its children. Return the resulting tree."""
    deleted = {a for what, a, _ in edits if what == "delete"}
    name = {("old", a): old.name[a] for a in range(old.size()) if a not in deleted}
    kind = {("old", a): old.kind[a] for a in range(old.size()) if a not in deleted}
    placed = {}  # for moved and inserted nodes: (parent in the new tree, index among its children)
    for what, a, b in edits:
        if what == "update":
            name[("old", a)] = new.name[b]
        elif what == "insert":
            name[("new", b)], kind[("new", b)] = new.name[b], new.kind[b]
            placed[("new", b)] = (new.parent[b], new.children[new.parent[b]].index(b) if new.parent[b] >= 0 else 0)
        elif what == "move":
            placed[("old", a)] = (new.parent[b], new.children[new.parent[b]].index(b) if new.parent[b] >= 0 else 0)
    # What stays under each node, in its old order; moved and inserted nodes are put in from the top down.
    children = {node: [("old", c) for c in old.children[node[1]] if c not in deleted and ("old", c) not in placed]
                for node in kind if node[0] == "old"}
    children.update({node: [] for node in kind if node[0] == "new"})
    roots = [("old", 0)] if 0 not in deleted and ("old", 0) not in placed else []
    roots += [node for node, (parent, _) in placed.items() if parent < 0]
    assert len(roots) == 1

    def settle(node, b: int) -> tuple:
        for other, (parent, index) in sorted(placed.items(), key=lambda item: item[1][1]):
            if parent == b:
                children[node].insert(index, other)
        assert len(children[node]) == len(new.children[b])
        return (kind[node], name[node], tuple(settle(child, new.children[b][i]) for i, child in enumerate(children[node])))

    return settle(roots[0], 0)


@given(seeds)
def test_edit_script_turns_the_old_tree_into_the_new_one(seed):
    data = two_trees(Prng(seed))
    old, new, _, edits = run_diff(data["old"], data["new"])
    assert carry_out(old, new, edits) == nested(new, 0)


@given(seeds)
def test_matching_pairs_nodes_of_one_kind_one_to_one(seed):
    data = two_trees(Prng(seed))
    old, new, diff, edits = run_diff(data["old"], data["new"])
    for a, b in enumerate(diff.to_new):
        if b >= 0:
            assert diff.to_old[b] == a and old.kind[a] == new.kind[b]
    assert sum(1 for b in diff.to_new if b >= 0) == sum(1 for a in diff.to_old if a >= 0)
    inserts = sum(1 for what, _, _ in edits if what == "insert")
    deletes = sum(1 for what, _, _ in edits if what == "delete")
    assert inserts == sum(1 for a in diff.to_old if a < 0) and deletes == sum(1 for b in diff.to_new if b < 0)
    assert old.size() - deletes == new.size() - inserts


@given(seeds)
def test_a_tree_against_itself_needs_no_edit(seed):
    spec = flatten(random_tree(Prng(seed), 10, 0))
    assert run_diff(spec, spec)[3] == []


@given(seeds)
def test_renaming_one_node_is_at_most_a_few_edits_and_often_one(seed):
    prng = Prng(seed)
    spec = flatten(random_tree(prng, 10, 0))
    renamed = [list(node) for node in spec]
    k = prng.next_int(len(spec))
    renamed[k][2] = "renamed"
    old, new, diff, edits = run_diff(spec, renamed)
    assert carry_out(old, new, edits) == nested(new, 0)
    if diff.to_new[k] == k:  # when the node is matched with itself, the rename is one update there
        assert ("update", k, k) in edits


@given(st.lists(st.sampled_from("abcd"), max_size=7), st.lists(st.sampled_from("abcd"), max_size=7))
def test_line_diff_keeps_a_longest_common_subsequence(a, b):
    assert syntax_tree_diff.common_lines(a, b) == longest_common(tuple(a), tuple(b))


def test_tree_diff_presets_give_the_scripts_the_lesson_says():
    def script(name: str) -> list[str]:
        data = preset("syntax-tree-diff", name)
        return [e["label"] for e in recorded(syntax_tree_diff.run, data) if e["op"] == "grid.add_row"]
    assert script("renamed-variable") == ["update rate to tax"]
    assert script("moved-function") == ["move area"]
    assert script("added-argument") == ["insert key"]
    assert len(script("rewritten")) == 10


# -- operational transformation ------------------------------------------------------------

Op = operational_transformation.Op


@st.composite
def text_and_two_ops(draw):
    text = draw(st.text(alphabet="abc", max_size=5))
    ops = []
    for site in range(2):
        if text and draw(st.booleans()):
            ops.append(Op("delete", draw(st.integers(0, len(text) - 1)), "", site))
        else:
            ops.append(Op("insert", draw(st.integers(0, len(text))), draw(st.sampled_from("XYZ")), site))
    return text, ops[0], ops[1]


def applied(text: str, *ops: Op) -> str:
    """Carry out operations on a plain string, refusing any position that does not exist."""
    for op in ops:
        if op.kind == "insert":
            assert 0 <= op.position <= len(text)
            text = text[:op.position] + op.char + text[op.position:]
        elif op.kind == "delete":
            assert 0 <= op.position < len(text)
            text = text[:op.position] + text[op.position + 1:]
    return text


def intended(text: str, a: Op, b: Op) -> str:
    """What both edits mean, worked out with no positions to adjust: tag every original character,
    hang each insertion in the gap it was made in (A's before B's), drop each deleted character."""
    gaps: list[str] = [""] * (len(text) + 1)
    kept = [True] * len(text)
    for op in (a, b):
        if op.kind == "insert":
            gaps[op.position] += op.char
        else:
            kept[op.position] = False
    return "".join(gaps[i] + (text[i] if kept[i] else "") for i in range(len(text))) + gaps[len(text)]


@given(text_and_two_ops())
def test_transformed_operations_converge_on_what_both_meant(case):
    text, a, b = case
    transform = operational_transformation.transform
    via_a = applied(text, a, transform(b, a))
    via_b = applied(text, b, transform(a, b))
    assert via_a == via_b == intended(text, a, b)


@given(seeds)
def test_all_three_copies_agree_after_every_transformed_round(seed):
    data = concurrent_edits(Prng(seed))
    events = recorded(operational_transformation.run, data)
    final = [e["text"] for e in events if e["op"] == "note"][-1]
    if data["transform"]:
        text = data["text"]
        for step in data["rounds"]:
            a = operational_transformation.read(step["A"], 0)
            b = operational_transformation.read(step["B"], 1)
            text = intended(text, a, b)
        assert final.startswith(f"All three copies read {text}.")
    # Rebuild each strip from its events: every position used has to exist.
    copies = {"client A": data["text"], "server": data["text"], "client B": data["text"]}
    for e in events:
        if e["op"] == "text.splice":
            assert e["i"] + e["count"] <= len(copies[e["id"]])
            copies[e["id"]] = copies[e["id"]][:e["i"]] + e["text"] + copies[e["id"]][e["i"] + e["count"]:]
    assert final.startswith("All three") == (len(set(copies.values())) == 1)


def test_without_transformation_the_first_preset_diverges():
    data = preset("operational-transformation", "untransformed")
    final = [e["text"] for e in recorded(operational_transformation.run, data) if e["op"] == "note"][-1]
    assert "A reads hello owrld" in final and "B reads hello world" in final
    data["transform"] = True
    final = [e["text"] for e in recorded(operational_transformation.run, data) if e["op"] == "note"][-1]
    assert final.startswith("All three copies read hello world.")


def test_two_deletions_of_one_character_delete_it_once():
    transform = operational_transformation.transform
    a, b = Op("delete", 2, "", 0), Op("delete", 2, "", 1)
    assert transform(a, b).kind == "nothing" and transform(b, a).kind == "nothing"
    assert applied("abcd", a, transform(b, a)) == "abd"
