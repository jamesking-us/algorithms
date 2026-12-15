"""Generators for the context and tooling topics of the seventh phase: context compaction, prompt
caching, the repo map, tool search, search-and-replace edits, permission rules and Myers diff."""

from algoviz import Prng

from . import generator

WORDS = ["read", "write", "file", "test", "run", "search", "issue", "send", "chart", "table", "query", "log"]


def random_string(prng: Prng, alphabet: str, length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(length))


def random_words(prng: Prng, words: list[str], count: int) -> str:
    return " ".join(words[prng.next_int(len(words))] for _ in range(count))


@generator("language-models/context-compaction")
def conversation(prng: Prng) -> dict:
    """A script of 3 to 20 turns of 1 to 40 tokens, some flagged as decisions, a window of 60 to
    200 tokens with a threshold below it, and one of the three strategies."""
    window = 60 + prng.next_int(141)
    turns = []
    for i in range(3 + prng.next_int(18)):
        kind = ["user", "assistant", "tool", "tool"][prng.next_int(4)]
        turn = {"kind": kind, "tokens": 1 + prng.next_int(40)}
        if prng.next_int(4) == 0:
            turn["decision"] = f"decision {i}"
        turns.append(turn)
    return {
        "window": window,
        "threshold": window * (4 + prng.next_int(6)) // 10,
        "keep_recent": 1 + prng.next_int(5),
        "strategy": ["none", "summarise", "clear-tool-results"][prng.next_int(3)],
        "summary_line_tokens": 1 + prng.next_int(8),
        "placeholder_tokens": prng.next_int(4),
        "turns": turns,
    }


@generator("language-models/prompt-caching")
def session(prng: Prng) -> dict:
    """2 to 7 requests. Each usually extends the one before by a block or two; sometimes it repeats
    it, changes one of its blocks, or starts over. Gaps between requests may outlast the time to live."""
    names = ["system", "tools", "user", "assistant", "tool result"]
    blocks = [["system", random_words(prng, WORDS, 2), 5 + prng.next_int(40)]]
    requests = []
    now = 0
    for _ in range(2 + prng.next_int(6)):
        choice = prng.next_int(8)
        if choice == 0 and len(blocks) > 1:
            at = prng.next_int(len(blocks))
            blocks = blocks[:at] + [[blocks[at][0], random_words(prng, WORDS, 2), blocks[at][2]]] + blocks[at + 1:]
        elif choice == 1:
            blocks = [["system", random_words(prng, WORDS, 2), 5 + prng.next_int(40)]]
        elif choice != 2 and len(blocks) < 9:
            for _ in range(1 + prng.next_int(2)):
                name = names[min(len(blocks), 2 + prng.next_int(3))]
                blocks = blocks + [[name, random_words(prng, WORDS, 3), 1 + prng.next_int(30)]]
        requests.append({"at": now, "blocks": blocks})
        now += prng.next_int(5)
    prices = {"input": 2 + prng.next_int(20), "cache_write": 2 + prng.next_int(25), "cache_read": prng.next_int(4)}
    return {"prices": prices, "ttl": 1 + prng.next_int(6), "requests": requests}


@generator("language-models/repo-map")
def repository(prng: Prng) -> dict:
    """2 to 9 files on a lattice with up to twice as many references, an outline of a few words for
    each, a small budget and one or two conversations."""
    n = 2 + prng.next_int(8)
    nodes = [{"label": f"f{i}", "x": (1 + 3 * (i % 3)) / 8, "y": (1 + 3 * (i // 3)) / 8} for i in range(n)]
    edges = []
    for _ in range(prng.next_int(2 * n + 1)):
        u = prng.next_int(n)
        v = prng.next_int(n)
        if u != v and [u, v] not in edges:
            edges.append([u, v])
    outlines = [f"f{i}.py: " + random_words(prng, WORDS, 1 + prng.next_int(4)) for i in range(n)]
    conversations = []
    for c in range(1 + prng.next_int(2)):
        files = [f for f in range(n) if prng.next_int(4) == 0]
        conversations.append({"name": f"case {c + 1}", "files": files})
    return {
        "graph": {"directed": True, "nodes": nodes, "edges": edges},
        "outlines": outlines,
        "budget": prng.next_int(16),
        "conversations": conversations,
    }


@generator("agents/tool-search")
def catalogue(prng: Prng) -> dict:
    """1 to 9 tools described in a few words of a small vocabulary, and 1 to 4 tasks worded from the
    same vocabulary plus some ignored words, each needing one of the tools."""
    ignore = ["a", "the", "of", "to"]
    tools = []
    for k in range(1 + prng.next_int(9)):
        name = WORDS[prng.next_int(len(WORDS))] + "_" + WORDS[prng.next_int(len(WORDS))] + "_" + str(k)
        tools.append({
            "name": name,
            "description": random_words(prng, WORDS + ignore, 2 + prng.next_int(5)),
            "tokens": 10 + prng.next_int(190),
        })
    tasks = []
    for _ in range(1 + prng.next_int(4)):
        tasks.append({
            "query": random_words(prng, WORDS + ignore + ["draw", "picture"], 1 + prng.next_int(6)),
            "needs": tools[prng.next_int(len(tools))]["name"],
        })
    return {
        "search_tool_tokens": 10 + prng.next_int(90),
        "top_k": 1 + prng.next_int(3),
        "ignore": ignore,
        "tools": tools,
        "tasks": tasks,
    }


@generator("agents/search-replace-edit")
def edit_blocks(prng: Prng) -> dict:
    """A file of up to 24 characters over a small alphabet and 1 to 4 edits. A search text is usually
    cut from the file as the earlier edits should have left it, so that it matches once or more;
    sometimes it is random, and sometimes empty."""
    alphabet = ["ab", "ab =", "abc(,) "][prng.next_int(3)]
    file = random_string(prng, alphabet, prng.next_int(25))
    text = file  # what the file would be if every earlier edit had applied to its first match
    edits = []
    for _ in range(1 + prng.next_int(4)):
        choice = prng.next_int(6)
        if choice == 0 or not text:
            search = random_string(prng, alphabet, prng.next_int(4))
        else:
            start = prng.next_int(len(text))
            search = text[start:start + 1 + prng.next_int(5)]
        replace = random_string(prng, alphabet, prng.next_int(7))
        edits.append({"search": search, "replace": replace})
        if search and search in text:
            text = text.replace(search, replace, 1)
    return {"file": file, "edits": edits}


@generator("agents/permission-rules")
def rules_and_calls(prng: Prng) -> dict:
    """Up to 7 rules and 1 to 10 calls over three tools and a handful of arguments, in one of the three modes."""
    tools = ["bash", "read", "edit"]
    arguments = ["git status", "git push", "git diff main", "rm -rf build", "npm test", "src/app.js", "src/db.js", ".env", ""]
    patterns = ["*", "git *", "git status", "rm *", "src/*", ".env*", "npm test", "g*", ""]
    effects = ["allow", "allow", "ask", "deny"]
    rules = []
    for _ in range(prng.next_int(8)):
        tool = "*" if prng.next_int(5) == 0 else tools[prng.next_int(3)]
        rules.append({"effect": effects[prng.next_int(4)], "tool": tool, "pattern": patterns[prng.next_int(len(patterns))]})
    calls = []
    for _ in range(1 + prng.next_int(10)):
        call = {"tool": tools[prng.next_int(3)], "arg": arguments[prng.next_int(len(arguments))]}
        if prng.next_int(8) == 0:
            call["note"] = "A scripted remark about this call"
        calls.append(call)
    return {"mode": ["ask", "allow", "deny"][prng.next_int(3)], "rules": rules, "calls": calls}


@generator("strings/myers-diff")
def two_sequences(prng: Prng) -> dict:
    """Two strings of up to 9 characters over a small alphabet; half the time the second is the first with a few edits."""
    alphabet = ["AB", "ABC", "ABCD"][prng.next_int(3)]
    a = random_string(prng, alphabet, prng.next_int(10))
    if prng.next_int(2) == 0:
        b = a
        for _ in range(prng.next_int(4)):
            at = prng.next_int(len(b) + 1)
            if prng.next_int(2) == 0 and at < len(b):
                b = b[:at] + b[at + 1:]
            elif len(b) < 9:
                b = b[:at] + alphabet[prng.next_int(len(alphabet))] + b[at:]
    else:
        b = random_string(prng, alphabet, prng.next_int(10))
    return {"a": a, "b": b}
