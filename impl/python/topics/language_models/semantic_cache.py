"""Semantic cache: keep the answers to earlier questions, and answer a new question from the cache when
it is close enough in meaning to a stored one. Closeness is the cosine similarity of the two questions'
embedding vectors, compared with a threshold; an entry can also expire after a time to live. Here an
embedding is a plain count of the question's words, and the model is a lookup table: each scripted
request carries the answer a call would return at that moment. The cache logic is the real mechanism."""

from algoviz import TracedGrid, Tracer

NEVER = -1  # an entry with no time to live does not expire


def split_words(text: str) -> list[str]:
    """The words of a text, separated by spaces."""
    words: list[str] = []
    word = ""
    for ch in text:
        if ch == " ":
            if word != "":
                words.append(word)
            word = ""
        else:
            word += ch
    if word != "":
        words.append(word)
    return words


def embed(question: str, vocabulary: list[str]) -> list[int]:
    """A bag-of-words embedding: one dimension per word ever seen, holding how often the word occurs in
    the question. A stand-in for a model's embedding, which would also place different words with the
    same meaning close together."""
    vector = [0] * len(vocabulary)
    for word in split_words(question):
        if word not in vocabulary:
            vocabulary.append(word)
            vector.append(0)
        vector[vocabulary.index(word)] += 1
    return vector


def dot(a: list[int], b: list[int]) -> int:
    """The dot product. A vector made when fewer words were known is shorter: its missing entries are 0."""
    total = 0
    for k in range(min(len(a), len(b))):
        total += a[k] * b[k]
    return total


def similarity(a: list[int], b: list[int]) -> int:
    """The cosine of the angle between two count vectors as a whole percentage, rounded down: the
    largest p with (p / 100)^2 * |a|^2 * |b|^2 <= (a . b)^2. Whole numbers only, so no rounding
    differences."""
    product = dot(a, b)
    lengths = dot(a, a) * dot(b, b)
    if lengths == 0:
        return 0
    percent = 0
    while percent < 100 and (percent + 1) * (percent + 1) * lengths <= 10000 * product * product:
        percent += 1
    return percent


def closer(question: list[int], a: list[int], b: list[int]) -> bool:
    """Is the question at a smaller angle to vector a than to vector b? Compares the two squared cosines
    by cross-multiplying, so that nothing is rounded. The question's own length is on both sides. Both
    vectors share a word with the question, so neither is empty."""
    dot_a = dot(question, a)
    dot_b = dot(question, b)
    return dot_a * dot_a * dot(b, b) > dot_b * dot_b * dot(a, a)


class SemanticCache:
    """Stored questions with their vectors and answers. Entry k was stored by request k + 1 and has
    column k of the table."""

    def __init__(self, threshold: int, ttl: int, table: TracedGrid) -> None:
        self.threshold = threshold
        self.ttl = ttl
        self.table = table
        self.columns: list[int] = []  # the table column of each entry
        self.vectors: list[list[int]] = []
        self.answers: list[str] = []
        self.expires: list[int] = []

    def lookup(self, row: int, vector: list[int], now: int) -> int:
        """Compare the question with every live entry. Return the entry that is most similar, if its
        similarity reaches the threshold, else -1. Of two equally similar the older wins."""
        best = -1
        for k in range(len(self.vectors)):
            if self.expires[k] != NEVER and self.expires[k] <= now:
                self.table.set_text(row, self.columns[k], "old")
                self.table.mark(row, self.columns[k], "frontier")
                continue
            self.table.set(row, self.columns[k], similarity(vector, self.vectors[k]))
            if dot(vector, self.vectors[k]) == 0:
                continue  # no word in common: never a match, whatever the threshold
            if best < 0 or closer(vector, self.vectors[k], self.vectors[best]):
                best = k
        if best >= 0 and similarity(vector, self.vectors[best]) >= self.threshold:
            return best
        return -1

    def store(self, column: int, vector: list[int], answer: str, now: int) -> None:
        self.columns.append(column)
        self.vectors.append(vector)
        self.answers.append(answer)
        self.expires.append(now + self.ttl if self.ttl > 0 else NEVER)


def serve(requests: list[dict], threshold: int, ttl: int, table: TracedGrid, t: Tracer) -> tuple[int, int, int]:
    """Answer every request, from the cache where it allows. Return how many calls reached the model,
    how many were saved, and how many of the saved ones served a wrong answer."""
    cache = SemanticCache(threshold, ttl, table)
    vocabulary: list[str] = []
    served = len(requests)  # the column that says where each answer came from
    calls = 0
    saved = 0
    wrong = 0
    for i in range(len(requests)):
        question = requests[i]["question"]
        fresh = requests[i]["answer"]  # what the model stand-in says if it is called now
        now = requests[i]["at"]
        t.set("minute", now)
        vector = embed(question, vocabulary)
        hit = cache.lookup(i, vector, now)
        if hit < 0:
            calls += 1
            cache.store(i, vector, fresh, now)
            table.set_text(i, served, "call")
            table.mark(i, served, "active")
            t.set("model calls", calls)
            continue
        saved += 1
        column = cache.columns[hit]
        table.set_text(i, served, f"#{column + 1}")
        t.set("calls saved", saved)
        if cache.answers[hit] == fresh:
            table.mark(i, column, "done")
            table.mark(i, served, "done")
            if saved == 1:
                t.note(f"\"{question}\" is {similarity(vector, cache.vectors[hit])}% similar to stored question "
                       f"{column + 1}, at or above the threshold of {threshold}%: its answer is served and the "
                       f"model is not called")
        else:
            wrong += 1
            table.mark(i, column, "target")
            table.mark(i, served, "target")
            t.set("wrong answers served", wrong)
            t.note(f"\"{question}\" is served the answer stored for question {column + 1}, \"{cache.answers[hit]}\". "
                   f"A call would have said \"{fresh}\"")
    return calls, saved, wrong


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Model called, answer stored")
    t.legend("done", "Served from the cache")
    t.legend("target", "Wrong answer served from the cache")
    t.legend("frontier", "Expired entry")
    requests = input["requests"]
    threshold = input["threshold"]
    ttl = input["ttl"]
    count = len(requests)
    table = t.table("similarity", [f"{i + 1} {requests[i]['question']}" for i in range(count)],
                    [str(i + 1) for i in range(count)] + ["answer from"])
    t.note("Row i is request i. Column j holds its similarity, in percent, to the question stored by request j, "
           "if that request reached the model and its answer was stored")
    t.set("threshold (%)", threshold)
    if ttl > 0:
        t.set("time to live (minutes)", ttl)
    t.set("model calls", 0)
    t.set("calls saved", 0)
    t.set("wrong answers served", 0)
    calls, saved, wrong = serve(requests, threshold, ttl, table, t)
    if saved == 0:
        t.note(f"Nothing reaches {threshold}%: all {calls} requests go to the model and the cache saves nothing")
    else:
        t.note(f"{calls} of {count} requests reached the model and {saved} were answered from the cache, {wrong} of "
               f"them wrongly")
