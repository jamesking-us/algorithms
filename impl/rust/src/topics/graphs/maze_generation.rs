//! Maze generation: carve a perfect maze out of solid rock, by random depth-first search or by Prim's algorithm.
//!
//! Rooms are the cells on odd rows and odd columns. The cell between two neighbouring rooms is
//! the wall that separates them, and carving it joins the two rooms. Every other cell stays rock.

use algoviz::prelude::*;

/// The rooms above, right of, below and left of this one: two cells away, inside the border.
fn rooms_next_to(maze: &TracedGrid, room: usize) -> Vec<usize> {
    let r = maze.row(room) as i64;
    let c = maze.col(room) as i64;
    let steps = [(r - 2, c), (r, c + 2), (r + 2, c), (r, c - 2)];
    let mut rooms = Vec::new();
    for (nr, nc) in steps {
        if 0 < nr && nr < maze.rows() as i64 - 1 && 0 < nc && nc < maze.cols() as i64 - 1 {
            rooms.push(maze.cell(nr, nc));
        }
    }
    rooms
}

/// The cell halfway between two neighbouring rooms.
fn wall_between(a: usize, b: usize) -> usize {
    (a + b) / 2
}

/// Random depth-first search: dig into a random unvisited neighbour; at a dead end, back up.
/// Returns, for every cell, whether it has been carved open.
fn carve_by_backtracking(maze: &TracedGrid, t: &Tracer, prng: &mut Prng) -> Vec<bool> {
    let mut open_cell = vec![false; maze.size()];
    let mut stack = t.stack_of("stack", "maze");
    let start = maze.cell(1, 1);
    open_cell[start] = true;
    maze.mark_cell(start, "frontier");
    stack.push(start);

    while !stack.is_empty() {
        let room = stack.top();
        let mut unvisited = Vec::new();
        for other in rooms_next_to(maze, room) {
            if !open_cell[other] {
                unvisited.push(other);
            }
        }
        if !unvisited.is_empty() {
            let other = unvisited[prng.next_int(unvisited.len())];
            let wall = wall_between(room, other);
            open_cell[wall] = true;
            maze.mark_cell(wall, "frontier");
            open_cell[other] = true;
            maze.mark_cell(other, "frontier");
            stack.push(other);
        } else {
            stack.pop(); // a dead end: nothing new to reach from here
            maze.mark_cell(room, "visited");
            if !stack.is_empty() {
                maze.mark_cell(wall_between(room, stack.top()), "visited");
            }
        }
    }
    open_cell
}

#[derive(Clone, Copy)]
struct Candidate {
    wall: usize,
    room: usize, // the room behind the wall
}

/// Prim: take a room into the maze, and note each wall that now separates the maze from rock.
fn add_room(maze: &TracedGrid, room: usize, open_cell: &mut [bool], candidates: &mut Vec<Candidate>) {
    open_cell[room] = true;
    maze.mark_cell(room, "visited");
    for other in rooms_next_to(maze, room) {
        if !open_cell[other] {
            let wall = wall_between(room, other);
            maze.mark_cell(wall, "frontier");
            candidates.push(Candidate { wall, room: other });
        }
    }
}

/// Randomised Prim: keep every wall between the maze and the rock outside it, and open a random one.
/// Returns, for every cell, whether it has been carved open.
fn carve_by_prim(maze: &TracedGrid, prng: &mut Prng) -> Vec<bool> {
    let mut open_cell = vec![false; maze.size()];
    let mut candidates: Vec<Candidate> = Vec::new(); // every wall on the edge of the maze

    add_room(maze, maze.cell(1, 1), &mut open_cell, &mut candidates);
    while !candidates.is_empty() {
        let k = prng.next_int(candidates.len());
        let chosen = candidates.swap_remove(k); // remove entry k: move the last one into its place
        if open_cell[chosen.room] {
            maze.mark_cell(chosen.wall, "rejected"); // the room behind it has joined since: opening this would make a loop
        } else {
            open_cell[chosen.wall] = true;
            maze.mark_cell(chosen.wall, "visited");
            add_room(maze, chosen.room, &mut open_cell, &mut candidates);
        }
    }
    open_cell
}

/// Rooms with exactly one way out.
fn count_dead_ends(maze: &TracedGrid, open_cell: &[bool]) -> i64 {
    let mut dead_ends = 0;
    for r in (1..maze.rows() - 1).step_by(2) {
        for c in (1..maze.cols() - 1).step_by(2) {
            let mut exits = 0;
            for wall in [maze.cell(r - 1, c), maze.cell(r, c + 1), maze.cell(r + 1, c), maze.cell(r, c - 1)] {
                if open_cell[wall] {
                    exits += 1;
                }
            }
            if exits == 1 {
                dead_ends += 1;
            }
        }
    }
    dead_ends
}

pub fn run(input: &Json, t: &Tracer) {
    let maze = t.grid("maze", &input["grid"]);
    let mut prng = Prng::new(input["seed"].as_u64());
    let open_cell = if input["algorithm"].as_str() == "prim" {
        carve_by_prim(&maze, &mut prng)
    } else {
        carve_by_backtracking(&maze, t, &mut prng)
    };
    let rooms = (maze.rows() / 2) * (maze.cols() / 2);
    t.set("rooms", rooms);
    t.set("walls opened", open_cell.iter().filter(|&&open| open).count() - rooms);
    t.set("dead ends", count_dead_ends(&maze, &open_cell));
}
