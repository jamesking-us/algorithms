"""Agent memory: a store of short records, each with the time it was last used, an importance from 1 to
10 and a few keywords. A query scores every record on recency (which decays exponentially with the time
since the record was last used), importance and relevance, recalls the k best, and marks them as used
now. When the store is full, the record that scores lowest is evicted. Relevance is the share of the
query's keywords a record has: a stand-in for the similarity of two embeddings."""

from algoviz import TracedGrid, Tracer, fmath

LAST_USED, RECENCY, IMPORTANCE, RELEVANCE, TOTAL = 0, 1, 2, 3, 4  # the columns of the table


def recency(age: int, decay: int) -> int:
    """100 for a record used just now, falling by a factor of e every `decay` time units."""
    return int(100.0 * fmath.exp(-age / decay) + 0.5)


def keyword_overlap(query: list[str], keywords: list[str]) -> int:
    """A stand-in for embedding similarity: the percentage of the query's keywords the record has."""
    if not query:
        return 0
    shared = 0
    for word in query:
        if word in keywords:
            shared += 1
    return 100 * shared // len(query)


class MemoryStore:
    def __init__(self, table: TracedGrid, t: Tracer, weights: list[int], decay: int, capacity: int) -> None:
        self.table = table
        self.t = t
        self.weights = weights  # of recency, importance and relevance
        self.decay = decay
        self.capacity = capacity
        self.texts: list[str] = []
        self.last_used: list[int] = []
        self.importance: list[int] = []
        self.keywords: list[list[str]] = []
        self.live: list[bool] = []  # False once a record has been evicted
        self.count = 0  # live records
        self.recalled: list[int] = []  # the records the last query recalled

    def score(self, record: int, now: int, query: list[str]) -> int:
        """Fill in the three components of a record's score for this moment and query; return the total."""
        recent = recency(now - self.last_used[record], self.decay)
        relevant = keyword_overlap(query, self.keywords[record])
        total = self.weights[0] * recent + self.weights[1] * 10 * self.importance[record] + self.weights[2] * relevant
        self.table.set(record, RECENCY, recent)
        self.table.set(record, RELEVANCE, relevant)
        self.table.set(record, TOTAL, total)
        return total

    def store(self, now: int, text: str, importance: int, keywords: list[str]) -> int:
        """Add a record, first evicting the lowest-scoring one if the store is full. Return the number
        of the evicted record, or -1."""
        self.clear_marks()
        evicted = -1
        if self.count == self.capacity:
            lowest = 0
            for record in range(len(self.texts)):
                if not self.live[record]:
                    continue
                total = self.score(record, now, [])  # nothing is being asked: relevance counts for nothing
                if evicted < 0 or total < lowest:
                    evicted = record
                    lowest = total
            self.live[evicted] = False
            self.count -= 1
            for column in range(TOTAL + 1):
                self.table.mark(evicted, column, "rejected")
            self.t.note(f"The store is full: \"{self.texts[evicted]}\" has the lowest score ({lowest}) and is evicted")
        row = self.table.add_row(text)
        self.texts.append(text)
        self.last_used.append(now)
        self.importance.append(importance)
        self.keywords.append(keywords)
        self.live.append(True)
        self.count += 1
        self.table.set(row, LAST_USED, now)
        self.table.set(row, IMPORTANCE, 10 * importance)
        return evicted

    def recall(self, now: int, query: list[str], k: int) -> list[int]:
        """Score every record, return the k best (highest total first, the older record on a tie), and
        mark them as used now."""
        self.clear_marks()
        totals = [0] * len(self.texts)
        for record in range(len(self.texts)):
            if self.live[record]:
                totals[record] = self.score(record, now, query)
        chosen: list[int] = []
        while len(chosen) < k and len(chosen) < self.count:
            best = -1
            for record in range(len(self.texts)):
                if self.live[record] and record not in chosen and (best < 0 or totals[record] > totals[best]):
                    best = record
            chosen.append(best)
            self.table.mark(best, TOTAL, "done")
        for record in chosen:  # recalling a memory refreshes it
            self.last_used[record] = now
            self.table.set(record, LAST_USED, now)
        self.recalled = chosen
        return chosen

    def clear_marks(self) -> None:
        for record in self.recalled:
            if self.live[record]:
                self.table.mark(record, TOTAL, "idle")
        self.recalled = []


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Recalled")
    t.legend("rejected", "Evicted")
    table = t.table("memory", [], ["last used", "recency", "importance", "relevance", "total"])
    weights = input["weights"]
    store = MemoryStore(table, t, weights, input["decay"], input["capacity"])
    k = input["k"]
    t.set("weights", f"recency x{weights[0]}, importance x{weights[1]}, relevance x{weights[2]}")
    for event in input["events"]:
        now = event["time"]
        t.set("time", now)
        if event["kind"] == "store":
            store.store(now, event["text"], event["importance"], event["keywords"])
            continue
        t.set("query", " ".join(event["keywords"]))
        recalled = store.recall(now, event["keywords"], k)
        names = ", ".join(f"\"{store.texts[record]}\"" for record in recalled)
        t.note(f"Query \"{event['text']}\" at time {now} recalls: {names if recalled else 'nothing'}")
