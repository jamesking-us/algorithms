"""Reservoir sampling: keep a fair random sample of k items from a stream whose length is not known in advance."""

from algoviz import Prng, TracedArray, Tracer


def reservoir_sample(stream: TracedArray, k: int, prng: Prng, t: Tracer) -> list[int]:
    """Return k items of the stream, read once from front to back, every item equally likely to be among them."""
    reservoir = t.array("reservoir", [0] * k)
    kept_from = [-1] * k  # where in the stream each kept item came from, to colour the picture
    for i in range(stream.size()):
        stream.pointer("item", i)
        item = stream.get(i)
        if i < k:
            slot = i  # the first k items fill the reservoir
        else:
            slot = prng.next_int(i + 1)  # one of i + 1 positions: k of them are in the reservoir
            t.set("random position", slot)
        if slot < k:
            if kept_from[slot] >= 0:
                stream.mark(kept_from[slot], "rejected")  # the item that was there leaves the sample
            reservoir.set(slot, item)
            kept_from[slot] = i
            stream.mark(i, "path")
        else:
            stream.mark(i, "rejected")
    stream.pointer("item", -1)
    return reservoir.to_list()[: min(k, stream.size())]


def run(input: dict, t: Tracer) -> None:
    reservoir_sample(t.array("stream", input["stream"]), input["k"], Prng(input["seed"]), t)
