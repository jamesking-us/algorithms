"""Generators for the version-control and build topics of the ninth phase: the Git object store,
rebasing, line blame, content-defined chunking, dependency resolution, test impact selection, the
syntax-tree diff and operational transformation."""

from algoviz import Prng, Tracer
from topics.developer_tools.operational_transformation import Op, apply, transform

from . import generator


def random_string(prng: Prng, alphabet: str, length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(length))


def edited(prng: Prng, text: str, alphabet: str) -> str:
    """A copy of a string with some characters deleted, replaced or inserted."""
    out = ""
    for ch in text:
        choice = prng.next_int(8)
        if choice == 0:
            continue
        if choice == 1:
            out += alphabet[prng.next_int(len(alphabet))]
        elif choice == 2:
            out += alphabet[prng.next_int(len(alphabet))] + ch
        else:
            out += ch
    if prng.next_int(6) == 0:
        out += alphabet[prng.next_int(len(alphabet))]
    return out


@generator("developer-tools/git-object-store")
def snapshots(prng: Prng) -> dict:
    """1 to 6 commits. Each is a snapshot of up to 4 files with contents from a small vocabulary, so
    that equal files and unchanged files are common; usually it is the parent's snapshot with a file or
    two changed. A commit has one earlier parent, sometimes two, and the files come in any order."""
    names = ["a", "b", "c", "d"]
    contents = ["", "A", "AB", "B", "XY"]
    commits: list[dict] = []
    for i in range(1 + prng.next_int(6)):
        parents: list[str] = []
        if i > 0:
            first = prng.next_int(i)
            parents.append(f"c{first + 1}")
            second = prng.next_int(i)
            if prng.next_int(4) == 0 and second != first:
                parents.append(f"c{second + 1}")
        if i > 0 and prng.next_int(5) > 0:
            files = [list(file) for file in commits[prng.next_int(i)]["files"]]
            for file in files:
                if prng.next_int(3) == 0:
                    file[1] = contents[prng.next_int(len(contents))]
            if files and prng.next_int(5) == 0:
                files.pop(prng.next_int(len(files)))
        else:
            files = [[name, contents[prng.next_int(len(contents))]] for name in names if prng.next_int(3) > 0]
        prng.shuffle(files)
        commits.append({"name": f"c{i + 1}", "branch": ["main", "side"][prng.next_int(2)], "parents": parents,
                        "files": files})
    return {"commits": commits}


@generator("developer-tools/rebase")
def branching_history(prng: Prng) -> dict:
    """2 to 9 commits in a tree: each has an earlier commit as its parent, often the one before it,
    and that parent's file with a few lines edited (sometimes none). The branch is usually the last
    commit and the new base is any commit, so that one is sometimes an ancestor of the other; the mode
    is a rebase or a merge."""
    alphabet = ["ABCDEFGH", "ABC"][prng.next_int(2)]
    count = 2 + prng.next_int(8)
    commits = [{"name": "c1", "parent": "", "file": random_string(prng, alphabet, prng.next_int(8))}]
    for i in range(1, count):
        parent = i - 1 if prng.next_int(2) == 0 else prng.next_int(i)
        file = commits[parent]["file"]
        if prng.next_int(6) > 0:
            file = edited(prng, file, alphabet + "XY")
        commits.append({"name": f"c{i + 1}", "parent": f"c{parent + 1}", "file": file})
    return {
        "commits": commits,
        "branch": f"c{count if prng.next_int(3) > 0 else 1 + prng.next_int(count)}",
        "onto": f"c{1 + prng.next_int(count)}",
        "mode": ["rebase", "rebase", "merge"][prng.next_int(3)],
    }


@generator("developer-tools/blame")
def file_history(prng: Prng) -> dict:
    """1 to 6 versions of a file of up to 7 lines over a small vocabulary, in which some lines differ
    only by spaces. Each version is the one before with lines deleted, replaced, inserted or
    respaced. Sometimes one or two commits are ignored."""
    words = ["a=1", "a = 1", "b=2", "b = 2", "go()", "end"]
    count = 1 + prng.next_int(6)
    lines = [words[prng.next_int(len(words))] for _ in range(prng.next_int(6))]
    commits: list[dict] = []
    for i in range(count):
        if i > 0:
            changed: list[str] = []
            respace = prng.next_int(5) == 0
            for line in lines:
                choice = prng.next_int(8)
                if respace:
                    changed.append(line.replace(" = ", "=") if " = " in line else line.replace("=", " = "))
                elif choice == 0:
                    continue
                elif choice == 1:
                    changed.append(words[prng.next_int(len(words))])
                elif choice == 2:
                    changed.append(words[prng.next_int(len(words))])
                    changed.append(line)
                else:
                    changed.append(line)
            lines = changed[:7]
        if i == count - 1 and not lines:
            lines = [words[prng.next_int(len(words))]]
        commits.append({"name": f"c{i + 1}", "lines": list(lines)})
    ignore = [f"c{i + 1}" for i in range(count) if prng.next_int(5) == 0] if prng.next_int(3) == 0 else []
    return {"commits": commits, "ignore": ignore}


@generator("developer-tools/content-defined-chunking")
def data_and_edit(prng: Prng) -> dict:
    """Up to 36 bytes over a few letters, sometimes with a long run of one letter, and either no
    second version or one with a byte or a few inserted, deleted or changed somewhere. Small window,
    mask and size limits of every kind, including a largest size equal to the smallest."""
    alphabet = ["ab ", "abcde ", "a"][prng.next_int(3)]
    before = random_string(prng, alphabet, prng.next_int(37))
    if prng.next_int(4) == 0:
        at = prng.next_int(len(before) + 1)
        before = (before[:at] + "-" * (4 + prng.next_int(12)) + before[at:])[:36]
    after = ""
    if prng.next_int(4) > 0:
        at = prng.next_int(len(before) + 1)
        choice = prng.next_int(3)
        if choice == 0:
            after = before[:at] + random_string(prng, alphabet + "X", 1 + prng.next_int(3)) + before[at:]
        elif choice == 1:
            after = before[:at] + before[at + 1 + prng.next_int(3):]
        else:
            after = before[:at] + "X" + before[at + 1:]
    smallest = 1 + prng.next_int(3)
    return {
        "before": before,
        "after": after,
        "fixed_size": 1 + prng.next_int(6),
        "window": 1 + prng.next_int(4),
        "mask": [1, 3, 3, 7][prng.next_int(4)],
        "min_size": smallest,
        "max_size": smallest + prng.next_int(7),
    }


@generator("developer-tools/dependency-resolution")
def registry(prng: Prng) -> dict:
    """A root package with one version and 1 to 5 others with 1 to 3 versions each, listed in any
    order. A version needs up to two other packages, each within a range of versions that may match
    one version, several or none. Needs may form cycles. With or without learning."""
    names = ["app", "ui", "net", "db", "log", "cert"][:2 + prng.next_int(5)]
    packages: list[dict] = []
    for p in range(len(names)):
        numbers = [1] if p == 0 else [v for v in [1, 2, 3] if prng.next_int(4) > 0]
        if not numbers:
            numbers = [1 + prng.next_int(3)]
        prng.shuffle(numbers)
        versions: list[dict] = []
        for v in numbers:
            needs: list[list] = []
            others = [q for q in range(1, len(names)) if q != p]
            prng.shuffle(others)
            for q in others[:prng.next_int(3) + (1 if p == 0 else 0)]:
                lowest = 1 + prng.next_int(3) * prng.next_int(2)
                needs.append([names[q], lowest, min(3, lowest + prng.next_int(3))])
            versions.append({"version": v, "needs": needs})
        packages.append({"name": names[p], "versions": versions})
    return {"learn": prng.next_int(3) > 0, "packages": packages}


@generator("developer-tools/test-impact-selection")
def import_graph(prng: Prng) -> dict:
    """2 to 10 files on a lattice, each importing some earlier ones. Some files are tests with a
    duration; any file is the one changed; and up to two of the imports happen at run time, so that
    the build's graph does not have them."""
    n = 2 + prng.next_int(9)
    nodes = [{"label": f"f{i}", "x": (1 + 2 * (i % 4)) / 8, "y": (1 + 2 * (i // 4)) / 6} for i in range(n)]
    edges = [[u, v] for v in range(n) for u in range(v) if prng.next_int(3) == 0]
    tests = [v for v in range(n) if prng.next_int(3) == 0]
    unrecorded = [list(edge) for edge in edges if prng.next_int(6) == 0][:2]
    return {
        "graph": {"directed": True, "nodes": nodes, "edges": edges},
        "tests": tests,
        "seconds": [1 + prng.next_int(9) for _ in tests],
        "changed": prng.next_int(n),
        "unrecorded": unrecorded,
    }


def random_tree(prng: Prng, budget: int, depth: int) -> list:
    """A nested syntax tree [kind, name, children] of at most `budget` nodes."""
    kinds = ["call", "name", "op"]
    names = ["", "x", "y", "f"]
    node = [kinds[prng.next_int(len(kinds))], names[prng.next_int(len(names))], []]
    budget -= 1
    while budget > 0 and depth < 3 and prng.next_int(5) > 0:
        child = random_tree(prng, 1 + prng.next_int(budget), depth + 1)
        budget -= count_nodes(child)
        node[2].append(child)
    return node


def count_nodes(tree: list) -> int:
    return 1 + sum(count_nodes(child) for child in tree[2])


def subtrees(tree: list) -> list[list]:
    found = [tree]
    for child in tree[2]:
        found += subtrees(child)
    return found


def copy_tree(tree: list) -> list:
    return [tree[0], tree[1], [copy_tree(child) for child in tree[2]]]


def flatten(tree: list) -> list[list]:
    """The tree as the topic reads it: [parent, kind, name] for each node, parents first."""
    out: list[list] = []

    def visit(node: list, parent: int) -> None:
        index = len(out)
        out.append([parent, node[0], node[1]])
        for child in node[2]:
            visit(child, index)

    visit(tree, -1)
    return out


@generator("developer-tools/syntax-tree-diff")
def two_trees(prng: Prng) -> dict:
    """A tree of up to 10 nodes over three kinds and a few names, so that equal subtrees are common,
    and a second tree: the same one after up to three renames, deletions, insertions or moves of a
    subtree, or sometimes an unrelated tree. Two short lists of lines go with them."""
    old = random_tree(prng, 1 + prng.next_int(10), 0)
    if prng.next_int(8) == 0:
        new = random_tree(prng, 1 + prng.next_int(10), 0)
    else:
        new = copy_tree(old)
        for _ in range(prng.next_int(5) * prng.next_int(2) + prng.next_int(2)):
            nodes = subtrees(new)
            node = nodes[prng.next_int(len(nodes))]
            choice = prng.next_int(4)
            if choice == 0:
                node[1] = ["", "x", "y", "f", "z"][prng.next_int(5)]
            elif choice == 1 and node[2]:
                node[2].pop(prng.next_int(len(node[2])))
            elif choice == 2:
                node[2].insert(prng.next_int(len(node[2]) + 1), random_tree(prng, 1 + prng.next_int(3), 2))
            elif node[2]:
                moved = node[2].pop(prng.next_int(len(node[2])))
                target = nodes[prng.next_int(len(nodes))]
                if target is not moved and all(target is not inner for inner in subtrees(moved)):
                    target[2].insert(prng.next_int(len(target[2]) + 1), moved)
                else:
                    node[2].append(moved)
    lines = ["a", "b", "c", "d"]
    old_lines = [lines[prng.next_int(len(lines))] for _ in range(prng.next_int(6))]
    new_lines = [line for line in old_lines if prng.next_int(4) > 0]
    if prng.next_int(2) == 0:
        new_lines.insert(prng.next_int(len(new_lines) + 1), lines[prng.next_int(len(lines))])
    return {"old": flatten(old), "new": flatten(new), "old_lines": old_lines, "new_lines": new_lines}


@generator("developer-tools/operational-transformation")
def concurrent_edits(prng: Prng) -> dict:
    """A text of up to 5 characters and 1 to 4 rounds. In each round both clients insert or delete
    at a position that exists in the text as it is then, often the same position. The rounds are
    played here to know the text; without transformation they stop once the copies differ."""
    text = random_string(prng, "abc", prng.next_int(6))
    transforming = prng.next_int(4) > 0
    quiet = Tracer.none()
    copy_a = quiet.text("a", text)
    copy_b = quiet.text("b", text)
    rounds: list[dict] = []
    for _ in range(1 + prng.next_int(4)):
        length = copy_a.size()
        steps: list[dict] = []
        for site in range(2):
            if length > 0 and prng.next_int(5) < 2:
                steps.append({"do": "delete", "at": prng.next_int(length)})
            else:
                steps.append({"do": "insert", "at": prng.next_int(length + 1), "char": "XYZ"[prng.next_int(3)]})
            if site == 1 and prng.next_int(3) == 0:
                steps[1]["at"] = min(steps[0]["at"], length - 1 if steps[1]["do"] == "delete" else length)
        rounds.append({"A": steps[0], "B": steps[1]})
        a = Op(steps[0]["do"], steps[0]["at"], steps[0].get("char", ""), 0)
        b = Op(steps[1]["do"], steps[1]["at"], steps[1].get("char", ""), 1)
        apply(copy_a, a, "done")
        apply(copy_a, transform(b, a) if transforming else b, "path")
        apply(copy_b, b, "done")
        apply(copy_b, transform(a, b) if transforming else a, "path")
        if copy_a.to_string() != copy_b.to_string():
            break
    return {"text": text, "transform": transforming, "rounds": rounds}
