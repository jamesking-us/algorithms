"""The key-value cache: a model writes one token at a time, and every new token attends to all the
tokens before it through their keys and values. Without a cache each step computes the keys and
values of the whole prefix again; with it, each step computes one new row and reuses the rest.
A request that shares only the start of an earlier one keeps the rows up to the first difference.

The "model" is one attention head with hand-set weights and a made-up vocabulary: the mechanism of
the cache is real, the text it writes means nothing."""

from algoviz import TracedGrid, TracedPlot, Tracer, fmath

TOKEN, K1, K2, V1, V2 = 0, 1, 2, 3, 4  # the columns of both tables; the colour of a row's token cell is the row's state
COLUMNS = ["token", "k1", "k2", "v1", "v2"]


def times(matrix: list[list[int]], vector: list[int]) -> list[int]:
    """A matrix times a vector."""
    return [sum(row[c] * vector[c] for c in range(len(vector))) for row in matrix]


class Model:
    """One attention head. A position's input is the sum of the embeddings up to it: a stand-in for
    the layers below, in which every position has already taken in the tokens before it."""

    def __init__(self, spec: dict) -> None:
        self.tokens: list[str] = spec["vocabulary"]
        self.embedding: list[list[int]] = spec["embedding"]  # one vector per token
        self.query: list[list[int]] = spec["query"]
        self.key: list[list[int]] = spec["key"]
        self.value: list[list[int]] = spec["value"]
        self.unembedding: list[list[int]] = spec["unembedding"]  # one vector per token

    def state(self, before: list[int] | None, token: str) -> list[int]:
        """The input vector of a position: the one before it plus this token's embedding."""
        e = self.embedding[self.tokens.index(token)]
        return list(e) if before is None else [before[c] + e[c] for c in range(len(e))]

    def next_token(self, state: list[int], keys: list[list[int]], values: list[list[int]]) -> str:
        """Attend from the last position over every key, mix the values and pick the best-scoring token."""
        q = times(self.query, state)
        scores = [q[0] * k[0] + q[1] * k[1] for k in keys]
        largest = scores[0]
        for score in scores:
            largest = max(largest, score)
        weights = [fmath.exp(float(score - largest)) for score in scores]
        total = 0.0
        for w in weights:
            total += w
        mixed = [0.0, 0.0]
        for j in range(len(values)):
            mixed[0] += weights[j] / total * values[j][0]
            mixed[1] += weights[j] / total * values[j][1]
        best = 0
        best_score = 0.0
        for i in range(len(self.tokens)):
            score = self.unembedding[i][0] * mixed[0] + self.unembedding[i][1] * mixed[1]
            if i == 0 or score > best_score:
                best, best_score = i, score
        return self.tokens[best]


class Meter:
    """Counts the key-value rows one way of generating computes: per step on the chart, and in all."""

    def __init__(self, name: str, chart: TracedPlot, t: Tracer) -> None:
        self.name = name
        self.chart = chart
        self.t = t
        self.per_step: list[int] = []
        self.total = 0

    def step(self, rows: int) -> None:
        self.per_step.append(rows)
        self.total += rows
        self.chart.add(self.name, len(self.per_step), rows)
        self.t.set("rows computed " + self.name, self.total)


def write(table: TracedGrid, row: int, key: list[int], value: list[int]) -> None:
    """Show a freshly computed key and value."""
    table.set(row, K1, key[0])
    table.set(row, K2, key[1])
    table.set(row, V1, value[0])
    table.set(row, V2, value[1])


def generate_uncached(model: Model, prompt: list[str], count: int, table: TracedGrid | None, meter: Meter) -> list[str]:
    """Write `count` tokens after the prompt, running the model over the whole text again at every step."""
    text = list(prompt)
    marked = 0  # rows already coloured as computed: here every row is computed again at every step
    if table is not None:
        for token in text:
            table.set_text(table.add_row(str(table.rows() + 1)), TOKEN, token)
    for _ in range(count):
        state = None
        keys: list[list[int]] = []
        values: list[list[int]] = []
        for j in range(len(text)):
            state = model.state(state, text[j])
            keys.append(times(model.key, state))
            values.append(times(model.value, state))
            if table is not None:
                write(table, j, keys[j], values[j])
                if j >= marked:
                    table.mark(j, TOKEN, "frontier")
                    marked = j + 1
        meter.step(len(text))
        token = model.next_token(state, keys, values)
        text.append(token)
        if table is not None:
            table.set_text(table.add_row(str(table.rows() + 1)), TOKEN, token)
    return text


class KVCache:
    """The keys and values of the text so far, one row per token, kept between steps and between requests."""

    def __init__(self, table: TracedGrid) -> None:
        self.table = table
        self.text: list[str] = []  # the tokens the rows belong to
        self.states: list[list[int]] = []  # each position's input vector: what the layers below would cache
        self.keys: list[list[int]] = []
        self.values: list[list[int]] = []
        self.fresh: list[int] = []  # the rows computed in the latest step
        self.filled = 0  # how many rows of the table show a key and a value

    def settle(self) -> None:
        """The rows computed in the latest step are from now on rows that are reused."""
        for row in self.fresh:
            self.table.mark(row, TOKEN, "done")
        self.fresh = []

    def keep_prefix(self, prompt: list[str]) -> int:
        """Keep the rows of the longest prefix shared with the new prompt and throw the rest away: every
        later row was computed from a token that is no longer there. Returns the number of rows kept."""
        kept = 0
        while kept < len(prompt) and kept < len(self.text) and prompt[kept] == self.text[kept]:
            kept += 1
        self.settle()
        for row in range(kept, self.table.rows()):
            computed = row < self.filled
            if computed or row >= len(prompt):  # a row with nothing computed that the prompt overwrites needs no mark
                self.table.mark(row, TOKEN, "rejected")
            if computed:
                for c in (K1, K2, V1, V2):
                    self.table.clear(row, c)
        self.filled = min(self.filled, kept)
        del self.text[kept:], self.states[kept:], self.keys[kept:], self.values[kept:]
        return kept

    def show(self, row: int, token: str) -> None:
        """Put a token in the table, in a new row or in a row that was thrown away. Its key and value are not computed yet."""
        if row == self.table.rows():
            self.table.add_row(str(row + 1))
        else:
            self.table.mark(row, TOKEN, "idle")
        self.table.set_text(row, TOKEN, token)

    def append(self, model: Model, token: str) -> None:
        """Compute the key and value of one more token. Nothing already stored is touched."""
        row = len(self.text)
        state = model.state(self.states[row - 1] if row > 0 else None, token)
        self.text.append(token)
        self.states.append(state)
        self.keys.append(times(model.key, state))
        self.values.append(times(model.value, state))
        write(self.table, row, self.keys[row], self.values[row])
        self.filled = row + 1
        self.table.mark(row, TOKEN, "frontier")
        self.fresh.append(row)


def generate_cached(model: Model, prompt: list[str], count: int, cache: KVCache, meter: Meter) -> list[str]:
    """Write `count` tokens after the prompt, computing only the rows the cache does not hold."""
    kept = cache.keep_prefix(prompt)
    text = list(prompt)
    for row in range(kept, len(text)):
        cache.show(row, text[row])
    for _ in range(count):
        cache.settle()
        computed = 0
        while len(cache.text) < len(text):
            cache.append(model, text[len(cache.text)])
            computed += 1
        meter.step(computed)
        token = model.next_token(cache.states[-1], cache.keys, cache.values)
        text.append(token)
        cache.show(len(text) - 1, token)
    return text


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Computed in this step")
    t.legend("done", "Reused from the cache")
    t.legend("rejected", "Thrown away")
    model = Model(input["model"])
    chart = t.plot("work per step", ["without cache", "with cache"], "step", "rows computed")
    recomputed = t.table("recomputed", [], COLUMNS) if input["show_uncached"] else None
    cache = KVCache(t.table("cache", [], COLUMNS))
    plain = Meter("without cache", chart, t)
    cached = Meter("with cache", chart, t)
    requests = input["requests"]
    for r in range(len(requests)):
        prompt = requests[r]["prompt"].split()
        count = requests[r]["generate"]
        if len(requests) > 1:
            t.set("request", r + 1)
        # Only the first request's uncached run is drawn; later ones are run just to count their work.
        plain_before = plain.total
        cached_before = cached.total
        expected = generate_uncached(model, prompt, count, recomputed if r == 0 else None, plain)
        text = generate_cached(model, prompt, count, cache, cached)
        same = "the same text" if text == expected else "a different text"
        t.note(f"Request {r + 1}: \"{' '.join(text[len(prompt):])}\" after \"{' '.join(prompt)}\". "
               f"With the cache: {same}, {cached.total - cached_before} rows computed instead of "
               f"{plain.total - plain_before}")
