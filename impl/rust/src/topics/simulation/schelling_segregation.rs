//! Schelling's segregation model: mild preferences of individuals add up to a sharply divided town.
//!
//! Agents of two groups live on a grid with some empty cells. An agent is content if at least a given share of its
//! occupied neighbours (the up to eight cells around it) belong to its own group, and an agent with no neighbours is
//! content. In every round each agent that is not content moves to an empty cell chosen at random. Rounds go on until
//! everyone is content or the rounds run out. Even agents who would happily be in a minority end up in large
//! single-group neighbourhoods.

use algoviz::prelude::*;

const EMPTY: i64 = 0;
const AROUND: [(i64, i64); 8] = [(-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1)];

type Town = Vec<Vec<i64>>;

/// The mark of each group.
fn state(group: i64) -> &'static str {
    if group == 1 { "visited" } else { "active" }
}

/// How many of the occupied cells around (r, c) hold the same group as (r, c), and how many are occupied.
fn neighbours(town: &Town, r: usize, c: usize) -> (i64, i64) {
    let n = town.len() as i64;
    let mut same = 0;
    let mut occupied = 0;
    for (dr, dc) in AROUND {
        let nr = r as i64 + dr;
        let nc = c as i64 + dc;
        if nr >= 0 && nr < n && nc >= 0 && nc < n && town[nr as usize][nc as usize] != EMPTY {
            occupied += 1;
            if town[nr as usize][nc as usize] == town[r][c] {
                same += 1;
            }
        }
    }
    (same, occupied)
}

/// At least `similar` percent of the agent's neighbours are like it (in whole numbers: no rounding).
fn content(town: &Town, r: usize, c: usize, similar: i64) -> bool {
    let (same, occupied) = neighbours(town, r, c);
    same * 100 >= similar * occupied
}

/// The percentage of all agents' neighbours that belong to the agent's own group.
fn similarity(town: &Town) -> f64 {
    let n = town.len();
    let mut same_total = 0;
    let mut occupied_total = 0;
    for r in 0..n {
        for c in 0..n {
            if town[r][c] != EMPTY {
                let (same, occupied) = neighbours(town, r, c);
                same_total += same;
                occupied_total += occupied;
            }
        }
    }
    if occupied_total > 0 { 100.0 * same_total as f64 / occupied_total as f64 } else { 100.0 }
}

/// Visit the agents in reading order, as they stood when the round began; move each one that is not content to a
/// random empty cell. Returns the number of moves.
fn one_round(grid: &TracedGrid, town: &mut Town, similar: i64, prng: &mut Prng) -> i64 {
    let n = town.len();
    let mut agents = Vec::new();
    for r in 0..n {
        for c in 0..n {
            if town[r][c] != EMPTY {
                agents.push((r, c));
            }
        }
    }
    let mut moves = 0;
    for (r, c) in agents {
        if content(town, r, c, similar) {
            continue;
        }
        let mut empties = Vec::new();
        for er in 0..n {
            for ec in 0..n {
                if town[er][ec] == EMPTY {
                    empties.push((er, ec));
                }
            }
        }
        let (er, ec) = empties[prng.next_int(empties.len())];
        let group = town[r][c];
        grid.mark(r, c, "target");
        town[er][ec] = group;
        town[r][c] = EMPTY;
        grid.mark(r, c, "idle");
        grid.mark(er, ec, state(group));
        moves += 1;
    }
    moves
}

/// Run rounds until nobody moves or `rounds` have passed. Returns the number of rounds that had moves.
fn schelling(
    grid: &TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    town: &mut Town,
    similar: i64,
    rounds: i64,
    prng: &mut Prng,
) -> i64 {
    let mut agents = 0;
    for row in town.iter() {
        for &cell in row {
            agents += if cell != EMPTY { 1 } else { 0 };
        }
    }
    chart.add("similar neighbours", 0, similarity(town));
    for number in 1..=rounds {
        t.set("round", number);
        let moves = one_round(grid, town, similar, prng);
        chart.add("similar neighbours", number, similarity(town));
        chart.add("agents moving", number, if agents > 0 { 100.0 * moves as f64 / agents as f64 } else { 0.0 });
        if moves == 0 {
            t.note("Every agent is content: nobody moves any more.");
            return number - 1;
        }
    }
    rounds
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Blue group");
    t.legend("active", "Orange group");
    t.legend("target", "Not content: moving");
    let n = input["size"].as_usize();
    let blue = input["blue"].as_usize();
    let orange = input["orange"].as_usize();
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let mut cells = vec![1i64; blue];
    cells.extend(std::iter::repeat_n(2, orange));
    cells.extend(std::iter::repeat_n(EMPTY, n * n - blue - orange));
    prng.shuffle(&mut cells);
    let mut town: Town = Vec::new();
    for r in 0..n {
        town.push(cells[r * n..(r + 1) * n].to_vec());
    }
    let mut lines = Vec::new();
    for _ in 0..n {
        lines.push(Json::from(".".repeat(n)));
    }
    let grid = t.grid("town", &Json::object(vec![("cells", Json::Array(lines))]));
    for r in 0..n {
        for c in 0..n {
            if town[r][c] != EMPTY {
                grid.mark(r, c, state(town[r][c]));
            }
        }
    }
    let chart = t.plot("segregation", &["similar neighbours", "agents moving"], "round", "percent");
    let similar = input["similar"].as_i64();
    t.set("wants alike (%)", similar);
    schelling(&grid, &chart, t, &mut town, similar, input["rounds"].as_i64(), &mut prng);
}
