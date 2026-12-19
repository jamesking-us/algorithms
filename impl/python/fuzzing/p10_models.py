from algoviz import Prng

from . import generator


def pick(prng: Prng, options: list):
    return options[prng.next_int(len(options))]


def names(count: int) -> list[str]:
    return [chr(ord("A") + i) for i in range(count)]


@generator("language-models/online-softmax")
def scores_and_values(prng: Prng) -> dict:
    """One to twelve whole-number scores (ties common, sometimes one beyond exp's range, sometimes all far
    below zero), two-number values, and any tile size from one to beyond the length."""
    n = 1 + prng.next_int(12)
    scores = [prng.next_int(13) - 4 for _ in range(n)]
    shape = prng.next_int(4)
    if shape == 0:
        scores[prng.next_int(n)] = 700 + prng.next_int(400)  # beyond what exp can take
    elif shape == 1:
        scores = [s - 900 for s in scores]  # exp of every score underflows to 0
    return {
        "scores": scores,
        "values": [[prng.next_int(9) - 4, prng.next_int(9) - 4] for _ in range(n)],
        "tile": 1 + prng.next_int(n + 2),
    }


@generator("language-models/paged-kv-cache")
def requests_in_pages(prng: Prng) -> dict:
    """One to four requests over a few words (so prompts often share a prefix), small pages and a pool just
    big enough for the longest request, or roomier."""
    page_size = 1 + prng.next_int(4)
    max_length = 3 + prng.next_int(10)
    words = ["a", "b", "c"][: 1 + prng.next_int(3)]
    requests = []
    longest = 1
    for i in range(1 + prng.next_int(4)):
        total = 2 + prng.next_int(max_length - 1)
        reply = 1 + prng.next_int(total - 1)
        prompt = [pick(prng, words) for _ in range(total - reply)]
        requests.append({
            "name": names(4)[i],
            "arrive": prng.next_int(4),
            "prompt": " ".join(prompt),
            "reply": " ".join(pick(prng, words) for _ in range(reply)),
        })
        longest = max(longest, (total + page_size - 1) // page_size)
    return {"page_size": page_size, "pages": longest + prng.next_int(5), "max_length": max_length,
            "requests": requests}


@generator("language-models/state-space-model")
def marked_tokens(prng: Prng) -> dict:
    """One to twenty-five digits, some starred, some wipes, usually ending in the question; any set of distinct
    fixed decays (including 0 and 1) and the selective channel, with gate weights of either sign."""
    tokens = []
    for _ in range(1 + prng.next_int(25)):
        kind = prng.next_int(6)
        digit = str(prng.next_int(10))
        tokens.append("*" + digit if kind == 0 else ("x" if kind == 1 else digit))
    if prng.next_int(4) != 0:
        tokens.append("?")
    decays = [a for a in [0.0, 0.5, 0.9, 1.0] if prng.next_int(3) == 0]  # distinct, so every channel has its own name
    selective = len(decays) == 0 or prng.next_int(2) == 0
    return {
        "tokens": " ".join(tokens),
        "decays": decays,
        "selective": selective,
        "keep_gate": [prng.next_int(33) - 16 for _ in range(3)],
        "write_gate": [prng.next_int(33) - 16 for _ in range(3)],
        "attention": prng.next_int(2) == 0,
        "star_score": prng.next_int(12),
        "show_cost": prng.next_int(2) == 0,
    }


@generator("language-models/preference-learning")
def labelled_pairs(prng: Prng) -> dict:
    """Two to five answers with small whole-number qualities (ties common) and lengths, one to thirty noisy or
    clean comparisons, with or without a length bias, a uniform or uneven reference and one beta or two."""
    n = 2 + prng.next_int(4)
    return {
        "answers": [{"name": names(5)[i], "text": f"answer {i + 1}", "quality": prng.next_int(5) - 2,
                     "length": 1 + prng.next_int(12)} for i in range(n)],
        "comparisons": 1 + prng.next_int(30),
        "noise": pick(prng, [0.0, 0.5, 2.0]),
        "length_bias": pick(prng, [0.0, 0.5]),
        "seed": prng.next_int(1000),
        "epochs": 1 + prng.next_int(150),
        "rate": pick(prng, [0.5, 1.0, 2.0]),
        "show_every": 10 + prng.next_int(40),
        "reference": [prng.next_int(3) - 1 for _ in range(n)],
        "betas": [0.1, 2.0] if prng.next_int(3) == 0 else [pick(prng, [0.1, 0.5, 1.0, 2.0])],
        "dpo_rate": pick(prng, [0.5, 1.0]),
        "dpo_epochs": 1 + prng.next_int(150),
    }


@generator("language-models/product-quantization")
def vectors_in_parts(prng: Prng) -> dict:
    """Four to sixteen clustered or uniform vectors of four, six or eight numbers, cut into parts of at least
    two numbers, one to four centroids per part, and a few extra queries."""
    dims = pick(prng, [4, 6, 8])
    parts = pick(prng, {4: [2], 6: [2, 3], 8: [2, 4]}[dims])
    count = 4 + prng.next_int(13)
    return {
        "seed": prng.next_int(1000),
        "count": count,
        "dims": dims,
        "parts": parts,
        "centroids": 1 + prng.next_int(4),
        "data": pick(prng, ["clustered", "uniform"]),
        "clusters": 1 + prng.next_int(4),
        "spread": pick(prng, [0.3, 0.6, 1.0]),
        "iterations": 1 + prng.next_int(5),
        "top": 1 + prng.next_int(min(5, count)),
        "more_queries": 1 + prng.next_int(4),
        "plane": {"x_min": -1, "x_max": 11, "y_min": -1, "y_max": 11, "x_label": "coordinate 1",
                  "y_label": "coordinate 2"},
    }


@generator("game-search/ppo-clipping")
def bandit_runs(prng: Prng) -> dict:
    """Two to four arms with whole-number means (ties possible), one to three runs that are unclipped or use
    a narrow, usual or very wide band, and short training so the repeated trials stay quick."""
    arms = 2 + prng.next_int(3)
    runs = []
    for r in range(1 + prng.next_int(3)):
        epsilon = pick(prng, [None, 0.02, 0.2, 1.0, 5.0])
        runs.append({"name": f"run {r + 1}", "epsilon": epsilon})
    return {
        "arms": [{"name": names(4)[i], "mean": float(prng.next_int(5))} for i in range(arms)],
        "noise": pick(prng, [0.0, 1.0, 2.0]),
        "rate": pick(prng, [0.5, 1.0, 3.0]),
        "iterations": 1 + prng.next_int(6),
        "batch": 1 + prng.next_int(8),
        "epochs": 1 + prng.next_int(10),
        "trials": 1 + prng.next_int(4),
        "seed": prng.next_int(1000),
        "runs": runs,
    }


def reachable(cells: list[str], closed: list[list[int]], start: list[int], goal: list[int]) -> bool:
    rows, cols = len(cells), len(cells[0])
    blocked = {(r, c) for r, c in closed}
    seen = {tuple(start)}
    frontier = [tuple(start)]
    while frontier:
        r, c = frontier.pop()
        for dr, dc in ((-1, 0), (0, 1), (1, 0), (0, -1)):
            nr, nc = r + dr, c + dc
            if 0 <= nr < rows and 0 <= nc < cols and cells[nr][nc] == "." and (nr, nc) not in blocked \
                    and (nr, nc) not in seen:
                seen.add((nr, nc))
                frontier.append((nr, nc))
    return tuple(goal) in seen


@generator("game-search/dyna-q")
def small_maze(prng: Prng) -> dict:
    """A random maze of up to five by six cells in which the goal can be reached, one to four agents with
    different numbers of planning steps from zero to ten, and sometimes a change part way through that closes
    and opens cells while keeping the goal reachable."""
    while True:
        rows, cols = 2 + prng.next_int(4), 2 + prng.next_int(5)
        cells = ["".join("#" if prng.next_int(4) == 0 else "." for _ in range(cols)) for _ in range(rows)]
        open_cells = [[r, c] for r in range(rows) for c in range(cols) if cells[r][c] == "."]
        if len(open_cells) < 2:
            continue
        start = open_cells[prng.next_int(len(open_cells))]
        goal = open_cells[prng.next_int(len(open_cells))]
        others = [cell for cell in open_cells if cell != start and cell != goal]
        closed = [cell for cell in others if prng.next_int(6) == 0]
        if start == goal or not reachable(cells, closed, start, goal):
            continue
        change = None
        if prng.next_int(2) == 0:
            close = [cell for cell in others if cell not in closed and prng.next_int(5) == 0]
            if reachable(cells, close, start, goal):
                change = {"episode": 1 + prng.next_int(6), "close": close, "open": closed}
        planning = [n for n in [0, 1, 5, 10] if prng.next_int(2) == 0] or [prng.next_int(11)]  # distinct
        return {
            "maze": {"cells": cells},
            "start": start,
            "goal": goal,
            "closed": closed,
            "planning": planning,
            "alpha": pick(prng, [0.1, 0.5, 1.0]),
            "gamma": pick(prng, [0.9, 0.95]),
            "epsilon": pick(prng, [0.0, 0.1, 0.5]),
            "seed": prng.next_int(1000),
            "episodes": 1 + prng.next_int(8),
            "max_steps": 20 + prng.next_int(200),
            "change": change,
            "shown": prng.next_int(len(planning)),
        }
