//! Verlet integration: step a simulation forward from the last two positions instead of position and velocity.
//!
//! Newton's law gives each particle an acceleration a(x). Verlet's rule finds the next position from the current
//! one and the one before: x_next = 2x - x_prev + a(x) dt^2. Velocities are never stored; when they are wanted,
//! they come from positions: (x_next - x_prev) / (2 dt). The rule is time-reversible and keeps the energy of a
//! spring or orbit from drifting, where forward Euler (x += v dt, v += a dt) gains energy every step. Because it
//! works on positions, constraints are easy: move the particles back to where they should be, and the velocities
//! follow.

use algoviz::prelude::*;

type Points = Vec<(f64, f64)>;

fn zip(xs: &[f64], ys: &[f64]) -> Points {
    let mut points = Vec::new();
    for i in 0..xs.len() {
        points.push((xs[i], ys[i]));
    }
    points
}

/// A particle on a spring to the origin (acceleration -x), stepped by forward Euler and by Verlet side by side.
/// The energy is half the speed squared plus half the distance squared.
#[allow(clippy::too_many_arguments)]
fn oscillator(plane: &mut TracedPlane, chart: &TracedPlot, x0: f64, y0: f64, vx0: f64, vy0: f64, dt: f64, steps: i64) {
    let mut ex = x0; // Euler keeps position and velocity
    let mut ey = y0;
    let mut evx = vx0;
    let mut evy = vy0;
    let euler = plane.add_with(ex, ey, "Euler", "dot");
    plane.mark(euler, "active");
    plane.path("Euler path", &[(ex, ey)], false, "active");
    chart.add("Euler", 0, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
    let mut x = x0; // Verlet keeps this position and the one before, found by a Taylor step back in time
    let mut y = y0;
    let mut px = x - vx0 * dt + 0.5 * -x * dt * dt;
    let mut py = y - vy0 * dt + 0.5 * -y * dt * dt;
    let verlet = plane.add_with(x, y, "Verlet", "dot");
    plane.mark(verlet, "tree");
    plane.path("Verlet path", &[(x, y)], false, "tree");
    for step in 1..=steps {
        let mut ax = -ex; // forward Euler: move with the old velocity, then update it with the old force
        let mut ay = -ey;
        ex += evx * dt;
        ey += evy * dt;
        evx += ax * dt;
        evy += ay * dt;
        plane.move_to(euler, ex, ey);
        plane.extend("Euler path", ex, ey);
        chart.add("Euler", step, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
        ax = -x; // Verlet
        ay = -y;
        let nx = 2.0 * x - px + ax * dt * dt;
        let ny = 2.0 * y - py + ay * dt * dt;
        let vx = (nx - px) / (2.0 * dt); // the velocity at the current position, from its neighbours in time
        let vy = (ny - py) / (2.0 * dt);
        chart.add("Verlet", step - 1, 0.5 * (vx * vx + vy * vy) + 0.5 * (x * x + y * y));
        px = x;
        py = y;
        x = nx;
        y = ny;
        plane.move_to(verlet, x, y);
        plane.extend("Verlet path", x, y);
    }
}

/// Acceleration of every particle: springs of rest length 0 to each neighbour, and gravity.
fn chain_forces(xs: &[f64], ys: &[f64], stiffness: f64, gravity: f64) -> (Vec<f64>, Vec<f64>) {
    let n = xs.len();
    let mut ax = vec![0.0; n];
    let mut ay = vec![-gravity; n];
    for i in 0..n.saturating_sub(1) {
        let fx = stiffness * (xs[i + 1] - xs[i]);
        let fy = stiffness * (ys[i + 1] - ys[i]);
        ax[i] += fx;
        ay[i] += fy;
        ax[i + 1] -= fx;
        ay[i + 1] -= fy;
    }
    (ax, ay)
}

/// Energy stored in the springs plus height energy of every particle.
fn chain_potential(xs: &[f64], ys: &[f64], stiffness: f64, gravity: f64) -> f64 {
    let mut total = 0.0;
    for i in 0..xs.len().saturating_sub(1) {
        let dx = xs[i + 1] - xs[i];
        let dy = ys[i + 1] - ys[i];
        total += 0.5 * stiffness * (dx * dx + dy * dy);
    }
    for &y in ys {
        total += gravity * y;
    }
    total
}

/// A chain of springs pinned at both ends, released straight and level. Energy is measured with central
/// differences, so it is the energy at the step before the newest positions.
#[allow(clippy::too_many_arguments)]
fn chain(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    n: usize,
    spacing: f64,
    stiffness: f64,
    gravity: f64,
    dt: f64,
    steps: i64,
    show_every: i64,
) {
    let mut xs = Vec::new();
    let mut ys = vec![0.0; n];
    for i in 0..n {
        xs.push(i as f64 * spacing);
    }
    let mut points = Vec::new();
    for i in 0..n {
        points.push(plane.add(xs[i], ys[i]));
    }
    plane.mark_all(&[points[0], points[n - 1]], "pivot");
    plane.mark_all(&points[1..n - 1], "done");
    plane.path("chain", &zip(&xs, &ys), false, None);
    let (ax, ay) = chain_forces(&xs, &ys, stiffness, gravity);
    let mut pxs = xs.clone(); // released at rest: the previous positions are a Taylor step back in time
    let mut pys = ys.clone();
    for i in 1..n - 1 {
        pxs[i] = xs[i] - 0.5 * ax[i] * dt * dt;
        pys[i] = ys[i] - 0.5 * ay[i] * dt * dt;
    }
    for step in 1..=steps {
        let (ax, ay) = chain_forces(&xs, &ys, stiffness, gravity);
        let mut nxs = xs.clone();
        let mut nys = ys.clone();
        let mut kinetic = 0.0;
        for i in 1..n - 1 {
            // the ends are pinned
            nxs[i] = 2.0 * xs[i] - pxs[i] + ax[i] * dt * dt;
            nys[i] = 2.0 * ys[i] - pys[i] + ay[i] * dt * dt;
            let vx = (nxs[i] - pxs[i]) / (2.0 * dt);
            let vy = (nys[i] - pys[i]) / (2.0 * dt);
            kinetic += 0.5 * (vx * vx + vy * vy);
        }
        if (step - 1) % show_every == 0 {
            let potential = chain_potential(&xs, &ys, stiffness, gravity);
            chart.add("kinetic", step - 1, kinetic);
            chart.add("potential", step - 1, potential);
            chart.add("total", step - 1, kinetic + potential);
        }
        pxs = xs;
        pys = ys;
        xs = nxs;
        ys = nys;
        if step % show_every == 0 || step == steps {
            for i in 1..n - 1 {
                plane.move_to(points[i], xs[i], ys[i]);
            }
            plane.path("chain", &zip(&xs, &ys), false, None);
        }
    }
}

/// A rope of n particles pinned at its left end, released level. Each link should keep its length; after every
/// Verlet step the links are pulled back towards it a few times (Jakobsen's relaxation, with his
/// square-root-free approximation of the correction).
#[allow(clippy::too_many_arguments)]
fn rope(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    n: usize,
    length: f64,
    gravity: f64,
    dt: f64,
    steps: i64,
    iterations: i64,
    show_every: i64,
) {
    let mut xs = Vec::new();
    let mut ys = vec![0.0; n];
    for i in 0..n {
        xs.push(i as f64 * length);
    }
    let mut pxs = xs.clone(); // released at rest
    let mut pys = ys.clone();
    let mut points = Vec::new();
    for i in 0..n {
        points.push(plane.add(xs[i], ys[i]));
    }
    plane.mark(points[0], "pivot");
    plane.mark_all(&points[1..], "done");
    plane.path("rope", &zip(&xs, &ys), false, None);
    let mut worst = 0.0;
    for step in 1..=steps {
        for i in 1..n {
            let nx = 2.0 * xs[i] - pxs[i];
            let ny = 2.0 * ys[i] - pys[i] - gravity * dt * dt;
            pxs[i] = xs[i];
            pys[i] = ys[i];
            xs[i] = nx;
            ys[i] = ny;
        }
        for _ in 0..iterations {
            for i in 0..n - 1 {
                let dx = xs[i + 1] - xs[i];
                let dy = ys[i + 1] - ys[i];
                // (L^2 / (d^2 + L^2) - 1/2) is close to (L - d) / (2d) when d is near L: half the stretch each
                let f = length * length / (dx * dx + dy * dy + length * length) - 0.5;
                if i == 0 {
                    // the pinned end does not move; the other end takes the whole correction
                    xs[i + 1] += 2.0 * f * dx;
                    ys[i + 1] += 2.0 * f * dy;
                } else {
                    xs[i] -= f * dx;
                    ys[i] -= f * dy;
                    xs[i + 1] += f * dx;
                    ys[i + 1] += f * dy;
                }
            }
        }
        let mut stretch = 0.0; // the worst link, as (d^2 - L^2) / L^2: about twice the relative stretch
        for i in 0..n - 1 {
            let dx = xs[i + 1] - xs[i];
            let dy = ys[i + 1] - ys[i];
            let s = (dx * dx + dy * dy - length * length) / (length * length);
            if stretch < s {
                stretch = s;
            }
            if stretch < -s {
                stretch = -s;
            }
        }
        if worst < stretch {
            worst = stretch;
        }
        if step % show_every == 0 || step == steps {
            let mut kinetic = 0.0;
            let mut potential = 0.0;
            for i in 1..n {
                let vx = (xs[i] - pxs[i]) / dt; // Verlet's velocity: the last move over the time step
                let vy = (ys[i] - pys[i]) / dt;
                kinetic += 0.5 * (vx * vx + vy * vy);
                potential += gravity * ys[i];
            }
            for i in 1..n {
                plane.move_to(points[i], xs[i], ys[i]);
            }
            plane.path("rope", &zip(&xs, &ys), false, None);
            chart.add("kinetic", step, kinetic);
            chart.add("potential", step, potential);
            chart.add("total", step, kinetic + potential);
            t.set("worst stretch", worst);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    let system = input["system"].as_str();
    let dt = input["dt"].as_f64();
    t.set("dt", dt);
    if system == "oscillator" {
        t.legend("active", "Forward Euler");
        t.legend("tree", "Verlet");
        plane.add_with(0.0, 0.0, "anchor", "diamond");
        let chart = t.plot("energy", &["Verlet", "Euler"], "step", "energy");
        oscillator(
            &mut plane,
            &chart,
            input["x"].as_f64(),
            input["y"].as_f64(),
            input["vx"].as_f64(),
            input["vy"].as_f64(),
            dt,
            input["steps"].as_i64(),
        );
        return;
    }
    t.legend("pivot", "Pinned");
    t.legend("done", "Particle");
    let chart = t.plot("energy", &["kinetic", "potential", "total"], "step", "energy");
    let particles = input["particles"].as_usize();
    let steps = input["steps"].as_i64();
    let show_every = input["show_every"].as_i64();
    if system == "chain" {
        chain(
            &mut plane,
            &chart,
            particles,
            input["spacing"].as_f64(),
            input["stiffness"].as_f64(),
            input["gravity"].as_f64(),
            dt,
            steps,
            show_every,
        );
    } else {
        rope(
            &mut plane,
            &chart,
            t,
            particles,
            input["length"].as_f64(),
            input["gravity"].as_f64(),
            dt,
            steps,
            input["iterations"].as_i64(),
            show_every,
        );
    }
}
