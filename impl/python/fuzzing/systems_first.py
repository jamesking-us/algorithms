from algoviz import Prng

from . import generator


def random_jobs(prng: Prng, most: int) -> list[list[int]]:
    """One to `most` jobs with arrival times up to 10 and bursts of 1 to 8, so ties, idle gaps and preemptions all occur."""
    return [[prng.next_int(11), 1 + prng.next_int(8)] for _ in range(1 + prng.next_int(most))]


@generator("systems/cpu-scheduling")
def scheduling_jobs(prng: Prng) -> dict:
    return {"jobs": random_jobs(prng, 6)}


@generator("systems/round-robin-scheduling")
def round_robin_jobs(prng: Prng) -> dict:
    return {"quantum": 1 + prng.next_int(6), "jobs": random_jobs(prng, 5)}


@generator("systems/multilevel-feedback-queue")
def feedback_jobs(prng: Prng) -> dict:
    """Two to four levels and a mix of CPU-bound jobs and jobs that stop for I/O, with or without a boost."""
    quanta = []
    quantum = 1
    for _ in range(2 + prng.next_int(3)):
        quanta.append(quantum)
        quantum *= 2
    jobs = []
    for _ in range(1 + prng.next_int(4)):
        bursts = [1 + prng.next_int(6) for _ in range(1 + prng.next_int(4))]
        jobs.append({"arrival": prng.next_int(6), "bursts": bursts, "io": prng.next_int(4)})
    boost = 0 if prng.next_int(2) == 0 else 3 + prng.next_int(10)
    return {"quanta": quanta, "boost": boost, "jobs": jobs}


def reference_string(prng: Prng) -> list[int]:
    """One to 20 references to pages 0 to 7, with some locality: often a recent page again."""
    references: list[int] = []
    for _ in range(1 + prng.next_int(20)):
        if references and prng.next_int(3) == 0:
            references.append(references[len(references) - 1 - prng.next_int(min(3, len(references)))])
        else:
            references.append(prng.next_int(8))
    return references


@generator("systems/page-replacement", "systems/clock-page-replacement")
def page_references(prng: Prng) -> dict:
    return {"frames": 1 + prng.next_int(5), "references": reference_string(prng)}


@generator("systems/free-list-allocation")
def allocation_requests(prng: Prng) -> dict:
    """Requests of 1 to 10 units on a heap of 16 to 40, freeing live blocks often enough that holes form and merge."""
    live: list[str] = []
    requests: list[list] = []
    for k in range(prng.next_int(25)):
        if live and prng.next_int(5) < 2:
            name = live.pop(prng.next_int(len(live)))
            requests.append(["free", name])
        else:
            name = f"R{k}"
            live.append(name)
            requests.append(["malloc", name, 1 + prng.next_int(10)])
    fit = ["first", "best", "worst"][prng.next_int(3)]
    return {"size": 16 + prng.next_int(25), "fit": fit, "requests": requests}
