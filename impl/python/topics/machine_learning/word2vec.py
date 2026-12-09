"""Word embeddings by skip-gram with negative sampling: words that appear in the same contexts end up near each other.

Every word has two short vectors: an embedding v, drawn on the plane, used when the word is in the centre,
and a context vector u, used when it is a neighbour. For each word in the corpus and each neighbour within
the window, training raises sigmoid(u_neighbour . v_word) towards 1, and for a few words drawn at random from
the corpus (negative samples) lowers sigmoid(u_sample . v_word) towards 0. Two words that keep the same
company are pulled towards the same context vectors, so their embeddings move together.
"""

from algoviz import Prng, TracedPlane, TracedPlot, Tracer, fmath


class Embeddings:
    """An embedding and a context vector, each two numbers, for every word of the vocabulary."""

    def __init__(self, words: int, prng: Prng) -> None:
        # Small random starting vectors: identical vectors would get identical updates for ever.
        self.vectors = []
        self.contexts = []
        for _ in range(words):
            x = prng.next_double() - 0.5
            y = prng.next_double() - 0.5
            self.vectors.append([x, y])
        for _ in range(words):
            x = prng.next_double() - 0.5
            y = prng.next_double() - 0.5
            self.contexts.append([x, y])

    def score(self, word: int, context: int) -> float:
        """sigmoid(u_context . v_word): the model's belief that `context` appears near `word`."""
        v = self.vectors[word]
        u = self.contexts[context]
        return fmath.sigmoid(u[0] * v[0] + u[1] * v[1])

    def update(self, word: int, context: int, label: float, rate: float, step: list[float]) -> float:
        """One logistic-regression step on the pair: label 1 for a true neighbour, 0 for a negative sample.

        Moves the context vector now and adds the embedding's share to `step`. Returns the pair's loss.
        """
        p = self.score(word, context)
        error = p - label  # the slope of the cross-entropy with respect to u . v
        v = self.vectors[word]
        u = self.contexts[context]
        step[0] -= rate * error * u[0]
        step[1] -= rate * error * u[1]
        u[0] -= rate * error * v[0]
        u[1] -= rate * error * v[1]
        if label == 1.0:
            return -fmath.log(max(p, 1e-12))
        return -fmath.log(max(1.0 - p, 1e-12))


def pairs(sentences: list[list[int]], window: int) -> list[tuple[int, int]]:
    """Every (centre, neighbour) pair within `window` places of each other in the same sentence, in reading order."""
    result = []
    for sentence in sentences:
        for i in range(len(sentence)):
            for j in range(i - window, i + window + 1):
                if j != i and 0 <= j < len(sentence):
                    result.append((sentence[i], sentence[j]))
    return result


def epoch(model: Embeddings, training: list[tuple[int, int]], corpus: list[int], negatives: int, rate: float,
          plane: TracedPlane, points: list[int], prng: Prng) -> float:
    """One pass over every pair. Returns the average loss per pair."""
    total = 0.0
    for word, context in training:
        plane.pair(points[word], points[context])
        step = [0.0, 0.0]
        total += model.update(word, context, 1.0, rate, step)
        for _ in range(negatives):
            # A negative sample is a word drawn from the corpus, so frequent words are drawn more often.
            sample = corpus[prng.next_int(len(corpus))]
            if sample != context:
                total += model.update(word, sample, 0.0, rate, step)
        v = model.vectors[word]
        v[0] += step[0]
        v[1] += step[1]
        plane.move(points[word], v[0], v[1])
    return total / len(training)


def run(input: dict, t: Tracer) -> None:
    vocabulary = []
    sentences = []
    for text in input["sentences"]:
        sentence = []
        for token in text.split(" "):
            if token not in vocabulary:
                vocabulary.append(token)
            sentence.append(vocabulary.index(token))
        sentences.append(sentence)
    corpus = [word for sentence in sentences for word in sentence]
    training = pairs(sentences, input["window"])
    prng = Prng(input["seed"])
    model = Embeddings(len(vocabulary), prng)

    plane = t.plane("embeddings", input["plane"])
    points = []
    for w in range(len(vocabulary)):
        point = plane.add(model.vectors[w][0], model.vectors[w][1], vocabulary[w])
        plane.group(point, input["groups"][w])
        points.append(point)
    chart = t.plot("loss", ["loss"], "epoch", "loss per pair")
    t.set("pairs", len(training))
    negatives = input["negatives"]
    rate = input["rate"]
    epochs = input["epochs"]
    every = input["every"]
    for e in range(1, epochs + 1):
        loss = epoch(model, training, corpus, negatives, rate, plane, points, prng)
        if e == 1:
            t.note("Later epochs repeat exactly these steps. From here on the words are redrawn every few epochs")
            t.pause()  # training goes on, but its steps are no longer recorded
        if e % every == 0 or e == epochs:
            t.resume()
            t.set("epoch", e)
            for w in range(len(vocabulary)):
                plane.move(points[w], model.vectors[w][0], model.vectors[w][1])
            chart.add("loss", e, loss)
            t.pause()
    t.resume()
