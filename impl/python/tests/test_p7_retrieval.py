"""Embedding search, chunking, BM25, reciprocal rank fusion, MMR, HNSW and retrieval-augmented
generation, each checked against an independent computation or against what must always hold."""

import io
import json
import math
import re
from collections import Counter
from pathlib import Path

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.language_models import bm25
from topics.language_models import embedding_search as es
from topics.language_models import hnsw
from topics.language_models import maximal_marginal_relevance as mmr
from topics.language_models import reciprocal_rank_fusion as rrf
from topics.language_models import retrieval_augmented_generation as rag
from topics.language_models import text_chunking as tc

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
MODULES = {
    "language-models/embedding-search": es,
    "language-models/text-chunking": tc,
    "language-models/bm25": bm25,
    "language-models/reciprocal-rank-fusion": rrf,
    "language-models/maximal-marginal-relevance": mmr,
    "language-models/hnsw": hnsw,
    "language-models/retrieval-augmented-generation": rag,
}

seeds = st.integers(0, 2**32)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def run_events(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def generated(topic: str, seed: int) -> dict:
    return GENERATORS[topic](Prng(seed))


def last_var(events: list[dict], name: str):
    values = [e["value"] for e in events if e["op"] == "var" and e["name"] == name]
    return values[-1] if values else None


def table(events: list[dict], id: str) -> dict[tuple[int, int], object]:
    """The final contents of a table: numbers and cell texts by (row, column)."""
    cells: dict[tuple[int, int], object] = {}
    for e in events:
        if e.get("id") != id:
            continue
        if e["op"] == "grid.set":
            if e["value"] is None:
                cells.pop((e["r"], e["c"]), None)
            else:
                cells[(e["r"], e["c"])] = e["value"]
        if e["op"] == "grid.text":
            cells[(e["r"], e["c"])] = e["text"]
    return cells


def row_labels(events: list[dict], id: str) -> list[str]:
    labels: list[str] = []
    for e in events:
        if e.get("id") == id and e["op"] == "grid.new":
            labels = list(e["row_labels"] or [])
        if e.get("id") == id and e["op"] == "grid.add_row":
            labels.append(e["label"])
    return labels


def test_every_preset_is_short_enough_to_watch():
    for topic, module in MODULES.items():
        listed = json.loads((CATALOG / topic / "topic.json").read_text(encoding="utf-8"))["inputs"]
        assert 3 <= len(listed) <= 4, topic
        for entry in listed:
            assert 30 <= len(run_events(module, preset(topic, entry["id"]))) <= 500, (topic, entry["id"])


def test_generators_produce_runnable_inputs():
    for topic, module in MODULES.items():
        for seed in range(40):
            run_events(module, generated(topic, seed))


# -- embedding similarity search ----------------------------------------------------------


def true_cosine(a: list[float], b: list[float]) -> float:
    la = math.hypot(a[0], a[1])
    lb = math.hypot(b[0], b[1])
    return 0.0 if la == 0.0 or lb == 0.0 else (a[0] * b[0] + a[1] * b[1]) / (la * lb)


@given(st.one_of(st.just(0.0), st.floats(1e-9, 1e9)))
def test_newton_square_root_agrees_with_the_library(x):
    # Forty fixed steps are plenty for the sizes a product of two squared lengths takes here.
    assert math.isclose(es.square_root(x), math.sqrt(x), rel_tol=1e-12, abs_tol=0.0)


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_embedding_search_ranks_by_cosine(seed):
    input = generated("language-models/embedding-search", seed)
    events = run_events(es, input)
    query = input["query"]["vector"]
    cosines = [true_cosine(text["vector"], query) for text in input["texts"]]
    cells = table(events, "similarity")
    for i, cosine in enumerate(cosines):
        assert math.isclose(cells[(i, es.COSINE)], cosine, abs_tol=1e-9)
    top = [es.NAMES.index(name) for name in last_var(events, "top k").split(", ") if name]
    k = min(input["k"], len(cosines))
    assert len(top) == k
    # Most similar first, and nothing left out is more similar than anything kept.
    assert all(cosines[top[r]] >= cosines[top[r + 1]] - 1e-9 for r in range(k - 1))
    left_out = [c for i, c in enumerate(cosines) if i not in top]
    if top and left_out:
        assert max(left_out) <= cosines[top[-1]] + 1e-9
    # Equally similar texts come in input order.
    assert all(top[r] < top[r + 1] for r in range(k - 1) if abs(cosines[top[r]] - cosines[top[r + 1]]) < 1e-12)
    assert [cells.get((i, es.RANK)) for i in top] == list(range(1, k + 1))


def test_length_does_not_matter_and_direction_does():
    events = run_events(es, preset("language-models/embedding-search", "length-ignored"))
    cells = table(events, "similarity")
    assert last_var(events, "top k") == "A, C"
    dots = [cells[(i, es.DOT)] for i in range(5)]
    assert dots.index(max(dots)) == 1  # the largest dot product is B's, which is not in the top two
    assert cells[(0, es.COSINE)] == cells[(2, es.COSINE)] == 1.0
    scaled = preset("language-models/embedding-search", "help-centre")
    before = last_var(run_events(es, scaled), "top k")
    for text in scaled["texts"]:
        text["vector"] = [7 * text["vector"][0], 7 * text["vector"][1]]
    assert last_var(run_events(es, scaled), "top k") == before


# -- chunking -------------------------------------------------------------------------------


def chunk_rows(events: list[dict], method: str, columns: int) -> list[list[int]]:
    """For each chunk of a method, the token columns its row holds a number in, in order."""
    labels = row_labels(events, "chunks")
    cells = table(events, "chunks")
    rows = [r for r, label in enumerate(labels) if label.startswith(method + " ")]
    return [[c for c in range(columns) if isinstance(cells.get((r, c)), int)] for r in rows]


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_chunks_cover_the_document_within_their_sizes(seed):
    input = generated("language-models/text-chunking", seed)
    events = run_events(tc, input)
    words = " ".join(input["paragraphs"]).split()
    n = len(words)

    # Fixed size: the standard sliding window.
    step = input["size"] - input["overlap"]
    expected = []
    for start in range(0, n, step):
        expected.append(list(range(start, min(start + input["size"], n))))
        if start + input["size"] >= n:
            break
    assert chunk_rows(events, "fixed", n) == expected

    # Boundary-aware: a partition into pieces within the limit that stop at the best break in reach.
    paragraph_ends = set()
    count = 0
    for paragraph in input["paragraphs"]:
        count += len(paragraph.split())
        paragraph_ends.add(count - 1)
    sentence_ends = {i for i, word in enumerate(words) if word[-1] in ".!?"}
    pieces = chunk_rows(events, "boundary", n)
    assert [token for piece in pieces for token in piece] == list(range(n))
    for piece in pieces:
        first, last = piece[0], piece[-1]
        assert len(piece) <= input["limit"]
        reach = min(first + input["limit"], n) - 1
        window = range(first, reach + 1)
        if reach == n - 1:
            assert last == reach
        elif any(i in paragraph_ends for i in window):
            assert last == max(i for i in window if i in paragraph_ends)
        elif any(i in sentence_ends for i in window):
            assert last == max(i for i in window if i in sentence_ends)
        else:
            assert last == reach

    # The fact column says "all" exactly for the chunks that contain every token of the fact.
    fact = input["fact"].split()
    spans = [i for i in range(n - len(fact) + 1) if fact and words[i : i + len(fact)] == fact]
    cells = table(events, "chunks")
    labels = row_labels(events, "chunks")
    for r, label in enumerate(labels[2:], start=2):
        held = [c for c in range(n) if isinstance(cells.get((r, c)), int)]
        verdict = cells.get((r, n))
        if not spans:
            assert verdict is None
            continue
        wanted = set(range(spans[0], spans[0] + len(fact)))
        assert verdict == ("all" if wanted <= set(held) else "part" if wanted & set(held) else None)


def test_the_presets_show_the_cut_and_the_rescue():
    def verdicts(name: str) -> dict[str, str]:
        events = run_events(tc, preset("language-models/text-chunking", name))
        labels = row_labels(events, "chunks")
        cells = table(events, "chunks")
        last = max(c for (_, c) in cells)
        return {labels[r]: cells[(r, last)] for r in range(2, len(labels)) if (r, last) in cells}

    assert verdicts("cut-in-half") == {"fixed 1": "part", "fixed 2": "part", "boundary 2": "all"}
    assert verdicts("overlap-rescues")["fixed 2"] == "all"
    assert verdicts("paragraphs") == {"fixed 1": "part", "fixed 2": "part", "boundary 2": "all"}
    assert "all" not in verdicts("long-sentence").values()


# -- BM25 -----------------------------------------------------------------------------------


def reference_bm25(documents: list[str], query: str, k1: float, b: float) -> list[float]:
    docs = [Counter(d.split()) for d in documents]
    lengths = [sum(c.values()) for c in docs]
    average = sum(lengths) / len(docs) if sum(lengths) > 0 else 1.0
    scores = []
    for counts, length in zip(docs, lengths):
        score = 0.0
        for word in dict.fromkeys(query.split()):
            n = sum(1 for c in docs if c[word] > 0)
            idf = math.log(1 + (len(docs) - n + 0.5) / (n + 0.5))
            f = counts[word]
            if f > 0:
                score += idf * f * (k1 + 1) / (f + k1 * (1 - b + b * length / average))
        scores.append(score)
    return scores


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_bm25_scores_match_the_formula(seed):
    input = generated("language-models/bm25", seed)
    events = run_events(bm25, input)
    expected = reference_bm25(input["documents"], input["query"], input["k1"], input["b"])
    words = len(dict.fromkeys(input["query"].split()))
    cells = table(events, "scores")
    scores = [cells[(d, words)] for d in range(len(expected))]
    for got, want in zip(scores, expected):
        assert math.isclose(got, want, rel_tol=1e-9, abs_tol=1e-9)
    order = sorted(range(len(scores)), key=lambda d: (-scores[d], d))
    assert [cells[(d, words + 1)] for d in order] == list(range(1, len(order) + 1))
    assert last_var(events, "best") == f"D{order[0] + 1}"


def test_bm25_presets_show_rarity_length_and_saturation():
    def best(name: str) -> str:
        return last_var(run_events(bm25, preset("language-models/bm25", name)), "best")

    assert best("rare-word") == "D3"
    assert best("long-document") == "D1" and best("no-length-penalty") == "D2"
    saturating = preset("language-models/bm25", "repeats-saturate")
    scores = reference_bm25(saturating["documents"], saturating["query"], saturating["k1"], saturating["b"])
    assert scores[0] < scores[1] < scores[2] < 2 * scores[0]


# -- reciprocal rank fusion -----------------------------------------------------------------


def reference_fusion(keyword: list[float], semantic: list[float], k: float) -> dict[int, float]:
    fused: dict[int, float] = {}
    for scores in (keyword, semantic):
        returned = sorted((d for d in range(len(scores)) if scores[d] > 0), key=lambda d: (-scores[d], d))
        for rank, d in enumerate(returned, start=1):
            fused[d] = fused.get(d, 0.0) + 1 / (k + rank)
    return fused


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_fusion_sums_reciprocal_ranks(seed):
    input = generated("language-models/reciprocal-rank-fusion", seed)
    events = run_events(rrf, input)
    expected = reference_fusion(input["keyword"], input["semantic"], input["k"])
    cells = table(events, "fusion")
    for d in range(len(input["documents"])):
        if d in expected:
            assert math.isclose(cells[(d, rrf.FUSED)], rrf.SHOWN * expected[d], rel_tol=1e-9)
        else:
            assert (d, rrf.FUSED) not in cells and (d, rrf.FINAL) not in cells
    # The final order is by fused score; the implementation's own sums decide exact ties.
    final = sorted(expected, key=lambda d: (-cells[(d, rrf.FUSED)], d))
    assert [cells[(d, rrf.FINAL)] for d in final] == list(range(1, len(final) + 1))
    assert all(expected[final[r]] >= expected[final[r + 1]] - 1e-12 for r in range(len(final) - 1))


def test_fusion_presets():
    def winner(name: str) -> str:
        events = run_events(rrf, preset("language-models/reciprocal-rank-fusion", name))
        return [e["text"] for e in events if e["op"] == "note"][-1]

    assert winner("consistent-wins") == "account recovery steps wins: keyword rank 2, semantic rank 2"
    assert winner("small-k") == "password reset guide wins: keyword rank 1, semantic rank 4"
    assert winner("found-by-one") == "account recovery steps wins: keyword rank 2, semantic rank 2"


# -- maximal marginal relevance ---------------------------------------------------------------


def reference_mmr(candidates: list[list[float]], query: list[float], weight: float, k: int) -> list[int]:
    def similarity(a, b):
        return 1 / (1 + math.dist(a, b) ** 2)

    picked: list[int] = []
    while len(picked) < min(k, len(candidates)):
        def score(i: int) -> float:
            repeat = max((similarity(candidates[i], candidates[p]) for p in picked), default=0.0)
            return weight * similarity(candidates[i], query) - (1 - weight) * repeat

        remaining = [i for i in range(len(candidates)) if i not in picked]
        best = max(score(i) for i in remaining)
        # Scores within rounding error of the best are ties; any of them is an acceptable pick.
        picked.append(min(i for i in remaining if score(i) >= best - 1e-12))
    return picked


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_mmr_picks_greedily(seed):
    input = generated("language-models/maximal-marginal-relevance", seed)
    events = run_events(mmr, input)
    picks = [mmr.NAMES.index(name) for name in last_var(events, "picks").split(", ") if name]
    candidates, query, weight = input["candidates"], input["query"], input["lambda"]

    def similarity(a, b):
        return 1 / (1 + math.dist(a, b) ** 2)

    assert len(picks) == min(input["k"], len(candidates)) and len(set(picks)) == len(picks)
    for position, pick in enumerate(picks):
        earlier = picks[:position]

        def score(i: int) -> float:
            repeat = max((similarity(candidates[i], candidates[p]) for p in earlier), default=0.0)
            return weight * similarity(candidates[i], query) - (1 - weight) * repeat

        assert all(score(pick) >= score(i) - 1e-9 for i in range(len(candidates)) if i not in earlier)


def test_mmr_presets_go_from_copies_to_spread():
    def picks(name: str) -> str:
        input = preset("language-models/maximal-marginal-relevance", name)
        got = last_var(run_events(mmr, input), "picks")
        want = reference_mmr(input["candidates"], input["query"], input["lambda"], input["k"])
        assert got == ", ".join(mmr.NAMES[i] for i in want)
        return got

    assert picks("relevance-only") == "C, A, B"
    assert picks("one-copy-less") == "C, A, D"
    assert picks("balanced") == "C, D, E"
    assert picks("diversity-first") == "C, F, H"


# -- HNSW -----------------------------------------------------------------------------------


def build(input: dict) -> hnsw.Hnsw:
    index = hnsw.Hnsw(Tracer.none(), input["extent"], input["layers"], input["m"], input["ef_construction"], Prng(input["seed"]))
    for x, y in input["points"]:
        index.insert(float(x), float(y))
    return index


def distance2(index: hnsw.Hnsw, p: int, q: list[float]) -> float:
    return (index.xs[p] - q[0]) ** 2 + (index.ys[p] - q[1]) ** 2


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_hnsw_graph_is_well_formed(seed):
    input = generated("language-models/hnsw", seed)
    index = build(input)
    n = len(input["points"])
    # Levels come from the shared generator, one toss at a time.
    prng = Prng(input["seed"])
    levels = []
    for _ in range(n):
        level = 0
        while level < input["layers"] - 1 and prng.next_int(input["m"]) == 0:
            level += 1
        levels.append(level)
    for layer in range(input["layers"]):
        for p in range(n):
            links = index.links[layer][p]
            assert (index.dot[layer][p] >= 0) == (levels[p] >= layer)
            assert len(links) <= index.capacity(layer) and len(set(links)) == len(links) and p not in links
            for other in links:
                assert p in index.links[layer][other]  # links go both ways
                assert levels[p] >= layer and levels[other] >= layer
    if n:
        assert index.top == max(levels) and levels[index.entry] == index.top


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_hnsw_search_returns_a_local_best(seed):
    input = generated("language-models/hnsw", seed)
    n = len(input["points"])
    if n == 0:
        assert last_var(run_events(hnsw, input), "points") == 0
        return
    index = build(input)
    query = [float(input["query"][0]), float(input["query"][1])]
    found = index.search(query[0], query[1], input["ef"])
    distances = [distance2(index, p, query) for p in found]
    assert 1 <= len(found) <= input["ef"] and len(set(found)) == len(found)
    assert distances == sorted(distances)
    # No link out of the beam leads to anything nearer than the beam's worst member, unless the beam has room.
    for p in found:
        for other in index.links[0][p]:
            if other not in found:
                assert len(found) == input["ef"] and distance2(index, other, query) >= distances[-1]
    assert index.measured == sum(1 for d in index.far if d >= 0.0) <= n

    # The trace says "true nearest" exactly when brute force agrees.
    events = run_events(hnsw, input)
    note = [e["text"] for e in events if e["op"] == "note"][-1]
    nearest = min(distance2(index, p, query) for p in range(n))
    assert note.startswith(hnsw.NAMES[found[0]] + " is the true nearest") == (distances[0] == nearest)
    assert last_var(events, "distances measured") == index.measured
    assert last_var(events, "brute force measures") == n


@settings(max_examples=100, deadline=None)
@given(seeds)
def test_hnsw_with_a_beam_as_wide_as_the_layer_is_exact_where_the_graph_is_connected(seed):
    input = generated("language-models/hnsw", seed)
    n = len(input["points"])
    if n == 0:
        return
    index = build(input)
    query = [float(input["query"][0]), float(input["query"][1])]
    found = index.search(query[0], query[1], n)
    # Everything reachable in layer 0 from where the descent lands must be in the result.
    reached = set()
    stack = [found[0]]
    while stack:
        p = stack.pop()
        if p not in reached:
            reached.add(p)
            stack.extend(index.links[0][p])
    assert set(found) == reached
    assert distance2(index, found[0], query) == min(distance2(index, p, query) for p in reached)


def test_hnsw_presets():
    def story(name: str) -> tuple[str, int]:
        events = run_events(hnsw, preset("language-models/hnsw", name))
        return [e["text"] for e in events if e["op"] == "note"][-1], last_var(events, "distances measured")

    assert story("found") == ("G is the true nearest neighbour, found after measuring 6 of 16 points", 6)
    assert story("greedy-misses")[0].startswith("The search settled on P, but I is nearer")
    assert story("wider-beam") == ("I is the true nearest neighbour, found after measuring 11 of 16 points", 11)
    assert story("more-links")[0].startswith("I is the true nearest neighbour")


# -- retrieval-augmented generation -----------------------------------------------------------


def plain_words(text: str) -> list[str]:
    return [w for w in (re.sub(r"[^a-z0-9]", "", piece.lower()) for piece in text.split(" ")) if w]


def reference_overlap(question: str, text: str) -> int:
    return len((set(plain_words(question)) - set(rag.STOPWORDS)) & set(plain_words(text)))


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_rag_pipeline_keeps_its_promises(seed):
    input = generated("language-models/retrieval-augmented-generation", seed)
    events = run_events(rag, input)
    chunks = [label.split(": ", 1)[1] for label in row_labels(events, "chunks")]
    assert "".join(chunks).replace(" ", "") == "".join(input["documents"]).replace(" ", "")
    cells = table(events, "chunks")
    question = input["question"]

    # Retrieval: the k chunks with the largest positive overlap, earlier chunks first among equals.
    overlaps = [reference_overlap(question, chunk) for chunk in chunks]
    assert [cells[(c, rag.OVERLAP)] for c in range(len(chunks))] == overlaps
    wanted = sorted((c for c in range(len(chunks)) if overlaps[c] > 0), key=lambda c: (-overlaps[c], c))[: input["k"]]
    ranked = sorted((c for c in range(len(chunks)) if (c, rag.RANK) in cells), key=lambda c: cells[(c, rag.RANK)])
    assert ranked == wanted

    # The prompt: instructions, then chunks in rank order while they fit, then the question, within the budget.
    count = lambda text: len(text.split())
    room = input["budget"] - count(input["instructions"]) - count(question)
    included = []
    for c in wanted:
        if count(chunks[c]) <= room:
            included.append(c)
            room -= count(chunks[c])
    labels = row_labels(events, "prompt")
    assert labels == ["instructions"] + [f"C{c + 1}" for c in included] + ["question"]
    prompt = table(events, "prompt")
    total = count(input["instructions"]) + sum(count(chunks[c]) for c in included) + count(question)
    assert prompt[(len(labels) - 1, rag.TOTAL)] == total
    if included:
        assert total <= input["budget"]
    assert [cells.get((c, rag.PROMPT)) for c in wanted] == ["in" if c in included else "out" for c in wanted]

    # The stand-in can only copy a sentence that is in the prompt, or say it does not know.
    reply = row_labels(events, "reply")[0]
    answer = table(events, "reply")
    if reply == rag.NO_ANSWER and answer[(0, rag.SOURCE)] == "-":
        assert all(reference_overlap(question, chunks[c]) == 0 for c in included)
    else:
        source = int(answer[(0, rag.SOURCE)][1:]) - 1
        assert source in included and reply == chunks[source]
        assert overlaps[source] == max(overlaps[c] for c in included)
    expected = plain_words(input["expected"])
    said = plain_words(reply)
    correct = any(said[i : i + len(expected)] == expected for i in range(len(said) - len(expected) + 1)) and bool(expected)
    correct = correct and answer[(0, rag.SOURCE)] != "-"
    assert answer[(0, rag.CORRECT)] == ("yes" if correct else "no")


def test_rag_presets_tell_the_three_stories():
    def outcome(name: str) -> tuple[str, str, str]:
        events = run_events(rag, preset("language-models/retrieval-augmented-generation", name))
        answer = table(events, "reply")
        return row_labels(events, "reply")[0], answer[(0, rag.SOURCE)], answer[(0, rag.CORRECT)]

    assert outcome("retrieved") == ("Refunds are paid within five working days.", "C1", "yes")
    assert outcome("not-retrieved") == ("We call you back within an hour.", "C6", "no")
    assert outcome("budget-squeeze") == ("Refunds need a receipt.", "C2", "no")
    assert outcome("nothing-fits") == (rag.NO_ANSWER, "-", "no")
