//! STRIPS planning in the blocks world. A state is the set of facts that are true, such as
//! on(A,B) or clear(C). An action applies when its preconditions are all true, and then deletes
//! some facts and adds others. A breadth-first search forward from the start state finds a shortest
//! sequence of actions after which every goal fact is true.

use std::collections::{HashMap, VecDeque};

use algoviz::prelude::*;

const GOAL: usize = 0; // rows of the facts table
const STATE: usize = 1;
const TRUE: &str = "✓";

/// A set of facts as the bits of an integer.
fn mask(facts: &[usize]) -> i64 {
    let mut bits = 0;
    for &f in facts {
        bits |= 1 << f;
    }
    bits
}

struct Action {
    name: String,
    pre: Vec<usize>,
    add: Vec<usize>,
    del: Vec<usize>,
    pre_mask: i64,
    add_mask: i64,
    delete_mask: i64,
}

impl Action {
    fn new(name: String, pre: Vec<usize>, add: Vec<usize>, del: Vec<usize>) -> Action {
        let pre_mask = mask(&pre);
        let add_mask = mask(&add);
        let delete_mask = mask(&del);
        Action { name, pre, add, del, pre_mask, add_mask, delete_mask }
    }
}

/// The facts and actions of the blocks world for the given blocks, and a hand that holds one block.
struct BlocksWorld {
    blocks: Vec<String>,
    facts: Vec<String>,
    actions: Vec<Action>,
}

impl BlocksWorld {
    fn new(blocks: Vec<String>) -> BlocksWorld {
        let mut world = BlocksWorld { blocks, facts: Vec::new(), actions: Vec::new() };
        for x in &world.blocks {
            for y in &world.blocks {
                if x != y {
                    world.facts.push(format!("on({x},{y})"));
                }
            }
        }
        for kind in ["ontable", "clear", "holding"] {
            for x in &world.blocks {
                world.facts.push(format!("{kind}({x})"));
            }
        }
        world.facts.push("handempty".to_string());
        let hand = world.fact("handempty");
        let f = |name: String| world.fact(&name);
        let mut actions = Vec::new();
        for x in &world.blocks {
            actions.push(Action::new(
                format!("pickup({x})"),
                vec![f(format!("clear({x})")), f(format!("ontable({x})")), hand],
                vec![f(format!("holding({x})"))],
                vec![f(format!("ontable({x})")), f(format!("clear({x})")), hand],
            ));
        }
        for x in &world.blocks {
            actions.push(Action::new(
                format!("putdown({x})"),
                vec![f(format!("holding({x})"))],
                vec![f(format!("ontable({x})")), f(format!("clear({x})")), hand],
                vec![f(format!("holding({x})"))],
            ));
        }
        for x in &world.blocks {
            for y in &world.blocks {
                if x == y {
                    continue;
                }
                actions.push(Action::new(
                    format!("stack({x},{y})"),
                    vec![f(format!("holding({x})")), f(format!("clear({y})"))],
                    vec![f(format!("on({x},{y})")), f(format!("clear({x})")), hand],
                    vec![f(format!("holding({x})")), f(format!("clear({y})"))],
                ));
            }
        }
        for x in &world.blocks {
            for y in &world.blocks {
                if x == y {
                    continue;
                }
                actions.push(Action::new(
                    format!("unstack({x},{y})"),
                    vec![f(format!("on({x},{y})")), f(format!("clear({x})")), hand],
                    vec![f(format!("holding({x})")), f(format!("clear({y})"))],
                    vec![f(format!("on({x},{y})")), f(format!("clear({x})")), hand],
                ));
            }
        }
        world.actions = actions;
        world
    }

    fn fact(&self, name: &str) -> usize {
        self.facts.iter().position(|f| f == name).unwrap_or(self.facts.len())
    }

    /// Is the named fact true in `state`?
    fn holds(&self, state: i64, name: &str) -> bool {
        ((state >> self.fact(name)) & 1) != 0
    }

    /// The state of towers listed bottom to top, with the hand empty.
    #[allow(clippy::wrong_self_convention)]
    fn from_towers(&self, towers: &Json) -> i64 {
        let mut facts = vec![self.fact("handempty")];
        for tower in towers.as_array() {
            let height = tower.len();
            facts.push(self.fact(&format!("ontable({})", tower[0].as_str())));
            for k in 1..height {
                facts.push(self.fact(&format!("on({},{})", tower[k].as_str(), tower[k - 1].as_str())));
            }
            facts.push(self.fact(&format!("clear({})", tower[height - 1].as_str())));
        }
        mask(&facts)
    }

    /// A state as its towers, bottom to top, and the block in the hand in brackets: "AC (B)".
    fn describe(&self, state: i64) -> String {
        let mut towers = Vec::new();
        for x in &self.blocks {
            if !self.holds(state, &format!("ontable({x})")) {
                continue;
            }
            let mut tower = x.clone();
            let mut top = x.clone();
            loop {
                let mut above = String::new();
                for y in &self.blocks {
                    if *y != top && self.holds(state, &format!("on({y},{top})")) {
                        above = y.clone();
                        break;
                    }
                }
                if above.is_empty() {
                    break;
                }
                top = above;
                tower += &top;
            }
            towers.push(tower);
        }
        for x in &self.blocks {
            if self.holds(state, &format!("holding({x})")) {
                towers.push(format!("({x})"));
            }
        }
        towers.join(" ")
    }
}

struct Planner<'a> {
    world: &'a BlocksWorld,
    t: &'a Tracer,
    table: TracedGrid,
    tree: TracedNodes,
    shown: i64, // the state the table's state row shows
}

impl<'a> Planner<'a> {
    fn new(world: &'a BlocksWorld, t: &'a Tracer) -> Planner<'a> {
        let table = t.table("facts", &["goal", "state"], &world.facts);
        let tree = t.nodes("search", "tree");
        Planner { world, t, table, tree, shown: 0 }
    }

    /// Breadth-first search from `start` to a state containing every fact of `goal`.
    fn search(&mut self, start: i64, goal: i64) -> Vec<usize> {
        let count = self.world.facts.len();
        for f in 0..count {
            if (goal >> f) & 1 != 0 {
                self.table.set_text(GOAL, f, TRUE);
            }
        }
        let root = self.tree.create_labelled(0, &self.world.describe(start));
        self.tree.pointer("start", root);
        let mut views: HashMap<i64, Node> = HashMap::from([(start, root)]);
        let mut came_from: HashMap<i64, (i64, usize)> = HashMap::new();
        let mut frontier = VecDeque::from([start]);
        self.tree.mark(root, "frontier");
        let mut expanded = 0;
        while let Some(state) = frontier.pop_front() {
            let view = views[&state];
            self.tree.mark(view, "active");
            self.show(state);
            expanded += 1;
            self.t.set("expanded", expanded);
            if (state & goal) == goal {
                return self.plan(start, state, &came_from, &views);
            }
            for (a, action) in self.world.actions.iter().enumerate() {
                if (state & action.pre_mask) != action.pre_mask {
                    continue; // a precondition is false
                }
                let after = (state & !action.delete_mask) | action.add_mask;
                if views.contains_key(&after) {
                    continue; // reached already, by a plan no longer than this one
                }
                let child = self.tree.create_labelled(views.len(), &self.world.describe(after));
                self.tree.set_child(view, &action.name, child);
                self.tree.mark(child, "frontier");
                views.insert(after, child);
                came_from.insert(after, (state, a));
                frontier.push_back(after);
            }
            self.tree.mark(view, "visited");
        }
        self.t.note("Every reachable state has been expanded and none satisfies the goal: there is no plan");
        Vec::new()
    }

    /// Make the state row show `state`, changing only the facts that differ.
    fn show(&mut self, state: i64) {
        let count = self.world.facts.len();
        for f in 0..count {
            let now = (state >> f) & 1;
            let before = (self.shown >> f) & 1;
            if now != 0 && before == 0 {
                self.table.set_text(STATE, f, TRUE);
            } else if before != 0 && now == 0 {
                self.table.clear(STATE, f);
            }
        }
        self.shown = state;
    }

    /// Follow the search tree back from the goal state, then carry the plan out from the start.
    fn plan(
        &mut self,
        start: i64,
        end: i64,
        came_from: &HashMap<i64, (i64, usize)>,
        views: &HashMap<i64, Node>,
    ) -> Vec<usize> {
        let mut actions = Vec::new();
        let mut state = end;
        while state != start {
            self.tree.mark(views[&state], "path");
            let (before, action) = came_from[&state];
            actions.push(action);
            state = before;
        }
        self.tree.mark(views[&start], "path");
        actions.reverse();
        self.t.note(format!(
            "{} satisfies the goal: a plan of {} actions. Now carry it out",
            self.world.describe(end),
            actions.len()
        ));
        self.show(start);
        state = start;
        for &a in &actions {
            let action = &self.world.actions[a];
            self.t.set("action", action.name.as_str());
            for &f in &action.pre {
                self.table.get(STATE, f); // every precondition holds
            }
            for &f in &action.del {
                self.table.clear(STATE, f);
            }
            for &f in &action.add {
                self.table.set_text(STATE, f, TRUE);
            }
            state = (state & !action.delete_mask) | action.add_mask;
        }
        self.shown = state;
        self.t.set("action", Json::Null);
        actions
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "In the queue");
    t.legend("visited", "Expanded");
    t.legend("active", "Expanding");
    t.legend("path", "Plan");
    let blocks = input["blocks"].as_string_vec();
    let world = BlocksWorld::new(blocks);
    let goal_facts: Vec<usize> = input["goal"].as_array().iter().map(|name| world.fact(name.as_str())).collect();
    let mut planner = Planner::new(&world, t);
    planner.search(world.from_towers(&input["start"]), mask(&goal_facts));
}
