//! The Gray-Scott model: two chemicals that react and diffuse, and spots or stripes that appear by themselves.
//!
//! Every cell of a grid holds amounts u and v of two chemicals. U is fed in at rate F; the reaction U + 2V -> 3V
//! turns U into V at rate u * v * v; V is removed at rate F + k. Both spread to the neighbouring cells, U twice as
//! fast as V. With dt = 1, each step computes, from the old grid,
//!
//!     u' = u + (Du * laplacian(u) - u * v * v + F * (1 - u))
//!     v' = v + (Dv * laplacian(v) + u * v * v - (F + k) * v)
//!
//! where the laplacian is the weighted sum of the eight cells around (0.2 for each side, 0.05 for each corner)
//! minus the cell itself. The grid wraps round at the edges. Small changes to F and k give spots that divide, worms,
//! or nothing at all.

use algoviz::prelude::*;

const SIDE: f64 = 0.2;
const CORNER: f64 = 0.05;
const DEAD: f64 = 0.01; // below this everywhere, v has died out

type Field = Vec<Vec<f64>>;

/// How much more of a chemical the cells around (r, c) hold than (r, c) itself, weighted.
fn laplacian(a: &Field, r: usize, c: usize) -> f64 {
    let n = a.len();
    let up = (r + n - 1) % n;
    let down = (r + 1) % n;
    let left = (c + n - 1) % n;
    let right = (c + 1) % n;
    let sides = a[up][c] + a[r][right] + a[down][c] + a[r][left];
    let corners = a[up][left] + a[up][right] + a[down][right] + a[down][left];
    SIDE * sides + CORNER * corners - a[r][c]
}

/// One time step for every cell at once. Returns the new u and v.
fn step(u: &Field, v: &Field, feed: f64, kill: f64, du: f64, dv: f64) -> (Field, Field) {
    let n = u.len();
    let mut new_u: Field = vec![vec![0.0; n]; n];
    let mut new_v = new_u.clone();
    for r in 0..n {
        for c in 0..n {
            let a = u[r][c];
            let b = v[r][c];
            let reaction = a * b * b;
            new_u[r][c] = a + (du * laplacian(u, r, c) - reaction + feed * (1.0 - a));
            new_v[r][c] = b + (dv * laplacian(v, r, c) + reaction - (feed + kill) * b);
        }
    }
    (new_u, new_v)
}

/// The sum over all cells, in reading order.
fn total(a: &Field) -> f64 {
    let mut s = 0.0;
    for row in a {
        for &x in row {
            s += x;
        }
    }
    s
}

/// The largest value in any cell.
fn largest(a: &Field) -> f64 {
    let mut m = a[0][0];
    for row in a {
        for &x in row {
            if x > m {
                m = x;
            }
        }
    }
    m
}

/// Colour the plane with v (row 0 of the grid along the top) and chart its average.
fn show(plane: &TracedPlane, chart: &TracedPlot, t: &Tracer, v: &Field, steps: i64) {
    let n = v.len();
    t.set("step", steps);
    plane.set_field(n, n, |x, y| v[n - 1 - y as usize][x as usize], false);
    chart.add("average v", steps, total(v) / (n * n) as f64);
}

/// Run `steps` steps, showing the grid every `show_every` of them, and stop early if v dies out. Returns v.
#[allow(clippy::too_many_arguments)]
fn gray_scott(
    plane: &TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    mut u: Field,
    mut v: Field,
    feed: f64,
    kill: f64,
    du: f64,
    dv: f64,
    steps: i64,
    show_every: i64,
) -> Field {
    show(plane, chart, t, &v, 0);
    for s in 1..=steps {
        (u, v) = step(&u, &v, feed, kill, du, dv);
        if s % show_every == 0 || s == steps {
            show(plane, chart, t, &v, s);
            if largest(&v) < DEAD {
                t.note("v is below 0.01 in every cell: the reaction has died out, and the grid will end up uniform.");
                break;
            }
        }
    }
    v
}

pub fn run(input: &Json, t: &Tracer) {
    let n = input["size"].as_usize();
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let mut u: Field = vec![vec![1.0; n]; n];
    let mut v: Field = vec![vec![0.0; n]; n];
    let drops = input["drops"].as_i64();
    for _ in 0..drops {
        let top = prng.next_int(n);
        let left = prng.next_int(n);
        for r in top..top + 3 {
            for c in left..left + 3 {
                u[r % n][c % n] = 0.5;
                v[r % n][c % n] = 0.5;
            }
        }
    }
    let plane = t.plane(
        "v",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(n - 1)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(n - 1)),
        ]),
    );
    let chart = t.plot("reaction", &["average v"], "step", "v");
    let feed = input["feed"].as_f64();
    let kill = input["kill"].as_f64();
    t.set("F", feed);
    t.set("k", kill);
    gray_scott(
        &plane,
        &chart,
        t,
        u,
        v,
        feed,
        kill,
        input["du"].as_f64(),
        input["dv"].as_f64(),
        input["steps"].as_i64(),
        input["show_every"].as_i64(),
    );
}
