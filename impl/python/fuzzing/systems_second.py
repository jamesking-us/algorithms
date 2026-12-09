from algoviz import Prng

from . import generator


@generator("systems/arc-cache")
def arc_references(prng: Prng) -> dict:
    """One to 24 references to pages 0 to 9 in a cache of 1 to 5, mixing repeats of recent pages
    with new ones, so every list and both ghost lists come into play."""
    references: list[int] = []
    for _ in range(1 + prng.next_int(24)):
        if references and prng.next_int(2) == 0:
            references.append(references[len(references) - 1 - prng.next_int(min(6, len(references)))])
        else:
            references.append(prng.next_int(10))
    return {"capacity": 1 + prng.next_int(5), "references": references}


@generator("systems/bankers-algorithm")
def banker_state(prng: Prng) -> dict:
    """One to five processes and one to three resources, with claims up to 6 of each, holdings within
    the claims, and requests that are sometimes too large for the claim or for what is available."""
    n = 1 + prng.next_int(5)
    m = 1 + prng.next_int(3)
    maximum = [[prng.next_int(7) for _ in range(m)] for _ in range(n)]
    allocation = [[prng.next_int(most + 1) for most in row] for row in maximum]
    available = [prng.next_int(5) for _ in range(m)]
    requests = []
    for _ in range(1 + prng.next_int(3)):
        process = prng.next_int(n)
        amounts = [prng.next_int(maximum[process][r] - allocation[process][r] + 2) for r in range(m)]
        requests.append([process, amounts])
    processes = [f"P{i}" for i in range(n)]
    resources = [chr(ord("A") + r) for r in range(m)]
    return {
        "available": available,
        "allocation": {"values": allocation, "row_labels": processes, "col_labels": resources},
        "max": {"values": maximum, "row_labels": processes, "col_labels": resources},
        "requests": requests,
    }


@generator("systems/deadlock-detection")
def resource_graph(prng: Prng) -> dict:
    """One to six processes and one to six single-instance resources. Each resource is held by one
    process or by none, and each process requests up to two resources it does not hold."""
    p = 1 + prng.next_int(6)
    r = 1 + prng.next_int(6)
    nodes = [{"label": f"P{k + 1}", "x": round((k + 1) / (p + 1), 3), "y": 0.2} for k in range(p)]
    nodes += [{"label": f"R{k + 1}", "x": round((k + 1) / (r + 1), 3), "y": 0.8} for k in range(r)]
    holder = [prng.next_int(p + 1) - 1 for _ in range(r)]  # -1: free
    edges = []
    for k in range(r):
        if holder[k] >= 0:
            edges.append([p + k, holder[k]])
    for process in range(p):
        for _ in range(prng.next_int(3)):
            k = prng.next_int(r)
            if holder[k] != process and [process, p + k] not in edges:
                edges.append([process, p + k])
    return {"processes": p, "graph": {"directed": True, "nodes": nodes, "edges": edges}}


@generator("systems/bakery-algorithm")
def bakery_run(prng: Prng) -> dict:
    """Two to four threads entering one to three times, under a random schedule; now and then
    without the choosing flag."""
    return {
        "threads": 2 + prng.next_int(3),
        "rounds": 1 + prng.next_int(3),
        "seed": prng.next_int(1000000),
        "choosing": prng.next_int(5) != 0,
    }


@generator("systems/buddy-allocator")
def buddy_requests(prng: Prng) -> dict:
    """Requests of 1 to 20 units on a heap of 8 to 64, freeing live blocks often enough that buddies merge."""
    live: list[str] = []
    requests: list[list] = []
    for k in range(prng.next_int(16)):
        if live and prng.next_int(5) < 2:
            requests.append(["free", live.pop(prng.next_int(len(live)))])
        else:
            name = f"R{k}"
            live.append(name)
            requests.append(["malloc", name, 1 + prng.next_int(20)])
    return {"size": 1 << (3 + prng.next_int(4)), "requests": requests}


@generator("systems/elevator-disk-scheduling")
def disk_queue(prng: Prng) -> dict:
    """One to ten requests on a disk of 20 to 200 cylinders, the head anywhere, moving either way."""
    cylinders = 20 + prng.next_int(181)
    requests = [prng.next_int(cylinders) for _ in range(1 + prng.next_int(10))]
    return {
        "cylinders": cylinders,
        "head": prng.next_int(cylinders),
        "direction": "up" if prng.next_int(2) == 0 else "down",
        "requests": requests,
    }


@generator("systems/token-bucket")
def token_traffic(prng: Prng) -> dict:
    """A bucket of 1 to 8 tokens refilled by 0 to 3 a tick, and 1 to 24 ticks of 0 to 5 requests,
    with quiet stretches and bursts."""
    requests = []
    for _ in range(1 + prng.next_int(24)):
        requests.append(0 if prng.next_int(3) == 0 else prng.next_int(6))
    return {"capacity": 1 + prng.next_int(8), "rate": prng.next_int(4), "requests": requests}
