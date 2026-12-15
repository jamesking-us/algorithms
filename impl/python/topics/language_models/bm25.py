"""BM25: rank documents for a keyword query. A query word counts for more the rarer it is in the
collection and the more often it occurs in the document, with less gain from each repeat, and
occurrences in a long document count for less. A token here is a whitespace-separated word."""

import math

from algoviz import Tracer, fmath


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def split_words(text: str) -> list[str]:
    """The whitespace-separated words of a text."""
    found: list[str] = []
    word = ""
    for ch in text:
        if ch != " ":
            word += ch
        elif word != "":
            found.append(word)
            word = ""
    if word != "":
        found.append(word)
    return found


def distinct(words: list[str]) -> list[str]:
    """The different words of a list, in order of first appearance."""
    found: list[str] = []
    for word in words:
        if word not in found:
            found.append(word)
    return found


def inverse_document_frequency(documents: int, containing: int) -> float:
    """How much one occurrence of a word is worth: large for a word few documents contain, near zero for one in all."""
    return fmath.log(1.0 + (documents - containing + 0.5) / (containing + 0.5))


def term_score(idf: float, frequency: int, length: int, average_length: float, k1: float, b: float) -> float:
    """One query word's part of one document's score."""
    if frequency == 0:
        return 0.0
    crowding = 1.0 - b + b * length / average_length  # 1 for a document of average length
    return idf * frequency * (k1 + 1.0) / (frequency + k1 * crowding)


class Bm25:
    """A small collection ready to be searched: for each document its length and how often each
    query word occurs in it, in the table `counts`, and the scores as they are worked out."""

    def __init__(self, t: Tracer, documents: list[str], words: list[str], k1: float, b: float) -> None:
        self.t = t
        self.documents = documents
        self.words = words
        self.k1 = k1
        self.b = b
        rows = [f"D{d + 1}: {documents[d]}" for d in range(len(documents))]
        self.counts = t.table("counts", rows + ["documents with the word", "idf"], words + ["length"])
        self.scores = t.table("scores", [f"D{d + 1}" for d in range(len(documents))], words + ["score", "rank"])
        self.average_length = 1.0
        self.idf: list[float] = []

    def count_document(self, d: int) -> None:
        """Count the document's tokens and how often each query word occurs among them."""
        tokens = split_words(self.documents[d])
        for j in range(len(self.words)):
            frequency = 0
            for token in tokens:
                if token == self.words[j]:
                    frequency += 1
            self.counts.set(d, j, frequency)
        self.counts.set(d, len(self.words), len(tokens))

    def weigh_words(self) -> None:
        """Work out the average document length and each query word's inverse document frequency."""
        documents = len(self.documents)
        total = 0
        for d in range(documents):
            total += self.counts.value(d, len(self.words))
        if total > 0:
            self.average_length = total / documents
        self.t.set("average length", decimal(self.average_length))
        for j in range(len(self.words)):
            containing = 0
            for d in range(documents):
                if self.counts.get(d, j) > 0:
                    containing += 1
            self.counts.set(documents, j, containing)
            self.idf.append(inverse_document_frequency(documents, containing))
            self.counts.set_real(documents + 1, j, self.idf[j])

    def score(self, d: int) -> float:
        """The document's BM25 score: the sum of every query word's part."""
        length = self.counts.get(d, len(self.words))
        total = 0.0
        for j in range(len(self.words)):
            frequency = self.counts.get(d, j)
            part = term_score(self.idf[j], frequency, length, self.average_length, self.k1, self.b)
            self.scores.set_real(d, j, part)
            total += part
        self.scores.set_real(d, len(self.words), total)
        return total


def ranking(scores: list[float]) -> list[int]:
    """The documents from highest score to lowest. Equal scores keep their original order."""
    order: list[int] = []
    for d in range(len(scores)):
        place = len(order)
        while place > 0 and scores[d] > scores[order[place - 1]]:
            place -= 1
        order.insert(place, d)
    return order


def run(input: dict, t: Tracer) -> None:
    documents = input["documents"]
    words = distinct(split_words(input["query"]))
    t.legend("path", "Best match")
    t.set("query", input["query"])
    t.set("k1", decimal(float(input["k1"])))
    t.set("b", decimal(float(input["b"])))
    index = Bm25(t, documents, words, float(input["k1"]), float(input["b"]))
    for d in range(len(documents)):
        index.count_document(d)
    index.weigh_words()
    scores = [index.score(d) for d in range(len(documents))]
    order = ranking(scores)
    for rank in range(len(order)):
        index.scores.set(order[rank], len(words) + 1, rank + 1)
    if order:
        index.scores.mark(order[0], len(words), "path")
        index.scores.mark(order[0], len(words) + 1, "path")
        t.set("best", f"D{order[0] + 1}")
