"""Lamport's bakery algorithm: mutual exclusion for n threads from plain reads and writes. A thread
takes a number one larger than any it can see, then waits until every thread with a smaller
(number, thread) pair is done. The `choosing` flag makes a thread wait for anyone still picking
a number. A seeded scheduler interleaves the threads one atomic step at a time."""

from algoviz import Prng, TracedGrid, Tracer

CHOOSING, NUMBER = 0, 1  # columns of the shared table
# Where each thread is in its loop.
OUTSIDE, READING, TAKING, CHOSEN, WAIT_CHOOSING, WAIT_NUMBER, INSIDE, DONE = range(8)
MAX_STEPS = 400  # the scheduler stops here even if some thread has not finished


def after(i: int, j: int) -> int:
    """The next thread from j on that is not thread i itself."""
    return j + 1 if j == i else j


def goes_first(other: int, j: int, mine: int, i: int) -> bool:
    """Does thread j, holding `other`, go before thread i, holding `mine`? Lower numbers go
    first, and equal numbers are ordered by thread."""
    return other != 0 and (other < mine or (other == mine and j < i))


def simulate(n: int, rounds: int, seed: int, use_choosing: bool, t: Tracer) -> int:
    """Run n threads that each enter the critical section `rounds` times. Return the most threads
    that were ever inside it at once."""
    names = [f"T{i}" for i in range(n)]
    shared = t.table("shared", names, ["choosing", "number"])
    chart = t.plot("critical section", ["threads inside"], "step", "threads")
    for i in range(n):
        shared.set(i, CHOOSING, 0)
        shared.set(i, NUMBER, 0)
    prng = Prng(seed)
    at = [OUTSIDE] * n
    j = [0] * n  # the thread each one is reading or waiting for
    largest = [0] * n  # the largest number each has seen while choosing
    entered = [0] * n
    inside = 0
    most = 0
    running = -1
    chart.add("threads inside", 0, 0)
    for step in range(1, MAX_STEPS + 1):
        ready = [i for i in range(n) if at[i] != DONE]
        if not ready:
            break
        i = ready[prng.next_int(len(ready))]
        if i != running:
            running = i
            t.set("running", names[i])

        if at[i] == OUTSIDE:  # the doorway: announce, then look at every number
            mark_row(shared, i, "active")
            if use_choosing:
                shared.set(i, CHOOSING, 1)
            largest[i] = 0
            j[i] = after(i, 0)
            at[i] = READING
        elif at[i] == READING:
            seen = shared.get(j[i], NUMBER)
            largest[i] = max(largest[i], seen)
            j[i] = after(i, j[i] + 1)
            if j[i] == n:
                at[i] = TAKING
        elif at[i] == TAKING:
            number = largest[i] + 1
            shared.set(i, NUMBER, number)
            for k in range(n):
                if k != i and shared.value(k, NUMBER) == number:
                    t.note(f"{names[i]} takes number {number}, the same as {names[k]}: a tie goes to the lower thread")
            at[i] = CHOSEN
        elif at[i] == CHOSEN:  # leave the doorway and start waiting for the others in turn
            if use_choosing:
                shared.set(i, CHOOSING, 0)
            mark_row(shared, i, "frontier")
            j[i] = after(i, 0)
            at[i] = WAIT_CHOOSING if use_choosing else WAIT_NUMBER
        elif at[i] == WAIT_CHOOSING:
            if shared.get(j[i], CHOOSING) == 0:  # otherwise spin: j is still choosing
                at[i] = WAIT_NUMBER
        elif at[i] == WAIT_NUMBER:
            other = shared.get(j[i], NUMBER)
            if not goes_first(other, j[i], shared.value(i, NUMBER), i):  # otherwise spin: j goes first
                j[i] = after(i, j[i] + 1)
                at[i] = WAIT_CHOOSING if use_choosing else WAIT_NUMBER
                if j[i] == n:  # nobody goes first: enter
                    at[i] = INSIDE
                    mark_row(shared, i, "path")
                    chart.add("threads inside", step, inside)
                    inside += 1
                    chart.add("threads inside", step, inside)
                    most = max(most, inside)
                    if inside > 1:
                        t.note(f"{inside} threads are in the critical section at once: mutual exclusion is broken")
        elif at[i] == INSIDE:  # leave the critical section
            shared.set(i, NUMBER, 0)
            chart.add("threads inside", step, inside)
            inside -= 1
            chart.add("threads inside", step, inside)
            entered[i] += 1
            if entered[i] == rounds:
                at[i] = DONE
                mark_row(shared, i, "done")
            else:
                at[i] = OUTSIDE
                mark_row(shared, i, "idle")
    t.set("most inside at once", most)
    return most


def mark_row(shared: TracedGrid, i: int, state: str) -> None:
    shared.mark(i, CHOOSING, state)
    shared.mark(i, NUMBER, state)


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Choosing")
    t.legend("frontier", "Waiting")
    t.legend("path", "In critical section")
    t.legend("done", "Finished")
    simulate(input["threads"], input["rounds"], input["seed"], input["choosing"], t)
