"""MapReduce, counting words. Each map task reads one split of the input and emits a pair (word, 1)
for every word; a combiner, if used, adds up the pairs of one task before they leave it. A partition
function, hash(word) mod R, sends every pair for a word to the same one of R reducers. Each reducer
sorts the pairs it received by word, so equal words sit together, and adds up each word's counts. The
job ends when the slowest reducer does. Near the end of the map phase the master starts a backup copy
of a task that is still running, and takes whichever copy finishes first."""

from algoviz import TracedBuckets, TracedGrid, TracedText, Tracer

INPUT, PER_ITEM, START, FINISH = 0, 1, 2, 3  # the columns of the tasks table


def fnv1a(text: str) -> int:
    """The 32-bit FNV-1a hash of an ASCII string."""
    h = 2166136261
    for ch in text:
        h ^= ord(ch)
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def partition(word: str, reducers: int) -> int:
    return fnv1a(word) % reducers


class Job:
    def __init__(self, documents: list[str], reducers: int, t: Tracer) -> None:
        self.t = t
        self.documents = documents
        self.maps = len(documents)
        self.split = t.text("split", "")
        self.shuffle = t.buckets("shuffle", reducers, [f"reducer {r}" for r in range(reducers)])
        self.received: list[list[tuple[str, int]]] = [[] for _ in range(reducers)]  # each bucket's pairs
        row_labels = [f"M{m + 1}" for m in range(self.maps)] + [f"R{r}" for r in range(reducers)]
        self.tasks = t.table("tasks", row_labels, ["input", "per item", "start", "finish"])
        self.counts = t.table("counts", [], ["reducer", "count"])
        self.output: list[tuple[str, int]] = []

    def emit(self, m: int, word: str, count: int) -> None:
        """Send a pair to the reducer its word belongs to. Its entry is keyed by the map task."""
        r = partition(word, self.shuffle.count())
        self.shuffle.put(r, m + 1, count, label=word)
        self.received[r].append((word, count))

    def map_task(self, m: int, combiner: bool) -> int:
        """Read one split and emit its pairs. Return how many pairs left the task."""
        document = self.documents[m]
        self.split.clear()
        self.split.append(document)
        words = document.split(" ")
        local_words: list[str] = []  # with a combiner: each word once, in order of first appearance
        local_counts: list[int] = []
        start = 0
        for word in words:
            self.split.range("word", start, start + len(word) - 1)
            start += len(word) + 1
            if not combiner:
                self.emit(m, word, 1)
            elif word in local_words:
                local_counts[local_words.index(word)] += 1
            else:
                local_words.append(word)
                local_counts.append(1)
        self.split.range("word", 1, 0)
        if not combiner:
            return len(words)
        for k in range(len(local_words)):
            self.emit(m, local_words[k], local_counts[k])
        return len(local_words)

    def schedule_maps(self, words: list[int], speeds: list[int], backup: bool) -> int:
        """Each map task runs on its own worker for words[m] * speeds[m] ticks. With backup tasks, once
        only one task is still running, the worker that finished first runs a second copy of it. Return
        the time the map phase ends."""
        finish = [words[m] * speeds[m] for m in range(self.maps)]
        for m in range(self.maps):
            self.tasks.set(m, FINISH, finish[m])
        end = max(finish)
        if not backup or self.maps < 2:
            return end
        last = finish.index(end)  # the task still running when every other has finished
        launch = max(finish[m] for m in range(self.maps) if m != last)
        idle = min(range(self.maps), key=lambda m: (finish[m], m))  # the worker that has been idle longest
        copy = launch + words[last] * speeds[idle]
        row = self.tasks.add_row(f"backup of M{last + 1}")
        self.tasks.set(row, INPUT, words[last])
        self.tasks.set(row, PER_ITEM, speeds[idle])
        self.tasks.set(row, START, launch)
        self.tasks.set(row, FINISH, copy)
        if copy < end:
            self.tasks.mark(last, FINISH, "rejected")
            self.tasks.mark(row, FINISH, "done")
            self.t.note(f"At tick {launch} only M{last + 1} is still running: a backup copy on the worker that ran "
                        f"M{idle + 1} finishes at {copy}, before the original would at {end}, so the original is killed")
            return copy
        self.tasks.mark(row, FINISH, "rejected")
        self.t.note(f"The backup copy of M{last + 1} would finish at {copy}, no sooner than the original: it is "
                    "wasted work")
        return end

    def reduce(self, r: int, start: int) -> int:
        """Sort reducer r's pairs by word and add up each word's counts, one tick per pair. Return when
        the reducer finishes."""
        pairs = self.received[r]
        row = self.maps + r
        self.shuffle.probe(r)
        self.tasks.set(row, START, start)
        self.tasks.set(row, FINISH, start + len(pairs))
        order = list(range(len(pairs)))
        for i in range(1, len(order)):  # insertion sort by word: stable, so equal words keep their order
            j = i
            while j > 0 and pairs[order[j - 1]][0] > pairs[order[j]][0]:
                order[j - 1], order[j] = order[j], order[j - 1]
                j -= 1
        k = 0
        while k < len(order):
            word = pairs[order[k]][0]
            total = 0
            while k < len(order) and pairs[order[k]][0] == word:
                self.shuffle.key(r, order[k])
                total += pairs[order[k]][1]
                k += 1
            out = self.counts.add_row(word)
            self.counts.set(out, 0, r)
            self.counts.set(out, 1, total)
            self.output.append((word, total))
        self.shuffle.mark(r, "done")
        return start + len(pairs)


def mapreduce(documents: list[str], reducers: int, combiner: bool, speeds: list[int], backup: bool,
              t: Tracer) -> list[tuple[str, int]]:
    """Count the words of the documents. Return (word, count) for every word, reducer by reducer, each
    reducer's words in sorted order."""
    job = Job(documents, reducers, t)
    words = [len(document.split(" ")) for document in documents]
    shuffled = 0
    for m in range(job.maps):
        t.set("task", f"M{m + 1}")
        job.tasks.set(m, INPUT, words[m])
        job.tasks.set(m, PER_ITEM, speeds[m])
        job.tasks.set(m, START, 0)
        shuffled += job.map_task(m, combiner)
        t.set("pairs shuffled", shuffled)
    t.set("task", None)
    if combiner:
        t.note(f"With the combiner {shuffled} pairs cross the network; without it there would be {sum(words)}")
    map_end = job.schedule_maps(words, speeds, backup)
    t.set("map phase ends", map_end)
    heaviest = 0
    for r in range(reducers):
        job.tasks.set(job.maps + r, INPUT, len(job.received[r]))
        job.tasks.set(job.maps + r, PER_ITEM, 1)
        if len(job.received[r]) > len(job.received[heaviest]):
            heaviest = r
    if 2 * len(job.received[heaviest]) * reducers > 3 * shuffled:  # more than half as much again as its fair share
        t.note(f"Reducer {heaviest} receives {len(job.received[heaviest])} of the {shuffled} pairs: "
               "the job must wait for it")
    job_end = map_end
    for r in range(reducers):
        job_end = max(job_end, job.reduce(r, map_end))
    t.set("job ends", job_end)
    return job.output


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Reduced")
    t.legend("rejected", "Killed")
    mapreduce(input["documents"], input["reducers"], input["combiner"], input["speeds"], input["backup"], t)
