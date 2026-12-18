"""File leases with heartbeats: before editing a file an agent claims a lease on it. A lease has an owner
and an expiry time; the owner pushes the expiry back with a heartbeat, and anyone else who wants the
file waits. A lease that is not renewed expires and passes to the next in line, so a crashed owner
cannot block the file for ever. Every grant also raises the file's fencing number, and a write must
carry the number of the grant it was made under: a write from an owner whose lease has since been given
to another carries an old number and is rejected. The agents are a script of timed actions."""

from algoviz import TracedGrid, Tracer

OWNER, EXPIRES, FENCING, CONTENT = 0, 1, 2, 3  # the columns of the files table


class Leases:
    """The lease service and the file store behind it."""

    def __init__(self, files: TracedGrid, timeline: TracedGrid, t: Tracer, agents: list[str], names: list[str],
                 content: list[int], rows: list[list[int]], ttl: int, fencing: bool) -> None:
        self.files = files
        self.timeline = timeline
        self.t = t
        self.agents = agents
        self.names = names
        self.rows = rows  # rows[agent][file] is that pair's row of the timeline
        self.ttl = ttl  # how long a lease lasts without a heartbeat
        self.fencing = fencing  # whether the store checks the fencing number of a write
        count = len(names)
        self.owner = [-1] * count
        self.expires = [0] * count
        self.grants = [0] * count  # the file's fencing number: how many times it has been granted
        self.content = list(content)
        self.waiting: list[list[int]] = [[] for _ in range(count)]
        # What each agent believes about each file: that it holds the lease, under which grant, and
        # what the file contained when it last read or wrote it.
        self.believes = [[False] * count for _ in agents]
        self.token = [[0] * count for _ in agents]
        self.copy = [[0] * count for _ in agents]
        self.lost_updates = 0

    def show(self, agent: int, file: int, time: int, text: str, state: str) -> None:
        self.timeline.set_text(self.rows[agent][file], time, text)
        if state != "":
            self.timeline.mark(self.rows[agent][file], time, state)

    def grant(self, agent: int, file: int, now: int) -> None:
        self.owner[file] = agent
        self.expires[file] = now + self.ttl
        self.grants[file] += 1
        self.files.set_text(file, OWNER, self.agents[agent])
        self.files.set(file, EXPIRES, self.expires[file])
        self.files.set(file, FENCING, self.grants[file])
        self.believes[agent][file] = True
        self.token[agent][file] = self.grants[file]
        self.copy[agent][file] = self.content[file]  # the new owner reads the file
        self.show(agent, file, now, "get", "done")

    def pass_on(self, file: int, now: int) -> None:
        """The file is free: the first agent waiting for it, if any, gets the lease."""
        self.owner[file] = -1
        if self.waiting[file]:
            self.grant(self.waiting[file].pop(0), file, now)
        else:
            self.files.set_text(file, OWNER, "-")
            self.files.clear(file, EXPIRES)

    def expire(self, now: int) -> None:
        """Take back every lease whose time ran out at or before `now`, and pass each on at that time."""
        for file in range(len(self.names)):
            while self.owner[file] >= 0 and self.expires[file] <= now:
                at = self.expires[file]
                late = self.owner[file]
                self.t.set("time", at)
                self.show(late, file, at, "exp", "visited")
                self.pass_on(file, at)
                heir = f"it passes to {self.agents[self.owner[file]]}, who was waiting" if self.owner[file] >= 0 else "the file is free"
                self.t.note(f"No heartbeat from {self.agents[late]}: its lease on {self.names[file]} runs out at time "
                            f"{at} and {heir}")

    def claim(self, agent: int, file: int, now: int) -> None:
        if self.owner[file] < 0:
            self.grant(agent, file, now)
        elif self.owner[file] == agent:
            self.renew(agent, file, now)
        else:
            self.believes[agent][file] = False  # it can see that someone else holds the lease
            if agent not in self.waiting[file]:
                self.waiting[file].append(agent)
            self.show(agent, file, now, "wait", "frontier")

    def renew(self, agent: int, file: int, now: int) -> None:
        """A heartbeat: the owner says it is still alive, and the expiry moves back."""
        if self.owner[file] != agent:
            self.believes[agent][file] = False
            self.show(agent, file, now, "hb", "rejected")
            return
        self.expires[file] = now + self.ttl
        self.files.set(file, EXPIRES, self.expires[file])
        self.show(agent, file, now, "hb", "")

    def write(self, agent: int, file: int, now: int, add: int) -> bool:
        """The agent adds `add` to its copy of the file and writes the result. Return whether the store
        took the write."""
        if not self.believes[agent][file]:  # an agent that knows it has no lease does not write
            self.show(agent, file, now, "skip", "")
            return False
        if self.fencing and self.token[agent][file] < self.grants[file]:
            self.believes[agent][file] = False
            self.show(agent, file, now, "wr", "rejected")
            self.t.note(f"{self.agents[agent]} writes under grant {self.token[agent][file]}, but {self.names[file]} "
                        f"is at grant {self.grants[file]}: the store rejects the stale write")
            return False
        value = self.copy[agent][file] + add
        overwritten = self.content[file] != self.copy[agent][file]  # someone wrote since this agent read
        self.content[file] = value
        self.copy[agent][file] = value
        self.files.set(file, CONTENT, value)
        self.show(agent, file, now, "wr", "done")
        if overwritten:
            self.lost_updates += 1
            self.files.mark(file, CONTENT, "target")
            self.t.note(f"{self.agents[agent]} still believes it holds the lease and writes over a newer version "
                        f"of {self.names[file]}: the other agent's update is lost")
        return True

    def release(self, agent: int, file: int, now: int) -> None:
        self.believes[agent][file] = False
        self.show(agent, file, now, "rel", "")
        if self.owner[file] == agent:
            self.pass_on(file, now)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Granted or accepted")
    t.legend("frontier", "Waiting")
    t.legend("visited", "Lease expired")
    t.legend("rejected", "Rejected")
    t.legend("target", "Lost update")
    agents = input["agents"]
    names = input["files"]
    events = input["events"]
    until = input["until"]
    # One row of the timeline for every agent and file that meet in the script, in order of appearance.
    rows = [[-1] * len(names) for _ in agents]
    labels = []
    for event in events:
        if rows[event["agent"]][event["file"]] < 0:
            rows[event["agent"]][event["file"]] = len(labels)
            labels.append(f"{agents[event['agent']]}: {names[event['file']]}")
    files = t.table("files", names, ["owner", "expires", "fencing", "content"])
    timeline = t.table("timeline", labels, [str(time) for time in range(until + 1)])
    for file in range(len(names)):
        files.set_text(file, OWNER, "-")
        files.set(file, FENCING, 0)
        files.set(file, CONTENT, input["content"][file])
    leases = Leases(files, timeline, t, agents, names, input["content"], rows, input["ttl"], input["fencing"])
    for event in events:
        now = event["time"]
        leases.expire(now)
        t.set("time", now)
        agent = event["agent"]
        file = event["file"]
        if event["action"] == "claim":
            leases.claim(agent, file, now)
        elif event["action"] == "renew":
            leases.renew(agent, file, now)
        elif event["action"] == "write":
            leases.write(agent, file, now, event["add"])
        else:
            leases.release(agent, file, now)
    leases.expire(until)
    t.set("time", until)
    if leases.lost_updates > 0:
        t.note(f"Without a fencing check {leases.lost_updates} "
               f"{'update was' if leases.lost_updates == 1 else 'updates were'} lost: an expired lease stopped nobody "
               "from writing")
    else:
        t.note("No update was lost: every write that was taken built on the newest version of its file")
