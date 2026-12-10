"""Josephus problem: n people stand in a circle and every k-th one leaves. Who is left?

First by simulation on a circular linked list, then by the recurrence J(n) = (J(n - 1) + k) mod n.
"""

from algoviz import TracedGrid, TracedList, TracedNodes, Tracer


def simulate(people: TracedNodes, n: int, k: int, removed: TracedList) -> int:
    """Seat people 0 to n - 1 in a ring, then go round removing every k-th. Return the survivor's seat."""
    tail = people.create(0)
    tail.next = tail  # one person alone is a ring
    people.pointer("tail", tail)
    for seat in range(1, n):
        person = people.create(seat)
        person.next = tail.next
        tail.next = person
        tail = person
        people.pointer("tail", tail)

    prev = tail  # counting starts at the person after prev
    people.pointer("prev", prev)
    for _ in range(n - 1):
        for _ in range(k - 1):
            prev = prev.next  # these people count and stay
            people.pointer("prev", prev)
        victim = prev.next  # the k-th person leaves
        victim.mark("rejected")
        seat = victim.value
        removed.append(seat)
        prev.next = victim.next
        if victim is tail:
            tail = prev
            people.pointer("tail", tail)
        people.free(victim)
    people.drop("prev")
    tail.mark("done")
    return tail.value


def josephus(survivor: TracedGrid, t: Tracer, n: int, k: int) -> int:
    """The survivor's seat in a circle of n, counting seats from where the counting starts."""
    t.enter("josephus", n=n, k=k)
    position = 0  # with n == 1 the only person survives
    if n > 1:
        # The first to leave is seat (k - 1) mod n. Counting then starts again k seats on,
        # in a circle of n - 1: the answer for n - 1, shifted by k.
        position = (josephus(survivor, t, n - 1, k) + k) % n
    survivor.set(0, n - 1, position)
    t.exit()
    return position


def run(input: dict, t: Tracer) -> None:
    n, k = input["n"], input["k"]
    t.legend("rejected", "Leaving")
    t.legend("done", "Survivor")
    people = t.nodes("circle", "list")
    removed = t.list("removed")
    seat = simulate(people, n, k, removed)
    t.set("simulation", seat)

    survivor = t.table("J", ["J(n)"], [str(m) for m in range(1, n + 1)])
    position = josephus(survivor, t, n, k)
    survivor.mark(0, n - 1, "done")
    t.set("recurrence", position)
