//! Z-buffer rasterization: draw overlapping triangles in any order and let each pixel keep the nearest.
//!
//! Besides the colour of every pixel, keep its depth: how far away the surface drawn there is.
//! To draw a triangle, find the pixels whose centres it covers and, for each one, work out the
//! triangle's depth there. Paint the pixel only if that depth is nearer than the one stored.

use algoviz::prelude::*;

/// The colour of each triangle in turn.
const STATES: [&str; 5] = ["frontier", "active", "tree", "pivot", "target"];

#[derive(Clone, Copy)]
struct Vertex {
    x: f64,
    y: f64,
    z: f64,
}

/// Twice the signed area of the triangle a, b, p: positive when p is to the left of the line a -> b.
fn edge(ax: f64, ay: f64, bx: f64, by: f64, px: f64, py: f64) -> f64 {
    (bx - ax) * (py - ay) - (by - ay) * (px - ax)
}

/// Rasterize one triangle into the buffers. Returns how many pixels it painted and how many were hidden.
fn draw_triangle(
    depth: &mut TracedGrid,
    colour: &mut TracedGrid,
    t: &Tracer,
    name: &str,
    state: &str,
    corners: [Vertex; 3],
) -> (i64, i64) {
    let Vertex { x: x0, y: y0, z: z0 } = corners[0];
    let Vertex { x: mut x1, y: mut y1, z: mut z1 } = corners[1];
    let Vertex { x: mut x2, y: mut y2, z: mut z2 } = corners[2];
    let mut area = edge(x0, y0, x1, y1, x2, y2);
    if area < 0.0 {
        // listed clockwise: swap two corners so that "inside" means left of every edge
        std::mem::swap(&mut x1, &mut x2);
        std::mem::swap(&mut y1, &mut y2);
        std::mem::swap(&mut z1, &mut z2);
        area = -area;
    }
    if area == 0.0 {
        return (0, 0); // seen edge-on: it covers no area
    }
    let rows = depth.rows() as i64;
    let cols = depth.cols() as i64;
    let left = (x0.min(x1).min(x2) as i64).max(0);
    let right = (x0.max(x1).max(x2) as i64).min(cols - 1);
    let bottom = (y0.min(y1).min(y2) as i64).max(0);
    let top = (y0.max(y1).max(y2) as i64).min(rows - 1);

    let mut painted = 0;
    let mut hidden = 0;
    let mut py = top;
    while py >= bottom {
        for px in left..=right {
            let cx = px as f64 + 0.5; // the pixel's centre
            let cy = py as f64 + 0.5;
            let w0 = edge(x1, y1, x2, y2, cx, cy);
            let w1 = edge(x2, y2, x0, y0, cx, cy);
            let w2 = edge(x0, y0, x1, y1, cx, cy);
            if w0 < 0.0 || w1 < 0.0 || w2 < 0.0 {
                continue; // the centre is outside the triangle
            }
            // The weights say how near the centre is to each corner; they blend the corners' depths.
            let z = (w0 * z0 + w1 * z1 + w2 * z2) / area;
            let r = rows - 1 - py;
            let stored = depth.get_real(r, px);
            if z < stored {
                depth.set_real(r, px, z);
                colour.set_text(r, px, name);
                colour.mark(r, px, state);
                painted += 1;
            } else {
                hidden += 1;
            }
        }
        py -= 1;
    }
    t.set("painted", painted);
    t.set("hidden", hidden);
    (painted, hidden)
}

pub fn run(input: &Json, t: &Tracer) {
    let width = input["width"].as_i64();
    let height = input["height"].as_i64();
    let far = input["far"].as_f64();
    let rows: Vec<String> = (0..height).rev().map(|y| y.to_string()).collect();
    let cols: Vec<String> = (0..width).map(|x| x.to_string()).collect();
    let mut scene = t.plane(
        "scene",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(width)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(height)),
        ]),
    );
    let mut triangles: Vec<[Vertex; 3]> = Vec::new();
    for shape in input["triangles"].as_array() {
        let mut corners = [Vertex { x: 0.0, y: 0.0, z: 0.0 }; 3];
        for (k, corner) in corners.iter_mut().enumerate() {
            *corner = Vertex { x: shape[k][0].as_f64(), y: shape[k][1].as_f64(), z: shape[k][2].as_f64() };
        }
        triangles.push(corners);
    }
    for (k, corners) in triangles.iter().enumerate() {
        let name = ((b'A' + k as u8) as char).to_string();
        let state = STATES[k % 5];
        t.legend(state, &format!("Triangle {name}"));
        scene.path(
            &name,
            &[(corners[0].x, corners[0].y), (corners[1].x, corners[1].y), (corners[2].x, corners[2].y)],
            true,
            state,
        );
        let centre = scene.add_with(
            (corners[0].x + corners[1].x + corners[2].x) / 3.0,
            (corners[0].y + corners[1].y + corners[2].y) / 3.0,
            name.as_str(),
            "diamond",
        );
        scene.mark(centre, state);
    }
    // Every pixel starts as far away as anything can be, with no colour.
    let values: Vec<Json> = (0..height).map(|_| Json::from(vec![far; width as usize])).collect();
    let mut depth = t.grid(
        "depth",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", Json::from(&rows)),
            ("col_labels", Json::from(&cols)),
        ]),
    );
    let mut colour = t.table("colour", &rows, &cols);
    for (k, corners) in triangles.iter().enumerate() {
        let name = ((b'A' + k as u8) as char).to_string();
        t.note(format!("Draw triangle {name}"));
        draw_triangle(&mut depth, &mut colour, t, &name, STATES[k % 5], *corners);
    }
}
