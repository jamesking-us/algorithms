"""Voting rules for aggregating judges: several judges each rank the same candidate answers, and a
rule turns the rankings into one winner. Plurality counts first choices. The Borda count gives a
candidate m - 1 points for each first place, m - 2 for each second, and so on. Instant runoff removes
the candidate with the fewest first choices until one has a majority. The Condorcet winner beats every
other candidate head to head; there may be none, when the majorities run in a cycle. Ties go to the
candidate listed first.

No language model runs here: the judges' rankings are given in the input."""

from algoviz import TracedGrid, Tracer

PLURALITY, BORDA, RUNOFF, PAIRWISE = 0, 1, 2, 3  # columns of the scores table
ORDINALS = ["1st", "2nd", "3rd", "4th", "5th", "6th"]


def best(scores: list[int], candidates: list[int]) -> int:
    """The candidate with the highest score among those given; ties go to the one listed first."""
    winner = candidates[0]
    for c in candidates:
        if scores[c] > scores[winner]:
            winner = c
    return winner


class Election:
    def __init__(self, names: list[str], counts: list[int], rankings: list[list[int]], extra: list[str],
                 t: Tracer) -> None:
        self.t = t
        self.names = names
        self.counts = counts  # how many judges cast each kind of ballot
        self.rankings = rankings  # each ballot's candidates, best first
        self.judges = sum(counts)
        self.ballots = t.table("ballots", [f"{n} judge{'s' if n > 1 else ''}" for n in counts],
                               ORDINALS[:len(names)])
        for b, ranking in enumerate(rankings):
            for place, c in enumerate(ranking):
                self.ballots.set_text(b, place, names[c])
        self.scores = t.table("scores", names, ["plurality", "Borda", "runoff", "pairwise wins"] + extra)
        self.marked: list[tuple[int, int]] = []  # ballot cells that carry a mark
        self.beaten: list[bool] = []

    def first_choices(self, remaining: list[int], column: int) -> list[int]:
        """Count each ballot for its highest-ranked candidate still in the running."""
        tally = [0] * len(self.names)
        for c in remaining:
            self.scores.set(c, column, 0)
        for b, ranking in enumerate(self.rankings):
            place = 0
            while ranking[place] not in remaining:
                place += 1
            top = ranking[place]
            self.mark_ballot(b, place, "frontier")
            tally[top] += self.counts[b]
            self.scores.set(top, column, tally[top])
        return tally

    def plurality(self, remaining: list[int], column: int) -> int:
        tally = self.first_choices(remaining, column)
        winner = best(tally, remaining)
        self.scores.mark(winner, column, "done")
        return winner

    def borda(self) -> int:
        m = len(self.names)
        points = [0] * m
        for c in range(m):
            self.scores.set(c, BORDA, 0)
        for b, ranking in enumerate(self.rankings):
            for place, c in enumerate(ranking):
                if place == m - 1:
                    break  # the last place earns nothing
                points[c] += self.counts[b] * (m - 1 - place)
                self.scores.set(c, BORDA, points[c])
        winner = best(points, list(range(m)))
        self.scores.mark(winner, BORDA, "done")
        return winner

    def instant_runoff(self) -> int:
        remaining = list(range(len(self.names)))
        round_number = 1
        while True:
            self.t.set("runoff round", round_number)
            tally = self.first_choices(remaining, RUNOFF)
            leader = best(tally, remaining)
            if 2 * tally[leader] > self.judges or len(remaining) == 1:
                self.scores.mark(leader, RUNOFF, "done")
                self.t.note(f"Runoff round {round_number}: {self.names[leader]} has {tally[leader]} of {self.judges} "
                            "first choices, a majority")
                return leader
            loser = remaining[0]
            for c in remaining:
                if tally[c] <= tally[loser]:
                    loser = c  # the fewest first choices; a tie removes the one listed last
            remaining.remove(loser)
            self.scores.set_text(loser, RUNOFF, f"out {round_number}")
            self.scores.mark(loser, RUNOFF, "rejected")
            for b, ranking in enumerate(self.rankings):
                self.mark_ballot(b, ranking.index(loser), "rejected")
            self.t.note(f"Runoff round {round_number}: no majority, so {self.names[loser]}, with the fewest first "
                        f"choices ({tally[loser]}), is removed and its ballots go to their next choice")
            round_number += 1

    def condorcet(self, pairwise: TracedGrid) -> int:
        """Fill in the head-to-head table and return the candidate who beats every other, or -1."""
        m = len(self.names)
        wins = [0] * m
        self.beaten = [False] * m  # has some candidate beaten this one head to head?
        for a in range(m):
            for b in range(m):
                if a == b:
                    pairwise.set_text(a, b, "-")
                    continue
                prefer = 0
                for k, ranking in enumerate(self.rankings):
                    if ranking.index(a) < ranking.index(b):
                        prefer += self.counts[k]
                pairwise.set(a, b, prefer)
                if 2 * prefer > self.judges:
                    pairwise.mark(a, b, "done")
                    wins[a] += 1
                    self.beaten[b] = True
            self.scores.set(a, PAIRWISE, wins[a])
        for a in range(m):
            if wins[a] == m - 1:
                self.scores.mark(a, PAIRWISE, "done")
                return a
        return -1

    def mark_ballot(self, b: int, place: int, state: str) -> None:
        self.ballots.mark(b, place, state)
        if (b, place) not in self.marked:
            self.marked.append((b, place))

    def clear_ballot_marks(self) -> None:
        for b, place in self.marked:
            self.ballots.mark(b, place, "idle")
        self.marked = []


def elect(names: list[str], counts: list[int], rankings: list[list[int]], spoiler: int, t: Tracer) -> list[int]:
    """Find the plurality, Borda, instant-runoff and Condorcet winners (-1 for none). With a spoiler,
    first find the plurality winner as if that candidate had not stood."""
    extra = [f"plurality without {names[spoiler]}"] if spoiler >= 0 else []
    election = Election(names, counts, rankings, extra, t)
    everyone = list(range(len(names)))
    if spoiler >= 0:
        without = [c for c in everyone if c != spoiler]
        before = election.plurality(without, PAIRWISE + 1)
        t.set("plurality winner", names[before])
        t.note(f"Without {names[spoiler]}, plurality elects {names[before]}")
        election.clear_ballot_marks()
    plurality = election.plurality(everyone, PLURALITY)
    t.set("plurality winner", names[plurality])
    if spoiler >= 0 and plurality != before:
        t.note(f"With {names[spoiler]} standing, plurality elects {names[plurality]}: a candidate who cannot win "
               "has changed the winner by splitting first choices")
    election.clear_ballot_marks()
    borda = election.borda()
    t.set("Borda winner", names[borda])
    runoff = election.instant_runoff()
    t.set("runoff winner", names[runoff])
    election.clear_ballot_marks()
    pairwise = t.table("head to head", names, names)
    condorcet = election.condorcet(pairwise)
    summary = f"Plurality elects {names[plurality]}, the Borda count {names[borda]}, instant runoff {names[runoff]}"
    if condorcet >= 0:
        t.set("Condorcet winner", names[condorcet])
        t.note(f"{summary}; {names[condorcet]} beats every other candidate head to head")
    elif all(election.beaten):
        t.set("Condorcet winner", "none")
        t.note(f"{summary}. Every candidate loses to some other head to head: the majorities form a cycle and "
               "there is no Condorcet winner")
    else:
        t.set("Condorcet winner", "none")
        t.note(f"{summary}. No candidate beats every other head to head, since some pairs tie, so there is no "
               "Condorcet winner")
    return [plurality, borda, runoff, condorcet]


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Counted")
    t.legend("done", "Wins")
    t.legend("rejected", "Eliminated")
    names = input["candidates"]
    counts = [ballot["count"] for ballot in input["ballots"]]
    rankings = [[names.index(ch) for ch in ballot["ranking"]] for ballot in input["ballots"]]
    spoiler = names.index(input["spoiler"]) if "spoiler" in input else -1
    elect(names, counts, rankings, spoiler, t)
