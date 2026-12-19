//! Constraint satisfaction: colour a map by backtracking, pruning with forward checking or AC-3.

use std::collections::VecDeque;

use algoviz::prelude::*;

/// The (region, colour) pairs one choice rules out.
type Removed = Vec<(usize, usize)>;

fn region_names(borders: &TracedGraph) -> Vec<String> {
    let mut names = Vec::new();
    for region in 0..borders.size() {
        names.push(borders.label(region).to_string());
    }
    names
}

fn colour_numbers(colours: usize) -> Vec<String> {
    let mut numbers = Vec::new();
    for c in 0..colours {
        numbers.push((c + 1).to_string());
    }
    numbers
}

/// Give every region one of the colours so that no two regions that share a border match.
struct MapColouring<'a> {
    t: &'a Tracer,
    borders: &'a TracedGraph,
    colours: usize, // how many colours there are; on screen they are numbered from 1
    mrv: bool,      // choose the region with the fewest colours left, not the first uncoloured one
    ac3: bool,      // after each choice run AC-3, not just forward checking
    neighbours: Vec<Vec<usize>>,
    colour: Vec<Option<usize>>, // the colour given to each region, or None
    // allowed[region][c]: can the region still take colour c, given the regions coloured so far?
    allowed: Vec<Vec<bool>>,
    domains: TracedGrid,
    backtracks: i64, // how many choices have been undone
}

impl<'a> MapColouring<'a> {
    fn new(borders: &'a TracedGraph, colours: usize, mrv: bool, ac3: bool, t: &'a Tracer) -> Self {
        let domains = t.table("domains", &region_names(borders), &colour_numbers(colours));
        let mut neighbours = vec![Vec::new(); borders.size()];
        for edge in borders.edges() {
            neighbours[edge.u].push(edge.v);
            neighbours[edge.v].push(edge.u);
        }
        t.set("backtracks", 0);
        MapColouring {
            t,
            borders,
            colours,
            mrv,
            ac3,
            neighbours,
            colour: vec![None; borders.size()],
            allowed: vec![vec![true; colours]; borders.size()],
            domains,
            backtracks: 0,
        }
    }

    /// Return the colour of every region, or an empty list if the map cannot be coloured.
    fn solve(&mut self) -> Vec<Option<usize>> {
        if self.assign() {
            self.t.note("Every region has a colour, and no border has the same colour on both sides");
            return self.colour.clone();
        }
        self.t.note(format!("Every choice has been tried: {} colours are not enough for this map", self.colours));
        Vec::new()
    }

    /// Colour one more region and then all the others. Return false if that cannot be done.
    fn assign(&mut self) -> bool {
        let Some(region) = self.choose() else {
            return true; // every region has its colour
        };
        self.t.enter("assign", &[("region", Json::from(self.borders.label(region)))]);
        self.borders.mark_node(region, "active");
        for c in 0..self.colours {
            if !self.allowed[region][c] {
                continue;
            }
            self.colour[region] = Some(c);
            self.domains.mark(region, c, "done");
            self.borders.set_value(region, (c + 1) as i64);
            self.borders.mark_node(region, "done");
            let mut removed = Removed::new(); // the (region, colour) pairs this choice rules out
            if self.propagate(region, &mut removed) && self.assign() {
                self.t.exit();
                return true;
            }
            // Backtrack: give back what the choice ruled out, and rule the choice itself out.
            for &(other, colour) in removed.iter().rev() {
                self.allowed[other][colour] = true;
                self.domains.mark(other, colour, "idle");
            }
            self.colour[region] = None;
            self.domains.mark(region, c, "rejected");
            self.borders.clear_value(region);
            self.borders.mark_node(region, "active");
            self.backtracks += 1;
            self.t.set("backtracks", self.backtracks);
        }
        for c in 0..self.colours {
            if self.allowed[region][c] {
                self.domains.mark(region, c, "idle"); // the row is exhausted: wipe it before going back up
            }
        }
        self.borders.mark_node(region, "idle");
        self.t.exit();
        false
    }

    /// The next region to colour, or None if none is left.
    fn choose(&self) -> Option<usize> {
        let mut best: Option<usize> = None;
        for region in 0..self.colour.len() {
            if self.colour[region].is_some() {
                continue;
            }
            match best {
                None => best = Some(region),
                Some(b) => {
                    if self.mrv && self.count(region) < self.count(b) {
                        best = Some(region);
                    }
                }
            }
        }
        best
    }

    /// How many colours the region can still take.
    fn count(&self, region: usize) -> usize {
        self.allowed[region].iter().filter(|&&allowed| allowed).count()
    }

    /// Rule out what the region's new colour makes impossible. False if some region is left with no colour.
    fn propagate(&mut self, region: usize, removed: &mut Removed) -> bool {
        if self.ac3 {
            return self.arc_consistency(region, removed);
        }
        self.forward_check(region, removed)
    }

    /// Take the region's colour away from its uncoloured neighbours.
    fn forward_check(&mut self, region: usize, removed: &mut Removed) -> bool {
        let c = self.colour[region].expect("the region has just been coloured");
        for k in 0..self.neighbours[region].len() {
            let other = self.neighbours[region][k];
            if self.colour[other].is_some() || !self.allowed[other][c] {
                continue;
            }
            self.borders.inspect(region, other);
            if !self.remove(other, c, removed) {
                return false;
            }
        }
        true
    }

    /// AC-3: keep taking away colours that a neighbour's only remaining colour rules out.
    fn arc_consistency(&mut self, region: usize, removed: &mut Removed) -> bool {
        // An arc (x, y) waits to be checked: does every colour of x leave y something to take?
        let mut queue: VecDeque<(usize, usize)> = VecDeque::new();
        for &other in &self.neighbours[region] {
            if self.colour[other].is_none() {
                queue.push_back((other, region));
            }
        }
        while let Some((x, y)) = queue.pop_front() {
            let Some(c) = self.only_colour(y) else {
                continue; // y has a choice: the arc is consistent
            };
            if !self.allowed[x][c] {
                continue; // x cannot be c anyway: the arc is consistent
            }
            self.borders.inspect(y, x);
            if !self.remove(x, c, removed) {
                return false;
            }
            if self.count(x) == 1 {
                let last = (self.only_colour(x).expect("one colour is left") + 1).to_string();
                self.t.note(format!(
                    "{} can only take colour {} now: its other neighbours must check again",
                    self.borders.label(x),
                    last
                ));
            }
            for &z in &self.neighbours[x] {
                if z != y && self.colour[z].is_none() {
                    queue.push_back((z, x)); // x has fewer colours now: its other neighbours must look again
                }
            }
        }
        true
    }

    /// The one colour the region can have, or None if it still has a choice.
    fn only_colour(&self, region: usize) -> Option<usize> {
        if self.colour[region].is_some() {
            return self.colour[region];
        }
        if self.count(region) != 1 {
            return None;
        }
        let mut c = 0;
        while !self.allowed[region][c] {
            c += 1;
        }
        Some(c)
    }

    /// Rule colour c out for a region. Return false if that leaves it with no colour at all.
    fn remove(&mut self, region: usize, c: usize, removed: &mut Removed) -> bool {
        self.allowed[region][c] = false;
        self.domains.mark(region, c, "rejected");
        removed.push((region, c));
        if self.count(region) > 0 {
            return true;
        }
        self.t.note(format!("{} has no colour left: this choice cannot be completed", self.borders.label(region)));
        false
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let borders = t.graph("map", &input["map"]);
    let mut problem =
        MapColouring::new(&borders, input["colours"].as_usize(), input["mrv"].as_bool(), input["ac3"].as_bool(), t);
    problem.solve();
}
