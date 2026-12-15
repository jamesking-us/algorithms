from algoviz import Prng

from . import generator

SQUARE = {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5}
WORDS = ["refund", "card", "days", "order", "ship", "free", "code", "reset", "the", "a", "in", "is"]
ENDINGS = [".", ".", ".", "?", "!", ""]


def pick(prng: Prng, options: list):
    return options[prng.next_int(len(options))]


def half_steps(prng: Prng, low: int, high: int) -> float:
    """A multiple of one half between low and high, so equal lengths, directions and distances are common."""
    return low + prng.next_int(2 * (high - low) + 1) / 2


def sentence(prng: Prng, longest: int) -> str:
    """One to `longest` words, usually ending in a full stop."""
    words = [pick(prng, WORDS) for _ in range(1 + prng.next_int(longest))]
    return " ".join(words) + pick(prng, ENDINGS)


@generator("language-models/embedding-search")
def embedded_texts(prng: Prng) -> dict:
    """One to ten vectors on a coarse lattice: parallel, opposite, perpendicular and zero vectors all turn up."""
    texts = []
    for i in range(1 + prng.next_int(10)):
        texts.append({"text": f"text {i + 1}", "vector": [half_steps(prng, -4, 4), half_steps(prng, -4, 4)]})
    query = {"text": "the query", "vector": [half_steps(prng, -4, 4), half_steps(prng, -4, 4)]}
    return {"plane": SQUARE, "texts": texts, "query": query, "k": prng.next_int(len(texts) + 2)}


@generator("language-models/text-chunking")
def document_to_chunk(prng: Prng) -> dict:
    """One to three paragraphs of short sentences, some without a full stop, and any size, overlap and limit."""
    paragraphs = []
    for _ in range(1 + prng.next_int(3)):
        paragraphs.append(" ".join(sentence(prng, 5) for _ in range(1 + prng.next_int(3))))
    words = " ".join(paragraphs).split(" ")
    kind = prng.next_int(4)
    if kind == 0:
        fact = ""
    elif kind == 1:
        fact = "no such words"
    else:
        first = prng.next_int(len(words))
        fact = " ".join(words[first : first + 1 + prng.next_int(5)])
    size = 1 + prng.next_int(8)
    return {"paragraphs": paragraphs, "fact": fact, "size": size, "overlap": prng.next_int(size), "limit": 1 + prng.next_int(9)}


@generator("language-models/bm25")
def keyword_collection(prng: Prng) -> dict:
    """One to five documents of up to ten words from a small vocabulary (some empty), a query of one to three words."""
    vocabulary = WORDS[:6]
    documents = []
    for _ in range(1 + prng.next_int(5)):
        documents.append(" ".join(pick(prng, vocabulary) for _ in range(prng.next_int(11))))
    query = " ".join(pick(prng, vocabulary + ["zebra"]) for _ in range(1 + prng.next_int(3)))
    return {"documents": documents, "query": query, "k1": pick(prng, [0, 0.5, 1.2, 2]), "b": pick(prng, [0, 0.5, 0.75, 1])}


@generator("language-models/reciprocal-rank-fusion")
def two_rankings(prng: Prng) -> dict:
    """One to eight documents with scores from a few values, so ties and documents missing from a list are common."""
    count = 1 + prng.next_int(8)
    keyword = [pick(prng, [0, 0, 1.5, 3, 4.5, 7, 12]) for _ in range(count)]
    semantic = [pick(prng, [0, 0.2, 0.4, 0.6, 0.8, 0.9]) for _ in range(count)]
    return {
        "documents": [f"doc {d + 1}" for d in range(count)],
        "keyword": keyword,
        "semantic": semantic,
        "k": pick(prng, [0, 1, 10, 60]),
    }


@generator("language-models/maximal-marginal-relevance")
def candidates_to_rerank(prng: Prng) -> dict:
    """One to ten candidates on a coarse lattice (copies and equal distances are common), any lambda and k."""
    candidates = [[half_steps(prng, 0, 6), half_steps(prng, 0, 6)] for _ in range(1 + prng.next_int(10))]
    return {
        "plane": {"x_min": 0, "x_max": 6, "y_min": 0, "y_max": 6},
        "candidates": candidates,
        "query": [half_steps(prng, 0, 6), half_steps(prng, 0, 6)],
        "lambda": pick(prng, [0, 0.2, 0.5, 0.7, 1]),
        "k": prng.next_int(len(candidates) + 2),
    }


@generator("language-models/hnsw")
def points_to_index(prng: Prng) -> dict:
    """Up to eighteen points, on a coarse lattice half the time (ties and copies), one to three layers, few links."""
    coarse = prng.next_int(2) == 0
    points = []
    for _ in range(prng.next_int(19)):
        if coarse:
            points.append([8 * prng.next_int(6), 8 * prng.next_int(6)])
        else:
            points.append([prng.next_int(41), prng.next_int(41)])
    return {
        "extent": 40,
        "points": points,
        "layers": 1 + prng.next_int(3),
        "m": 1 + prng.next_int(3),
        "ef_construction": 1 + prng.next_int(5),
        "seed": prng.next_int(1000),
        "query": [prng.next_int(41), prng.next_int(41)],
        "ef": 1 + prng.next_int(4),
    }


@generator("language-models/retrieval-augmented-generation")
def corpus_and_question(prng: Prng) -> dict:
    """One to three documents of short sentences, a question from the same few words, any k and token budget."""
    documents = []
    for _ in range(1 + prng.next_int(3)):
        documents.append(" ".join(sentence(prng, 6) for _ in range(1 + prng.next_int(3))))
    question = " ".join(pick(prng, WORDS + ["When", "Refund"]) for _ in range(1 + prng.next_int(5))) + "?"
    if prng.next_int(3) == 0:
        expected = "no such words"
    else:
        words = " ".join(documents).split(" ")
        first = prng.next_int(len(words))
        expected = " ".join(words[first : first + 1 + prng.next_int(3)])
    return {
        "documents": documents,
        "question": question,
        "expected": expected,
        "instructions": pick(prng, ["Answer from the context.", "Use only the context below to answer.", ""]),
        "k": prng.next_int(5),
        "budget": prng.next_int(41),
    }
