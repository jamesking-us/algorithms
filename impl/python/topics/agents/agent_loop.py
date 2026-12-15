"""The agent loop: call the model, run the tools it asks for, append the results to the transcript, and
repeat until the model answers without a tool call or the harness stops the loop (a turn limit, or the
same call returning the same result several times in a row). The model here is a stand-in: a short
table of rules that looks only at the results of the last turn. A token is a word."""

from algoviz import TracedGrid, Tracer

ROLE, TOKENS, CONTEXT = 0, 1, 2  # the columns of the transcript
HITS, READS = 0, 1  # the columns of the files table
FIRED = 0  # the column of the rules table
ROLE_MARK = {"user": "target", "model": "active", "tool": "visited"}


def number(word: str) -> int:
    """The value of a word of one to six digits, or -1 if it is anything else."""
    if not 1 <= len(word) <= 6:
        return -1
    value = 0
    for ch in word:
        if not "0" <= ch <= "9":
            return -1
        value = value * 10 + (ord(ch) - ord("0"))
    return value


def fill(word: str, seen: list[str]) -> str:
    """Replace a placeholder: "$2" stands for the second word of the last results, "?" if there is none."""
    if len(word) == 2 and word[0] == "$" and "1" <= word[1] <= "9":
        k = ord(word[1]) - ord("1")
        return seen[k] if k < len(seen) else "?"
    return word


def describe(rule: dict) -> str:
    """A rule as one line of text, for the rules table."""
    when = "after " + rule["after"]
    if rule["has"] != "":
        when += " with " + rule["has"]
    if not rule["calls"]:
        return when + ": answer " + rule["answer"]
    return when + ": " + "; ".join(" ".join(call) for call in rule["calls"])


def scripted_model(rules: list[dict], after: str, seen: list[str]) -> int:
    """The stand-in for a language model: the number of the first rule that fits what came last, or -1.
    `after` is "user" or the tool whose result came last, and `seen` the words of the last results."""
    for k, rule in enumerate(rules):
        if rule["after"] == after and (rule["has"] == "" or rule["has"] in seen):
            return k
    return -1


class Environment:
    """A few named files, and the tools that work on them."""

    def __init__(self, t: Tracer, names: list[str], contents: list[str]) -> None:
        self.names = names
        self.contents = contents
        self.table = t.table("files", [f"{names[f]}: {contents[f]}" for f in range(len(names))], ["hits", "reads"])

    def run_tool(self, call: list[str]) -> str:
        """Execute one tool call and return its result as text."""
        tool = call[0]
        if tool == "search" and len(call) == 2:  # the names of the files that hold the word
            found = []
            for f in range(len(self.names)):
                if call[1] in self.contents[f].split():
                    self.table.set(f, HITS, self.table.value(f, HITS) + 1)
                    found.append(self.names[f])
            return " ".join(found) if found else "no match"
        if tool == "read" and len(call) == 2:  # the whole of one file
            for f in range(len(self.names)):
                if self.names[f] == call[1]:
                    self.table.set(f, READS, self.table.value(f, READS) + 1)
                    return self.contents[f]
            return "no such file"
        if tool == "add" and len(call) == 3:  # the sum of two numbers
            a = number(call[1])
            b = number(call[2])
            return str(a + b) if a >= 0 and b >= 0 else "not a number"
        return "no such tool"


class Transcript:
    """Every message so far, in order. The whole of it is the context of the next model call."""

    def __init__(self, t: Tracer) -> None:
        self.t = t
        self.table = t.table("transcript", [], ["role", "tokens", "context"])
        self.messages: list[tuple[str, str]] = []
        self.context = 0  # tokens in the transcript

    def add(self, role: str, content: str) -> int:
        """Append a message and return its row."""
        self.messages.append((role, content))
        row = self.table.add_row(f"{len(self.messages)}: {content}")
        self.table.set_text(row, ROLE, role)
        self.table.mark(row, ROLE, ROLE_MARK[role])
        tokens = len(content.split())
        self.table.set(row, TOKENS, tokens)
        self.context += tokens
        self.table.set(row, CONTEXT, self.context)
        self.t.set("context tokens", self.context)
        return row


def agent_loop(t: Tracer, task: str, names: list[str], contents: list[str], rules: list[dict], max_turns: int,
               repeat_limit: int) -> tuple[str, str, int, list[tuple[str, str]]]:
    """Run the loop on one task. Return why it stopped ("answered", "max turns" or "doom loop"), the
    answer ("" if there is none), the number of turns, and the transcript as (role, content) pairs."""
    env = Environment(t, names, contents)
    rule_table = t.table("rules", [describe(rule) for rule in rules], ["fired"])
    transcript = Transcript(t)
    transcript.add("user", task)
    after = "user"  # what the model is answering: the user, or the tool whose result came last
    seen = task.split()  # the words of the last results
    turns = 0
    read = 0  # tokens the model has read over all its calls
    previous = ""  # the calls and results of the turn before
    repeats = 0
    while True:
        if turns == max_turns:
            t.note(f"The turn limit of {max_turns} is reached: the harness stops the loop without an answer")
            return "max turns", "", turns, transcript.messages
        turns += 1
        t.set("turn", turns)
        read += transcript.context  # every call reads the whole transcript again
        t.set("tokens read", read)
        k = scripted_model(rules, after, seen)
        if k >= 0:
            rule_table.set(k, FIRED, rule_table.value(k, FIRED) + 1)
        if k < 0 or not rules[k]["calls"]:  # no tool call: this is the answer, and the loop ends
            answer = "I do not know" if k < 0 else " ".join(fill(word, seen) for word in rules[k]["answer"].split())
            row = transcript.add("model", answer)
            transcript.table.mark(row, ROLE, "done")
            return "answered", answer, turns, transcript.messages
        calls = [[fill(word, seen) for word in call] for call in rules[k]["calls"]]
        transcript.add("model", "; ".join(" ".join(call) for call in calls))
        if len(calls) > 1:
            t.note(f"One turn asks for {len(calls)} tool calls that do not depend on each other: "
                   "the harness may run them at the same time")
        results = []
        row = 0
        for call in calls:
            result = env.run_tool(call)
            row = transcript.add("tool", result)
            results.append(result)
        outcome = "; ".join(" ".join(call) for call in calls) + " => " + "; ".join(results)
        repeats = repeats + 1 if outcome == previous else 1
        previous = outcome
        if repeats == repeat_limit:
            transcript.table.mark(row, ROLE, "rejected")
            t.note(f"The same call has returned the same result {repeats} times in a row: "
                   "the repeat detector stops the loop")
            return "doom loop", "", turns, transcript.messages
        after = calls[-1][0]
        seen = " ".join(results).split()


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "User")
    t.legend("active", "Model")
    t.legend("visited", "Tool result")
    t.legend("done", "Final answer")
    t.legend("rejected", "Loop stopped")
    names = [file[0] for file in input["files"]]
    contents = [file[1] for file in input["files"]]
    agent_loop(t, input["task"], names, contents, input["rules"], input["max_turns"], input["repeat_limit"])
