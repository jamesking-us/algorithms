from algoviz import Prng

from . import generator


@generator("sorting/quicksort")
def values(prng: Prng) -> dict:
    return {"values": [prng.next_int(100) for _ in range(prng.next_int(24))]}
