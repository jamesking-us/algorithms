//! Point in polygon by ray casting: shoot a ray to the right and count the edges it crosses.

use algoviz::prelude::*;

type Corner = (f64, f64);

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// Is the point inside the polygon? `polygon` lists the corners in order; the last joins the first.
/// A point exactly on the boundary may be reported either way.
fn inside(plane: &mut TracedPlane, t: &Tracer, polygon: &[Corner], point: usize) -> bool {
    let x = plane.x(point);
    let y = plane.y(point);
    plane.path("ray", &[(x, y), (plane.x_max(), y)], false, "active");
    let mut crossings = 0;
    let mut marks = Vec::new();
    t.set("crossings", crossings);
    for i in 0..polygon.len() {
        let (ax, ay) = polygon[i];
        let (bx, by) = polygon[(i + 1) % polygon.len()];
        plane.path("edge", &[(ax, ay), (bx, by)], false, "frontier");
        // The half-open rule: an end exactly level with the point counts as below it. An edge then
        // meets the ray's line only if exactly one of its ends is above, and a level edge never does.
        if (ay > y) != (by > y) {
            // Where the edge is level with the point. It is a crossing if that is to the right.
            let level_x = ax + (y - ay) * (bx - ax) / (by - ay);
            if level_x > x {
                crossings += 1;
                marks.push(plane.add_with(level_x, y, None, "diamond"));
                t.set("crossings", crossings);
            }
        }
    }
    // Each crossing passes from inside to outside or back, and far to the right is outside.
    let odd = crossings % 2 == 1;
    plane.mark(point, if odd { "done" } else { "rejected" });
    if !marks.is_empty() {
        plane.remove_all(&marks);
    }
    odd
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    let mut polygon = Vec::new();
    for corner in input["polygon"].as_array() {
        polygon.push((corner[0].as_f64(), corner[1].as_f64()));
    }
    plane.path("polygon", &polygon, true, None);
    for (count, query) in input["queries"].as_array().iter().enumerate() {
        let point = plane.add_with(query[0].as_f64(), query[1].as_f64(), name(count).as_str(), "dot");
        inside(&mut plane, t, &polygon, point);
    }
    plane.path("edge", &[], false, None);
    plane.path("ray", &[], false, None);
}
