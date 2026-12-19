//! Value iteration: find how much every cell of a grid world is worth by repeating one local update.

use algoviz::prelude::*;

/// A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers.
fn hundredths(value: f64) -> i64 {
    if value < 0.0 {
        return -((-value * 100.0 + 0.5) as i64);
    }
    (value * 100.0 + 0.5) as i64
}

/// The rewards of the world: the two exits, what a move earns, and how much a step later is worth now.
struct Rewards {
    goal: usize,
    pit: usize,
    step_reward: f64,
    discount: f64,
}

/// Apply the Bellman update once to every cell, in place. Returns the largest change it made.
fn sweep(world: &mut TracedGrid, values: &mut [f64], rewards: &Rewards) -> f64 {
    let mut largest = 0.0;
    for cell in 0..world.size() {
        if cell == rewards.goal || cell == rewards.pit || world.is_wall(world.row(cell), world.col(cell)) {
            continue; // the values of the two exits are given, and a wall has none
        }
        world.mark_cell(cell, "active");
        let mut moves = 0;
        let mut best = 0.0;
        for neighbour in world.neighbors(cell) {
            // A move earns the step reward now and the neighbour's value, discounted, from then on.
            let worth = rewards.step_reward + rewards.discount * values[neighbour];
            if moves == 0 || worth > best {
                best = worth;
            }
            moves += 1;
        }
        if moves > 0 {
            let mut change = best - values[cell];
            if change < 0.0 {
                change = -change;
            }
            if change > largest {
                largest = change;
            }
            values[cell] = best;
            world.set_cell(cell, hundredths(best));
        }
        world.mark_cell(cell, "idle");
    }
    largest
}

/// Return the value of every cell: the best total of discounted rewards that can be collected from it.
///
/// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Moves
/// always succeed. The first sweep is shown cell by cell, later ones only by their results.
fn value_iteration(world: &mut TracedGrid, rewards: &Rewards, tolerance: f64, max_sweeps: i64, t: &Tracer) -> Vec<f64> {
    let chart = t.plot("change", &["largest change"], "sweep", "largest change");
    let mut values = vec![0.0; world.size()];
    values[rewards.goal] = 1.0;
    world.set_cell(rewards.goal, 100);
    world.mark_cell(rewards.goal, "target");
    values[rewards.pit] = -1.0;
    world.set_cell(rewards.pit, -100);
    world.mark_cell(rewards.pit, "rejected");

    let mut sweeps = 0;
    loop {
        let before = values.clone();
        let change = sweep(world, &mut values, rewards);
        sweeps += 1;
        if sweeps > 1 {
            t.resume();
            for cell in 0..world.size() {
                if hundredths(values[cell]) != hundredths(before[cell]) {
                    world.set_cell(cell, hundredths(values[cell])); // what the sweep changed, unrecorded
                }
            }
        }
        t.set("sweep", sweeps);
        chart.add("largest change", sweeps, change);
        if change < tolerance {
            t.note(format!("The largest change is below the tolerance: the values have settled after {sweeps} sweeps"));
            break;
        }
        if sweeps == max_sweeps {
            t.note(format!("Stopped at the limit of {max_sweeps} sweeps: the values were still changing"));
            break;
        }
        if sweeps == 1 {
            t.note("Later sweeps repeat exactly these steps. From here on only the result of each sweep is shown");
        }
        t.pause(); // the next sweep runs, but its steps are not recorded
    }
    values
}

/// Follow the best move from the start until the game ends. Returns the cells passed through.
fn greedy_path(world: &TracedGrid, values: &[f64], start: usize, rewards: &Rewards, t: &Tracer) -> Vec<usize> {
    let mut path = vec![start];
    let mut on_path = vec![false; world.size()];
    let mut cell = start;
    while cell != rewards.goal && cell != rewards.pit {
        on_path[cell] = true;
        world.mark_cell(cell, "path");
        let mut best: Option<usize> = None;
        for neighbour in world.neighbors(cell) {
            // Every move earns the same step reward, so the best move is to the most valuable neighbour.
            if best.is_none_or(|b| values[neighbour] > values[b]) {
                best = Some(neighbour);
            }
        }
        match best {
            Some(b) if !on_path[b] => cell = b,
            _ => {
                t.note(
                    "The best moves from the start go round in a circle: nothing makes an exit better than wandering",
                );
                return path;
            }
        }
        path.push(cell);
    }
    let steps = (path.len() - 1).to_string();
    if cell == rewards.goal {
        t.note(format!("The best moves from the start reach the goal in {steps} steps"));
    } else {
        t.note(format!("The best moves from the start end in the pit after {steps} steps: every other way costs more"));
    }
    path
}

fn cell_at(world: &TracedGrid, position: &Json) -> usize {
    world.cell(position[0].as_i64(), position[1].as_i64())
}

pub fn run(input: &Json, t: &Tracer) {
    let mut world = t.grid("world", &input["world"]);
    let start = cell_at(&world, &input["start"]);
    let rewards = Rewards {
        goal: cell_at(&world, &input["goal"]),
        pit: cell_at(&world, &input["pit"]),
        step_reward: input["step_reward"].as_f64(),
        discount: input["discount"].as_f64(),
    };
    let values = value_iteration(&mut world, &rewards, input["tolerance"].as_f64(), input["max_sweeps"].as_i64(), t);
    greedy_path(&world, &values, start, &rewards, t);
}
