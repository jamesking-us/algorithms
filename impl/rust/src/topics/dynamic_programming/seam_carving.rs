//! Seam carving: make an image narrower by removing, one at a time, the connected top-to-bottom path of
//! pixels that carries the least energy.
//!
//! The energy of a pixel is how much the image changes across it: the difference between its left and right
//! neighbours plus the difference between the ones above and below. A vertical seam takes one pixel from each
//! row, each within one column of the one above. cost[r][c], the least energy of a seam from the top row down
//! to pixel (r, c), is its own energy plus the smallest of the three costs above it. The cheapest cell of the
//! bottom row ends the best seam; following the choices back up gives the seam, and every row closes the gap.

use algoviz::prelude::*;

type Image = Vec<Vec<i64>>;

const GONE: i64 = 0; // the grey level shown where removed columns used to be
const SHARP: usize = 3; // field samples along each side of a pixel, so that pixels show as blocks

/// How much the image changes across pixel (r, c); at an edge the pixel stands in for its missing neighbour.
fn energy(image: &Image, r: usize, c: usize) -> i64 {
    let (h, w) = (image.len(), image[0].len());
    let left = image[r][c.saturating_sub(1)];
    let right = image[r][(c + 1).min(w - 1)];
    let up = image[r.saturating_sub(1)][c];
    let down = image[(r + 1).min(h - 1)][c];
    (right - left).abs() + (down - up).abs()
}

/// The column, of c - 1, c and c + 1 in the row above, with the least cost. Ties go to c, then to the left.
fn above(cost: &TracedGrid, r: usize, c: usize, w: usize) -> usize {
    let mut best = c;
    if c > 0 && cost.value(r - 1, c - 1) < cost.value(r - 1, best) {
        best = c - 1;
    }
    if c + 1 < w && cost.value(r - 1, c + 1) < cost.value(r - 1, best) {
        best = c + 1;
    }
    best
}

/// Fill the cost table for the current width and return the cheapest seam's column in every row.
fn find_seam(energies: &Image, cost: &mut TracedGrid) -> Vec<usize> {
    let (h, w) = (energies.len(), energies[0].len());
    for c in 0..w {
        cost.set(0, c, energies[0][c]);
    }
    for r in 1..h {
        for c in 0..w {
            let before = cost.value(r - 1, above(cost, r, c, w));
            cost.set(r, c, energies[r][c] + before);
        }
    }
    let mut end = 0;
    for c in 1..w {
        if cost.value(h - 1, c) < cost.value(h - 1, end) {
            end = c;
        }
    }
    let mut seam = vec![0usize; h];
    seam[h - 1] = end;
    for r in (1..h).rev() {
        seam[r - 1] = above(cost, r, seam[r], w);
    }
    seam
}

/// Colour the plane with the image, row 0 along the top, each pixel a square block; columns removed so far
/// show as GONE.
fn show(plane: &TracedPlane, image: &Image, width: usize, hi: i64) {
    let (h, w) = (image.len(), image[0].len());
    plane.set_field_scaled(
        SHARP * width,
        SHARP * h,
        |x, y| {
            let r = h - 1 - (h - 1).min((y + 0.5) as usize);
            let c = (width - 1).min((x + 0.5) as usize);
            (if c < w { image[r][c] } else { GONE }) as f64
        },
        false,
        0,
        hi,
    );
}

/// Remove `seams` seams from the image, showing each. Returns, for every row, the original columns removed.
fn seam_carving(
    image: &mut Image,
    seams: i64,
    picture: &TracedPlane,
    heat: &TracedPlane,
    cost: &mut TracedGrid,
    t: &Tracer,
) -> Vec<Vec<usize>> {
    let (h, width) = (image.len(), image[0].len());
    let mut original: Vec<Vec<usize>> = vec![(0..width).collect(); h]; // where each remaining pixel started
    let mut removed: Vec<Vec<usize>> = vec![Vec::new(); h];
    let mut hottest = 0;
    for k in 1..=seams {
        let w = image[0].len();
        let mut energies: Image = vec![Vec::new(); h];
        for r in 0..h {
            for c in 0..w {
                energies[r].push(energy(image, r, c));
            }
        }
        if k == 1 {
            hottest = energies[0][0];
            for row in &energies {
                for &e in row {
                    hottest = hottest.max(e);
                }
            }
        }
        show(heat, &energies, width, hottest);
        let seam = find_seam(&energies, cost);
        for r in 0..h {
            cost.mark(r, seam[r], "path");
        }
        let mut line = Vec::new();
        for r in 0..h {
            line.push((seam[r] as f64, (h - 1 - r) as f64));
        }
        heat.path("seam", &line, false, "path");
        picture.path("seam", &line, false, "path");
        let total = cost.value(h - 1, seam[h - 1]);
        t.set("seam energy", total);
        t.note(format!("Seam {k} costs {total}: remove its pixel from every row"));
        for r in 0..h {
            let gone = seam[r];
            removed[r].push(original[r][gone]);
            image[r].remove(gone);
            original[r].remove(gone);
            cost.mark(r, seam[r], "idle");
            cost.clear(r, w - 1);
        }
        picture.path("seam", &[], false, None);
        heat.path("seam", &[], false, None);
        show(picture, image, width, 9);
        let from = w as f64 - 1.5;
        let to = width as f64 - 0.5;
        let top = h as f64 - 0.5;
        picture.path_fill(
            "removed",
            &[(from, -0.5), (to, -0.5), (to, top), (from, top)],
            true,
            "rejected",
            true,
        );
    }
    removed
}

/// The `count` columns whose energies add up to least, ties to the left, in left-to-right order.
fn cheapest_columns(energies: &Image, count: i64) -> Vec<usize> {
    let w = energies[0].len();
    let mut totals = Vec::new();
    for c in 0..w {
        let mut total = 0;
        for row in energies {
            total += row[c];
        }
        totals.push(total);
    }
    let mut chosen: Vec<usize> = Vec::new();
    for _ in 0..count {
        let mut pick: Option<usize> = None;
        for c in 0..w {
            let taken = chosen.contains(&c);
            if !taken && pick.is_none_or(|p| totals[c] < totals[p]) {
                pick = Some(c);
            }
        }
        chosen.push(pick.unwrap());
    }
    chosen.sort();
    chosen
}

/// The energy, in the original image, of the pixels removed.
fn lost(energies: &Image, removed: &[Vec<usize>]) -> i64 {
    let mut total = 0;
    for r in 0..energies.len() {
        for &c in &removed[r] {
            total += energies[r][c];
        }
    }
    total
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Seam");
    t.legend("rejected", "Removed");
    let start: Image = input["image"].as_array().iter().map(|row| row.as_i64_vec()).collect();
    let (h, width) = (start.len(), start[0].len());
    let seams = input["seams"].as_i64();
    let spec = Json::object(vec![
        ("x_min", Json::from(-0.5)),
        ("x_max", Json::from(width as f64 - 0.5)),
        ("y_min", Json::from(-0.5)),
        ("y_max", Json::from(h as f64 - 0.5)),
    ]);
    let picture = t.plane("picture", &spec);
    let heat = t.plane("energy", &spec);
    let rows: Vec<String> = (0..h).map(|r| r.to_string()).collect();
    let cols: Vec<String> = (0..width).map(|c| c.to_string()).collect();
    let mut cost = t.table("cost", &rows, &cols);
    show(&picture, &start, width, 9);
    let mut image = start.clone();
    let carved = seam_carving(&mut image, seams, &picture, &heat, &mut cost, t);

    // Compare with two ways that ignore the picture's content: crop the right edge, or drop whole columns.
    let mut energies: Image = vec![Vec::new(); h];
    for r in 0..h {
        for c in 0..width {
            energies[r].push(energy(&start, r, c));
        }
    }
    let columns = cheapest_columns(&energies, seams);
    let narrow = width - seams as usize;
    let cropped: Vec<Vec<usize>> = vec![(narrow..width).collect(); h];
    let dropped: Vec<Vec<usize>> = vec![columns; h];
    t.set("energy lost by cropping", lost(&energies, &cropped));
    t.set("energy lost by dropping columns", lost(&energies, &dropped));
    t.set("energy lost by seams", lost(&energies, &carved));
    let mut kept: Vec<Image> = Vec::new();
    for gone in [&cropped, &dropped, &carved] {
        let mut picture_kept: Image = vec![Vec::new(); h];
        for r in 0..h {
            let out = &gone[r];
            for c in 0..width {
                if !out.contains(&c) {
                    picture_kept[r].push(start[r][c]);
                }
            }
        }
        kept.push(picture_kept);
    }
    let across = 3 * narrow + 2; // three pictures with a column between each
    let mut side = t.plane(
        "crop, columns, seams",
        &Json::object(vec![
            ("x_min", Json::from(-0.5)),
            ("x_max", Json::from(across as f64 - 0.5)),
            ("y_min", Json::from(-2.5)),
            ("y_max", Json::from(h as f64 - 0.5)),
        ]),
    );
    side.set_field_scaled(
        SHARP * across,
        SHARP * (h + 2),
        |x, y| {
            let c = (across - 1).min((x + 0.5) as usize);
            let row = (h + 1).min((y + 2.5) as usize); // rows 0 and 1 are blank, for the names
            if row < 2 || c % (narrow + 1) == narrow {
                return GONE as f64;
            }
            kept[c / (narrow + 1)][h + 1 - row][c % (narrow + 1)] as f64
        },
        false,
        0,
        9,
    );
    let names = ["cropped", "columns", "seams"];
    for (k, name) in names.iter().enumerate() {
        side.add_with(
            (k * (narrow + 1)) as f64 + (narrow as f64 - 1.0) / 2.0,
            -1.0,
            *name,
            "diamond",
        );
    }
    t.note(format!(
        "Left to right: cropped, {seams} cheapest columns dropped, {seams} seams carved"
    ));
}
