"""A bigram language model: count which token follows which, turn the counts into probabilities, and write text one token at a time."""

from algoviz import Prng, TracedGrid, Tracer

END = "END"  # the token that closes every sentence of the corpus, and stops generation when it is chosen


def split_tokens(text: str) -> list[str]:
    """The tokens of a text. Here a token is a word: a stretch between spaces."""
    return [token for token in text.split(" ") if token != ""]


def count_bigrams(sentence: list[str], vocabulary: list[str], counts: TracedGrid) -> None:
    """Add one to counts[a][b] for every token b that directly follows a token a. The sentence ends with END."""
    tokens = sentence + [END]
    for i in range(len(tokens) - 1):
        row = vocabulary.index(tokens[i])
        col = vocabulary.index(tokens[i + 1])
        counts.set(row, col, counts.value(row, col) + 1)


def normalise(counts: TracedGrid, probabilities: TracedGrid) -> None:
    """Divide every count by the total of its row: row a becomes the chance of each token coming after a."""
    for row in range(counts.rows()):
        total = 0
        for col in range(counts.cols()):
            total += counts.value(row, col)
        for col in range(counts.cols()):
            if counts.value(row, col) > 0:
                probabilities.set_real(row, col, counts.value(row, col) / total)


def most_likely(probabilities: TracedGrid, row: int) -> int:
    """Greedy choice: the token with the largest probability in the row; the earliest of several equal."""
    best = -1
    best_p = 0.0
    for col in range(probabilities.cols()):
        if probabilities.real_value(row, col) == 0.0:
            continue  # never seen after this token
        p = probabilities.get_real(row, col)
        if p > best_p:
            best = col
            best_p = p
    return best


def sample(probabilities: TracedGrid, row: int, draw: float) -> int:
    """Sampled choice: walk along the row adding up probabilities, and stop where the total passes `draw`."""
    chosen = -1
    cumulative = 0.0
    for col in range(probabilities.cols()):
        if probabilities.real_value(row, col) == 0.0:
            continue
        cumulative += probabilities.get_real(row, col)
        chosen = col
        if draw < cumulative:
            break
    return chosen


def generate(
    prompt: list[str], vocabulary: list[str], probabilities: TracedGrid, output: TracedGrid,
    max_tokens: int, greedy: bool, prng: Prng, t: Tracer,
) -> list[str]:
    """Extend the prompt one token at a time until END is chosen or `max_tokens` tokens have been written.

    Each choice looks at one row of the table, the row of the last token: that token is the whole
    context window of a bigram model.
    """
    text = list(prompt)
    for i in range(len(text)):
        output.set_text(0, i, text[i])
        output.mark(0, i, "visited")
    for made in range(max_tokens):
        last = len(text) - 1
        if text[last] not in vocabulary[: probabilities.rows()]:
            output.mark(0, last, "rejected")
            t.note(f"The corpus never used {text[last]}: the model has no counts to go on and stops")
            return text
        row = vocabulary.index(text[last])
        output.mark(0, last, "active")
        if greedy:
            col = most_likely(probabilities, row)
        else:
            draw = prng.next_double()
            t.set("draw", draw)
            col = sample(probabilities, row, draw)
        probabilities.mark(row, col, "path")
        output.mark(0, last, "visited" if last < len(prompt) else "idle")
        text.append(vocabulary[col])
        output.set_text(0, last + 1, vocabulary[col])
        t.set("tokens written", made + 1)
        if vocabulary[col] == END:
            output.mark(0, last + 1, "done")
            return text
    t.note(f"The limit of {max_tokens} output tokens is reached: the text is cut off without an end token")
    return text


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Prompt")
    t.legend("active", "Context: the last token")
    t.legend("path", "Chosen")
    t.legend("done", "End token")
    t.legend("rejected", "Unknown token")
    sentences = [split_tokens(sentence) for sentence in input["corpus"]]
    vocabulary: list[str] = []  # every token of the corpus in the order first met, then END
    for sentence in sentences:
        for token in sentence:
            if token not in vocabulary:
                vocabulary.append(token)
    words = len(vocabulary)
    vocabulary.append(END)
    prompt = split_tokens(input["prompt"])
    max_tokens = input["max_tokens"]

    counts = t.table("counts", vocabulary[:words], vocabulary)
    for s in range(len(sentences)):
        t.note(f"Sentence {s + 1}: {' '.join(sentences[s])}")
        count_bigrams(sentences[s], vocabulary, counts)
    probabilities = t.table("probabilities", vocabulary[:words], vocabulary)
    normalise(counts, probabilities)

    output = t.table("output", ["token"], [str(i + 1) for i in range(len(prompt) + max_tokens)])
    t.set("max output tokens", max_tokens)
    generate(prompt, vocabulary, probabilities, output, max_tokens, input["mode"] == "greedy", Prng(input["seed"]), t)
