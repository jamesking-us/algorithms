//! Edge detection (Canny) and the Hough transform on a small grey image.
//!
//! Canny: blur the image a little, so that single noisy pixels do not look like edges; measure the gradient
//! at every pixel with the Sobel filters; keep only pixels whose gradient is at least as strong as both
//! neighbours across the edge (non-maximum suppression), which thins every edge to one pixel; then call a
//! pixel strong above the high threshold and weak above the low one, and keep a weak pixel only if a chain of
//! weak pixels joins it to a strong one (hysteresis). Hough: every edge pixel votes for each line through it,
//! written as x cos(theta) + y sin(theta) = rho; lines that many pixels lie on collect many votes.

use algoviz::prelude::*;
use std::collections::VecDeque;
use std::sync::LazyLock;

type Image = Vec<Vec<f64>>;
type Kernel = [[i64; 3]; 3];

const GAUSS: Kernel = [[1, 2, 1], [2, 4, 2], [1, 2, 1]]; // weights out of 16
const SOBEL_X: Kernel = [[-1, 0, 1], [-2, 0, 2], [-1, 0, 1]];
const SOBEL_Y: Kernel = [[-1, -2, -1], [0, 0, 0], [1, 2, 1]];
const TAN_22_5: f64 = 0.41421356237309503; // tan(22.5 degrees): below this slope the gradient counts as horizontal
const TAN_67_5: f64 = 2.414213562373095; // tan(67.5 degrees): above this it counts as vertical
const ANGLES: i64 = 12; // theta = 0, 15, ..., 165 degrees
const STEP: i64 = 15;
const SHARP: i64 = 3; // field samples along each side of a pixel, so that pixels show as blocks

fn table(sine: bool) -> Vec<f64> {
    let mut out = Vec::new();
    for k in 0..ANGLES {
        let angle = k as f64 * fmath::PI / ANGLES as f64;
        out.push(if sine { fmath::sin(angle) } else { fmath::cos(angle) });
    }
    out
}

static COS: LazyLock<Vec<f64>> = LazyLock::new(|| table(false));
static SIN: LazyLock<Vec<f64>> = LazyLock::new(|| table(true));

fn at(a: &Image, r: i64, c: i64) -> f64 {
    a[r as usize][c as usize]
}

/// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut r = if x > 1.0 { x } else { 1.0 };
    loop {
        let next = 0.5 * (r + x / r);
        if next >= r {
            return r;
        }
        r = next;
    }
}

/// A value that is never negative, rounded to one decimal place for display.
fn tenths(value: f64) -> f64 {
    (value * 10.0 + 0.5) as i64 as f64 / 10.0
}

/// The image filtered with a 3x3 kernel, divided by scale. The outermost pixels are copied (blur) or 0.
fn filtered(image: &Image, kernel: &Kernel, scale: f64) -> Image {
    let h = image.len() as i64;
    let w = image[0].len() as i64;
    let mut out: Image = vec![vec![0.0; w as usize]; h as usize];
    for r in 0..h {
        for c in 0..w {
            out[r as usize][c as usize] = if scale > 1.0 { at(image, r, c) } else { 0.0 };
        }
    }
    for r in 1..h - 1 {
        for c in 1..w - 1 {
            let mut total = 0.0;
            for i in 0..3 {
                for j in 0..3 {
                    total += kernel[i as usize][j as usize] as f64 * at(image, r - 1 + i, c - 1 + j);
                }
            }
            out[r as usize][c as usize] = total / scale;
        }
    }
    out
}

/// The step (dr, dc) to the neighbour across the edge, along the gradient, rounded to one of four directions.
fn across(gx: f64, gy: f64) -> (i64, i64) {
    let ax = gx.abs();
    let ay = gy.abs();
    if ay <= TAN_22_5 * ax {
        return (0, 1); // the gradient runs left to right: the edge is vertical
    }
    if ay >= TAN_67_5 * ax {
        return (1, 0); // the gradient runs up and down: the edge is horizontal
    }
    if gx * gy > 0.0 { (1, 1) } else { (1, -1) }
}

/// Non-maximum suppression: keep a pixel only where its gradient is at least as strong as both neighbours
/// across the edge (strictly stronger than the one before, so that a two-pixel ridge keeps one pixel).
fn thin(magnitude: &Image, gx: &Image, gy: &Image) -> Image {
    let h = magnitude.len() as i64;
    let w = magnitude[0].len() as i64;
    let mut out: Image = vec![vec![0.0; w as usize]; h as usize];
    for r in 1..h - 1 {
        for c in 1..w - 1 {
            let (dr, dc) = across(at(gx, r, c), at(gy, r, c));
            let m = at(magnitude, r, c);
            if m > at(magnitude, r - dr, c - dc) && m >= at(magnitude, r + dr, c + dc) {
                out[r as usize][c as usize] = m;
            }
        }
    }
    out
}

/// Find strong and weak pixels and keep the weak ones joined to a strong one. Returns the edge pixels.
fn hysteresis(picture: &mut TracedPlane, thinned: &Image, low: f64, high: f64, t: &Tracer) -> Vec<(i64, i64)> {
    let h = thinned.len() as i64;
    let w = thinned[0].len() as i64;
    let mut point: Vec<Vec<Option<usize>>> = vec![vec![None; w as usize]; h as usize];
    let mut strong = Vec::new();
    let mut weak = Vec::new();
    for r in 0..h {
        for c in 0..w {
            if at(thinned, r, c) >= low {
                let p = picture.add(c, h - 1 - r);
                point[r as usize][c as usize] = Some(p);
                if at(thinned, r, c) >= high {
                    strong.push(p);
                } else {
                    weak.push(p);
                }
            }
        }
    }
    picture.mark_all(&strong, "done");
    picture.mark_all(&weak, "frontier");
    t.set("strong", strong.len());
    t.set("weak", weak.len());
    t.note("Keep each weak pixel that a chain of weak pixels joins to a strong one");
    let mut kept: Vec<Vec<bool>> = vec![vec![false; w as usize]; h as usize];
    let mut queue: VecDeque<(i64, i64)> = VecDeque::new();
    for r in 0..h {
        for c in 0..w {
            kept[r as usize][c as usize] = at(thinned, r, c) >= high;
            if at(thinned, r, c) >= high {
                queue.push_back((r, c));
            }
        }
    }
    while let Some((r, c)) = queue.pop_front() {
        for dr in -1..=1 {
            for dc in -1..=1 {
                let nr = r + dr;
                let nc = c + dc;
                if nr < 0 || nr >= h || nc < 0 || nc >= w {
                    continue;
                }
                let (ur, uc) = (nr as usize, nc as usize);
                if let Some(p) = point[ur][uc]
                    && !kept[ur][uc]
                {
                    kept[ur][uc] = true;
                    picture.mark(p, "done");
                    queue.push_back((nr, nc));
                }
            }
        }
    }
    let mut lonely = Vec::new();
    let mut edges = Vec::new();
    for r in 0..h {
        for c in 0..w {
            let (ur, uc) = (r as usize, c as usize);
            let Some(p) = point[ur][uc] else { continue };
            if kept[ur][uc] {
                edges.push((r, c));
            } else {
                lonely.push(p);
            }
        }
    }
    if !lonely.is_empty() {
        picture.mark_all(&lonely, "rejected");
        picture.remove_all(&lonely);
    }
    t.set("edge pixels", strong.len() + weak.len() - lonely.len());
    edges
}

/// The smallest whole number at least as large as the image's diagonal: no rho is larger.
fn reach(h: i64, w: i64) -> i64 {
    let mut d = 0;
    while d * d < (w - 1) * (w - 1) + (h - 1) * (h - 1) {
        d += 1;
    }
    d
}

type Votes = Vec<Vec<i64>>;

/// Every edge pixel votes once for each angle. Returns the accumulator, indexed [angle][rho + w - 1].
fn hough(votes: &TracedPlane, edges: &[(i64, i64)], h: i64, w: i64, t: &Tracer) -> Votes {
    let lowest = 1 - w; // x cos(theta) + y sin(theta) is never below -(w - 1), since sin(theta) >= 0
    let bins = reach(h, w) - lowest + 1;
    let mut acc: Votes = vec![vec![0; bins as usize]; ANGLES as usize];
    for (n, &(r, c)) in edges.iter().enumerate() {
        let x = c as f64;
        let y = (h - 1 - r) as f64;
        for k in 0..ANGLES as usize {
            let rho = x * COS[k] + y * SIN[k];
            acc[k][((rho + 0.5).floor() as i64 - lowest) as usize] += 1;
        }
        if n + 1 == edges.len() || edges[n + 1].0 != r {
            // show the votes after each row of the image
            votes.set_field_scaled(
                ANGLES,
                bins,
                |a, p| acc[((a + 0.5) as i64 / STEP) as usize][(p - lowest as f64 + 0.5) as i64 as usize] as f64,
                false,
                0,
                h,
            );
            t.set("votes cast", (n as i64 + 1) * ANGLES);
        }
    }
    acc
}

/// Up to `count` (angle, rho bin) cells with the most votes, at least `least`, none next to one already taken
/// (the angle wraps round). Ties go to the smaller angle, then the smaller rho.
fn strongest(acc: &Votes, count: i64, least: i64) -> Vec<(i64, i64)> {
    let mut taken: Vec<(i64, i64)> = Vec::new();
    for _ in 0..count {
        let mut pick: Option<(i64, i64)> = None;
        let mut most = least - 1;
        for k in 0..ANGLES {
            let row = &acc[k as usize];
            for b in 0..row.len() as i64 {
                let mut near = false;
                for &(tk, tb) in &taken {
                    let dk = (k - tk + ANGLES) % ANGLES;
                    if (dk <= 1 || dk == ANGLES - 1) && (b - tb).abs() <= 1 {
                        near = true;
                    }
                }
                if row[b as usize] > most && !near {
                    pick = Some((k, b));
                    most = row[b as usize];
                }
            }
        }
        let Some(pick) = pick else { break };
        taken.push(pick);
    }
    taken
}

/// Colour the picture with a, row 0 along the top, each pixel a square block, to one decimal place.
fn show(picture: &TracedPlane, a: &Image, h: i64, w: i64, hi: f64) {
    picture.set_field_scaled(
        SHARP * w,
        SHARP * h,
        |x, y| tenths(at(a, h - 1 - (h - 1).min((y + 0.5) as i64), (w - 1).min((x + 0.5) as i64))),
        false,
        0,
        hi,
    );
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Edge");
    t.legend("frontier", "Weak, not yet joined");
    t.legend("rejected", "Weak, alone");
    t.legend("target", "Line found");
    let mut image: Image = Vec::new();
    for row in input["image"].as_array() {
        image.push(row.as_f64_vec());
    }
    let h = image.len() as i64;
    let w = image[0].len() as i64;
    if input.contains("noise") && input["noise"].as_i64() > 0 {
        let mut prng = Prng::new(input["seed"].as_u64());
        let spread = input["noise"].as_i64();
        for r in 0..h as usize {
            for c in 0..w as usize {
                let draw = prng.next_int(2 * spread + 1);
                let shaken = image[r][c] + draw as f64 - spread as f64;
                image[r][c] = 9.min(0.max(shaken as i64)) as f64;
            }
        }
    }
    let mut picture = t.plane(
        "picture",
        &Json::object(vec![
            ("x_min", Json::from(-0.5)),
            ("x_max", Json::from(w as f64 - 0.5)),
            ("y_min", Json::from(-0.5)),
            ("y_max", Json::from(h as f64 - 0.5)),
        ]),
    );
    let mut votes = t.plane(
        "votes",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from((ANGLES - 1) * STEP)),
            ("y_min", Json::from(1 - w)),
            ("y_max", Json::from(reach(h, w))),
            ("x_label", Json::from("theta (degrees)")),
            ("y_label", Json::from("rho")),
        ]),
    );

    show(&picture, &image, h, w, 9.0);
    t.note("Blur with weights 1 2 1 / 2 4 2 / 1 2 1, out of 16, so that single noisy pixels count for less");
    let blurred = filtered(&image, &GAUSS, 16.0);
    show(&picture, &blurred, h, w, 9.0);
    let gx = filtered(&blurred, &SOBEL_X, 1.0);
    let gy = filtered(&blurred, &SOBEL_Y, 1.0);
    let mut magnitude: Image = vec![vec![0.0; w as usize]; h as usize];
    for r in 0..h {
        for c in 0..w {
            let sx = at(&gx, r, c) * at(&gx, r, c);
            let sy = at(&gy, r, c) * at(&gy, r, c);
            magnitude[r as usize][c as usize] = square_root(sx + sy);
        }
    }
    t.note("Sobel: the gradient's strength at each pixel");
    show(&picture, &magnitude, h, w, 36.0);
    t.note("Keep only pixels at least as strong as both neighbours across the edge");
    let thinned = thin(&magnitude, &gx, &gy);
    show(&picture, &thinned, h, w, 36.0);
    let low = input["low"].as_i64();
    let high = input["high"].as_i64();
    t.set("low", low);
    t.set("high", high);
    let edges = hysteresis(&mut picture, &thinned, low as f64, high as f64, t);
    show(&picture, &image, h, w, 9.0);

    t.note("Hough: each edge pixel votes for every line through it, one per angle");
    let acc = hough(&votes, &edges, h, w, t);
    for (k, b) in strongest(&acc, input["lines"].as_i64(), input["votes"].as_i64()) {
        let rho = b + 1 - w;
        let cosine = COS[k as usize];
        let sine = SIN[k as usize];
        let found = votes.add_with(k * STEP, rho, format!("{} votes", acc[k as usize][b as usize]).as_str(), "diamond");
        votes.mark(found, "target");
        let rho = rho as f64;
        let (wf, hf) = (w as f64, h as f64);
        let ends = if sine.abs() >= cosine.abs() {
            // closer to horizontal: run across from left to right
            [(-0.5, (rho + 0.5 * cosine) / sine), (wf - 0.5, (rho - (wf - 0.5) * cosine) / sine)]
        } else {
            [((rho + 0.5 * sine) / cosine, -0.5), ((rho - (hf - 0.5) * sine) / cosine, hf - 0.5)]
        };
        picture.path(&format!("theta {}, rho {}", k * STEP, b + 1 - w), &ends, false, "target");
    }
}
