//! Ray tracing with a bounding-volume hierarchy, in two dimensions.
//!
//! A ray is cast from the eye through each point of a screen, and the question is always the same: which
//! shape does it hit first? Testing every shape for every ray is too slow. The hierarchy wraps the shapes
//! in boxes, and boxes in bigger boxes: a ray that misses a box cannot hit anything inside it, so one
//! cheap test rules out the whole subtree. The shapes here are circles and the boxes are upright
//! rectangles.

use algoviz::prelude::*;
use std::f64::consts::TAU;

const SIDES: i64 = 16; // a circle is drawn as a polygon of this many sides
const FAR: f64 = 1.0e30; // further than any ray travels

type Box2 = [f64; 4]; // x0, y0, x1, y1
type Circle = [f64; 3]; // centre x, centre y, radius

/// The square root by Newton's iteration, written out so that all four languages get the same digits.
/// In your own code, call the library's sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..60 {
        root = (root + value / root) / 2.0;
    }
    root
}

/// How far along the ray from (ox, oy) in direction (dx, dy) it enters the box, in units of the direction's
/// length; -1 if it misses. The slab test: the ray is inside the box while it is between the two vertical
/// sides and between the two horizontal sides at once.
fn enters_box(b: &Box2, ox: f64, oy: f64, dx: f64, dy: f64) -> f64 {
    let mut near = 0.0;
    let mut far = FAR;
    for axis in 0..2 {
        let low = b[axis];
        let high = b[axis + 2];
        let o = if axis == 0 { ox } else { oy };
        let d = if axis == 0 { dx } else { dy };
        if d == 0.0 {
            if o < low || o > high {
                return -1.0;
            }
        } else {
            let mut first = (low - o) / d;
            let mut second = (high - o) / d;
            if first > second {
                std::mem::swap(&mut first, &mut second);
            }
            if first > near {
                near = first;
            }
            if second < far {
                far = second;
            }
        }
        if near > far {
            return -1.0;
        }
    }
    near
}

/// How far along the ray it first meets the circle; -1 if it never does. The points of the ray at
/// distance t are on the circle where a quadratic in t is zero.
fn hits_circle(circle: &Circle, ox: f64, oy: f64, dx: f64, dy: f64) -> f64 {
    let fx = ox - circle[0];
    let fy = oy - circle[1];
    let a = dx * dx + dy * dy;
    let b = 2.0 * (fx * dx + fy * dy);
    let c = fx * fx + fy * fy - circle[2] * circle[2];
    let discriminant = b * b - 4.0 * a * c;
    if discriminant < 0.0 {
        return -1.0;
    }
    let root = square_root(discriminant);
    let mut t = (-b - root) / (2.0 * a);
    if t < 0.0 {
        t = (-b + root) / (2.0 * a); // the eye is inside the circle
    }
    if t >= 0.0 { t } else { -1.0 }
}

/// How far along the ray it leaves the picture, for drawing a ray that hits nothing.
fn leaves_at(world: &Box2, ox: f64, oy: f64, dx: f64, dy: f64) -> f64 {
    let mut far = FAR;
    for axis in 0..2 {
        let low = world[axis];
        let high = world[axis + 2];
        let o = if axis == 0 { ox } else { oy };
        let d = if axis == 0 { dx } else { dy };
        if d != 0.0 {
            let first = (low - o) / d;
            let mut second = (high - o) / d;
            if first > second {
                second = first;
            }
            if second < far {
                far = second;
            }
        }
    }
    if far < FAR { far } else { 0.0 }
}

/// A binary tree of boxes over the circles. Every leaf holds one circle.
struct Hierarchy {
    circles: Vec<Circle>,
    split: String,
    t: Tracer,
    nodes: TracedNodes,
    boxes: Vec<Box2>,         // by node number
    leaf: Vec<Option<usize>>, // the circle in a leaf; None for an inner node
    root: Option<Node>,
    box_tests: i64,
    circle_tests: i64,
    depth: i64, // boxes on the longest way down
}

impl Hierarchy {
    fn new(circles: &[Circle], split: &str, plane: &TracedPlane, t: &Tracer) -> Hierarchy {
        let mut h = Hierarchy {
            circles: circles.to_vec(),
            split: split.to_string(),
            t: t.clone(),
            nodes: t.nodes("hierarchy", "tree"),
            boxes: Vec::new(),
            leaf: Vec::new(),
            root: None,
            box_tests: 0,
            circle_tests: 0,
            depth: 0,
        };
        let all: Vec<usize> = (0..circles.len()).collect();
        h.root = Some(h.build(plane, &all, 1));
        h
    }

    /// The first circle the ray hits and how far along, or (None, -1). With `follow`, every test is shown.
    fn trace(&mut self, plane: &TracedPlane, ox: f64, oy: f64, dx: f64, dy: f64, follow: bool) -> (Option<usize>, f64) {
        let mut best: Option<usize> = None;
        let mut best_t = -1.0;
        let mut stack: Vec<Node> = vec![self.root.unwrap()];
        let mut marked: Vec<Node> = Vec::new();
        let mut told = false;
        while let Some(node) = stack.pop() {
            self.box_tests += 1;
            let entry = enters_box(&self.boxes[node.id()], ox, oy, dx, dy);
            let skip = entry < 0.0 || (best.is_some() && entry > best_t);
            if follow {
                marked.push(node);
                self.nodes.pointer("testing", node);
                if skip {
                    self.nodes.mark(node, "target");
                    self.draw_box(plane, node, "target");
                    if entry >= 0.0 && !told {
                        told = true;
                        self.t.note(format!(
                            "The ray enters this box only after its hit on circle {}: nothing inside can be nearer",
                            best.unwrap()
                        ));
                    }
                } else {
                    self.nodes.mark(node, "visited");
                    self.draw_box(plane, node, "visited");
                }
            }
            if skip {
                continue;
            }
            if let Some(circle) = self.leaf[node.id()] {
                self.circle_tests += 1;
                let hit = hits_circle(&self.circles[circle], ox, oy, dx, dy);
                if hit >= 0.0 && (best.is_none() || hit < best_t) {
                    best = Some(circle);
                    best_t = hit;
                    if follow {
                        self.nodes.mark(node, "done");
                    }
                }
                continue;
            }
            let left = self.nodes.children(node)[0];
            let right = self.nodes.children(node)[1];
            // Look first in the child whose box centre is nearer along the ray: a hit there may rule the other out.
            if self.along(left, ox, oy, dx, dy) <= self.along(right, ox, oy, dx, dy) {
                stack.push(right);
                stack.push(left);
            } else {
                stack.push(left);
                stack.push(right);
            }
        }
        if follow {
            self.nodes.drop("testing");
            self.t.set("boxes tested for the followed ray", marked.len());
            for &node in &marked {
                self.nodes.mark(node, "idle");
                self.draw_box(plane, node, "frontier");
            }
        }
        (best, best_t)
    }

    /// The smallest upright box round the given circles.
    fn bounds(&self, members: &[usize]) -> Box2 {
        let mut b: Box2 = [FAR, FAR, -FAR, -FAR];
        for &i in members {
            let c = &self.circles[i];
            b = [b[0].min(c[0] - c[2]), b[1].min(c[1] - c[2]), b[2].max(c[0] + c[2]), b[3].max(c[1] + c[2])];
        }
        b
    }

    fn draw_box(&self, plane: &TracedPlane, node: Node, state: &str) {
        let b = &self.boxes[node.id()];
        plane.path(
            &format!("box {}", node.id()),
            &[(b[0], b[1]), (b[2], b[1]), (b[2], b[3]), (b[0], b[3])],
            true,
            state,
        );
    }

    /// Box the given circles, then split them in two along the axis their centres spread furthest on.
    fn build(&mut self, plane: &TracedPlane, members: &[usize], level: i64) -> Node {
        if level > self.depth {
            self.depth = level;
        }
        let count = members.len();
        let node = if count == 1 {
            self.nodes.create_labelled(members[0], &format!("c{}", members[0]))
        } else {
            self.nodes.create_labelled(count, &count.to_string())
        };
        let b = self.bounds(members);
        self.boxes.push(b);
        self.leaf.push(if count == 1 { Some(members[0]) } else { None });
        self.draw_box(plane, node, "frontier");
        if count > 1 {
            let (mut x_low, mut x_high, mut y_low, mut y_high) = (FAR, -FAR, FAR, -FAR);
            for &i in members {
                let c = &self.circles[i];
                x_low = x_low.min(c[0]);
                x_high = x_high.max(c[0]);
                y_low = y_low.min(c[1]);
                y_high = y_high.max(c[1]);
            }
            let axis = if x_high - x_low >= y_high - y_low { 0 } else { 1 };
            let mut ordered = members.to_vec();
            ordered.sort_by(|&p, &q| {
                let at_p = self.circles[p][axis];
                let at_q = self.circles[q][axis];
                if at_p != at_q { at_p.partial_cmp(&at_q).unwrap() } else { p.cmp(&q) }
            });
            let mut cut = count / 2; // the median: half the circles on each side
            if self.split == "midpoint" {
                // cut space in half instead, whatever that does to the counts
                let low = self.circles[ordered[0]][axis];
                let high = self.circles[ordered[ordered.len() - 1]][axis];
                let middle = (low + high) / 2.0;
                let mut below = 0;
                for &i in &ordered {
                    if self.circles[i][axis] < middle {
                        below += 1;
                    }
                }
                if below > 0 && below < count {
                    cut = below;
                }
            }
            let first = ordered[..cut].to_vec();
            let second = ordered[cut..].to_vec();
            let left = self.build(plane, &first, level + 1);
            let right = self.build(plane, &second, level + 1);
            self.nodes.set_children(node, vec![left, right]);
        }
        node
    }

    /// How far along the ray's direction the centre of the node's box lies.
    fn along(&self, node: Node, ox: f64, oy: f64, dx: f64, dy: f64) -> f64 {
        let b = &self.boxes[node.id()];
        ((b[0] + b[2]) / 2.0 - ox) * dx + ((b[1] + b[3]) / 2.0 - oy) * dy
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Bounding box");
    t.legend("visited", "Box the ray enters");
    t.legend("target", "Box ruled out: subtree skipped");
    t.legend("done", "Circle hit");
    t.legend("path", "Ray");
    let mut circles: Vec<Circle> = Vec::new();
    for circle in input["circles"].as_array() {
        circles.push([circle[0].as_f64(), circle[1].as_f64(), circle[2].as_f64()]);
    }
    let mut plane = t.plane("scene", &input["plane"]);
    for (i, c) in circles.iter().enumerate() {
        let mut outline = Vec::new();
        for k in 0..SIDES {
            let x = c[0] + c[2] * fmath::cos(TAU * k as f64 / SIDES as f64);
            let y = c[1] + c[2] * fmath::sin(TAU * k as f64 / SIDES as f64);
            outline.push((x, y));
        }
        plane.path(&format!("circle {i}"), &outline, true, None);
    }
    let ox = input["eye"][0].as_f64();
    let oy = input["eye"][1].as_f64();
    plane.add_with(ox, oy, "eye", "diamond");
    let sx0 = input["screen"][0][0].as_f64();
    let sy0 = input["screen"][0][1].as_f64();
    let sx1 = input["screen"][1][0].as_f64();
    let sy1 = input["screen"][1][1].as_f64();
    plane.path("screen", &[(sx0, sy0), (sx1, sy1)], false, None);
    let mut hierarchy = Hierarchy::new(&circles, input["split"].as_str(), &plane, t);
    t.set("depth of the tree", hierarchy.depth);
    let rays = input["rays"].as_i64();
    let world: Box2 = [
        input["plane"]["x_min"].as_f64(),
        input["plane"]["y_min"].as_f64(),
        input["plane"]["x_max"].as_f64(),
        input["plane"]["y_max"].as_f64(),
    ];
    let chart = t.plot("tests", &["with the hierarchy", "one by one"], "ray", "tests");
    let followed = input["follow"].as_i64();
    let count = circles.len() as i64;
    if followed >= 0 {
        let dx = sx0 + (sx1 - sx0) * followed as f64 / (rays - 1) as f64 - ox;
        let dy = sy0 + (sy1 - sy0) * followed as f64 / (rays - 1) as f64 - oy;
        t.note(format!("Follow ray {followed} down the tree: test a box, and go inside only if the ray enters it"));
        let reach = leaves_at(&world, ox, oy, dx, dy);
        plane.path(&format!("ray {followed}"), &[(ox, oy), (ox + dx * reach, oy + dy * reach)], false, "path");
        hierarchy.trace(&plane, ox, oy, dx, dy, true);
        hierarchy.box_tests = 0; // this ray is traced again in its turn
        hierarchy.circle_tests = 0;
    }
    for ray in 0..rays {
        // one ray through each point of the screen
        let dx = sx0 + (sx1 - sx0) * ray as f64 / (rays - 1) as f64 - ox;
        let dy = sy0 + (sy1 - sy0) * ray as f64 / (rays - 1) as f64 - oy;
        let before = hierarchy.box_tests + hierarchy.circle_tests;
        let found = hierarchy.trace(&plane, ox, oy, dx, dy, false);
        let reach = if found.0.is_some() { found.1 } else { leaves_at(&world, ox, oy, dx, dy) };
        plane.path(&format!("ray {ray}"), &[(ox, oy), (ox + dx * reach, oy + dy * reach)], false, "path");
        if found.0.is_some() {
            plane.add(ox + dx * reach, oy + dy * reach);
        }
        chart.add("with the hierarchy", ray, hierarchy.box_tests + hierarchy.circle_tests - before);
        chart.add("one by one", ray, count);
        t.set("box tests", hierarchy.box_tests);
        t.set("circle tests", hierarchy.circle_tests);
        t.set("one by one would test", (ray + 1) * count);
    }
}
