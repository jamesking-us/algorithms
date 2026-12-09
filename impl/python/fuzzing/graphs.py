from algoviz import Prng
from algoviz.generate import random_graph

from . import generator


@generator("graphs/breadth-first-search")
def graph_and_source(prng: Prng) -> dict:
    graph = random_graph(prng)
    return {"graph": graph, "source": prng.next_int(len(graph["nodes"]))}


@generator("graphs/dijkstra")
def weighted_graph_and_source(prng: Prng) -> dict:
    graph = random_graph(prng, directed=prng.next_int(2) == 1, weighted=True)
    return {"graph": graph, "source": prng.next_int(len(graph["nodes"]))}
