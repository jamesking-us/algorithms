"""Tree of thoughts: solve a word ladder by growing a tree of partial solutions. At every level a proposer
suggests a few next words for each state kept, an evaluator scores each suggestion, and only the best
`width` states go on to the next level. A greedy chain is the same search with a width of one. The
proposer and the evaluator stand in for model calls: here they are a dictionary lookup and a count of
letters already in place, with optional noise."""

from algoviz import Prng, TracedNode, TracedNodes, Tracer


class Thought:
    """A partial solution: the word reached, how it was scored, and the thought it came from."""

    def __init__(self, word: int, score: int, parent: "Thought | None", view: TracedNode) -> None:
        self.word = word
        self.score = score
        self.parent = parent
        self.view = view


def one_letter_apart(a: str, b: str) -> bool:
    if len(a) != len(b):
        return False
    different = 0
    for k in range(len(a)):
        if a[k] != b[k]:
            different += 1
    return different == 1


def propose(words: list[str], word: int, used: list[bool], branch: int) -> list[int]:
    """A stand-in for asking a model for next steps: the first `branch` words of the dictionary that are
    one letter away from this word and not in the tree yet."""
    found = []
    for other in range(len(words)):
        if len(found) < branch and not used[other] and one_letter_apart(words[word], words[other]):
            found.append(other)
    return found


def evaluate(word: str, target: str, noise: int, prng: Prng) -> int:
    """A stand-in for asking a model how promising a partial solution is: 10 points for every letter
    already in its final place, moved up or down by as much as `noise`."""
    score = 0
    for k in range(len(word)):
        if k < len(target) and word[k] == target[k]:
            score += 10
    if noise > 0:
        score += prng.next_int(2 * noise + 1) - noise
    return score


def search(tree: TracedNodes, t: Tracer, words: list[str], start: int, target: int, width: int, branch: int,
           depth: int, noise: int, prng: Prng) -> tuple[list[int], int]:
    """Grow the tree level by level for at most `depth` levels, keeping the `width` best-scored thoughts
    of each level. Return the words from start to target ([] if the search fails) and the number of
    model calls made: one for each state expanded and one for each proposal scored."""
    used = [False] * len(words)
    used[start] = True
    root = Thought(start, 0, None, tree.create(0, words[start]))
    root.view.mark("active")
    beam = [root]
    calls = 0
    for level in range(1, depth + 1):
        t.set("level", level)
        candidates: list[Thought] = []
        for thought in beam:
            calls += 1
            proposals = propose(words, thought.word, used, branch)
            thought.view.mark("visited")
            for word in proposals:
                used[word] = True
                calls += 1
                score = evaluate(words[word], words[target], noise, prng)
                child = Thought(word, score, thought, tree.create(score, words[word]))
                thought.view.set_children(thought.view.children() + [child.view])
                child.view.note(str(score))
                child.view.mark("frontier")
                candidates.append(child)
                if word == target:  # a finished ladder can be checked for certain, whatever its score
                    t.set("model calls", calls)
                    return solution(child), calls
        t.set("model calls", calls)
        if not candidates:
            t.note(f"Dead end at level {level}: no state in the beam has a next step")
            return [], calls
        # Keep the best `width`: a stable insertion sort, highest score first.
        for i in range(1, len(candidates)):
            moving = candidates[i]
            j = i
            while j > 0 and candidates[j - 1].score < moving.score:
                candidates[j] = candidates[j - 1]
                j -= 1
            candidates[j] = moving
        beam = []
        for rank, thought in enumerate(candidates):
            if rank < width:
                beam.append(thought)
                thought.view.mark("active")
            else:
                thought.view.mark("rejected")
    t.note(f"No solution within {depth} levels")
    return [], calls


def solution(last: Thought) -> list[int]:
    """Walk back from the target to the start, marking the chain of thoughts that solved the puzzle."""
    path = []
    thought: Thought | None = last
    while thought is not None:
        thought.view.mark("path")
        path.append(thought.word)
        thought = thought.parent
    path.reverse()
    return path


def outcome(path: list[int], calls: int) -> str:
    if not path:
        return f"fails after {calls} model calls"
    return f"solves it in {len(path) - 1} steps with {calls} model calls"


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Proposed and scored")
    t.legend("active", "Kept")
    t.legend("visited", "Expanded")
    t.legend("rejected", "Pruned")
    t.legend("path", "Solution")
    words = input["words"]
    start = words.index(input["start"])
    target = words.index(input["target"])
    width = input["width"]
    prng = Prng(input["seed"])
    t.set("target", input["target"])
    greedy_path, greedy_calls = search(t.nodes("greedy chain", "tree"), t, words, start, target, 1, input["branch"],
                                       input["depth"], input["noise"], prng)
    t.note(f"The greedy chain {outcome(greedy_path, greedy_calls)}. Now the same puzzle keeping {width} states a level")
    tree_path, tree_calls = search(t.nodes("tree of thoughts", "tree"), t, words, start, target, width, input["branch"],
                                   input["depth"], input["noise"], prng)
    t.note(f"Width 1 {outcome(greedy_path, greedy_calls)}; width {width} {outcome(tree_path, tree_calls)}")
