"""Langton's ant: on a white cell turn right, on a black cell turn left; flip the cell and step forward.

Two rules and a board of white cells give a hundred steps of tidy patterns, ten thousand steps
of apparent chaos, and then a "highway" that the ant builds for ever, repeating every 104 steps.
"""

from algoviz import TracedGrid, Tracer

HEADINGS = ["up", "right", "down", "left"]
DR = [-1, 0, 1, 0]  # a step in each heading, in the same order
DC = [0, 1, 0, -1]


def colour(black: bool) -> str:
    return "done" if black else "idle"


def catch_up(board: TracedGrid, t: Tracer, black: list[bool], shown: list[bool], shown_ant: int, ant: int,
             heading: int, step: int) -> int:
    """After steps that were not shown, redraw the cells that changed and the ant. Returns where the ant is drawn."""
    for cell in range(board.size()):
        if cell != ant and (black[cell] != shown[cell] or cell == shown_ant):
            board.mark_cell(cell, colour(black[cell]))
            shown[cell] = black[cell]
    if ant >= 0:
        board.mark_cell(ant, "active")
        t.set("heading", HEADINGS[heading])
    t.set("step", step)
    return ant


def langtons_ant(board: TracedGrid, t: Tracer, black: list[bool], r: int, c: int, heading: int, steps: int,
                 detailed_steps: int, show_every: int) -> int:
    """Move the ant `steps` times, or until it walks off the board. Returns the number of steps taken.

    The first `detailed_steps` steps are shown one by one; after that the board is shown every
    `show_every` steps.
    """
    rows, cols = board.rows(), board.cols()
    board.mark(r, c, "active")
    t.set("heading", HEADINGS[heading])
    shown, shown_ant = black[:], -1  # what is on screen, which lags behind while recording is paused
    paused = False
    step = 0
    while step < steps:
        if step == detailed_steps:
            t.note(f"Skipping ahead: from here on the board is shown every {show_every} steps.")
            t.pause()
            paused, shown, shown_ant = True, black[:], board.cell(r, c)
        cell = board.cell(r, c)
        if black[cell]:
            heading = (heading + 3) % 4  # on black, turn left
        else:
            heading = (heading + 1) % 4  # on white, turn right
        black[cell] = not black[cell]  # flip the cell
        board.mark(r, c, colour(black[cell]))
        r, c = r + DR[heading], c + DC[heading]  # and step forward
        step += 1
        if not (0 <= r < rows and 0 <= c < cols):
            break
        board.mark(r, c, "active")
        t.set("heading", HEADINGS[heading])
        t.set("step", step)
        if paused and step % show_every == 0 and step < steps:
            t.resume()
            shown_ant = catch_up(board, t, black, shown, shown_ant, board.cell(r, c), heading, step)
            t.pause()
    on_board = 0 <= r < rows and 0 <= c < cols
    if paused:
        t.resume()
        catch_up(board, t, black, shown, shown_ant, board.cell(r, c) if on_board else -1, heading, step)
    elif not on_board:
        t.set("step", step)
    if not on_board:
        t.note(f"The ant has walked off the board after {step} steps.")
    return step


def run(input: dict, t: Tracer) -> None:
    board = t.grid("board", input["board"])
    black = [ch == "B" for line in input["board"]["cells"] for ch in line]
    for cell in range(board.size()):
        if black[cell]:
            board.mark_cell(cell, "done")
    r, c = input["ant"]
    langtons_ant(board, t, black, r, c, HEADINGS.index(input["heading"]), input["steps"], input["detailed_steps"],
                 input["show_every"])
