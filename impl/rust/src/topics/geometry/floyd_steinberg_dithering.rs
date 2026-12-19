//! Dithering: show a grey image with black and white pixels only, so that from a distance the greys survive.
//!
//! Thresholding turns each pixel white if it is at least half grey and black if not, which wipes out every
//! shade in between and draws bands. Ordered dithering compares each pixel with its own threshold from a
//! repeating 4x4 Bayer matrix, so a grey becomes a fixed pattern with the right share of white. Floyd-Steinberg
//! error diffusion goes through the pixels in reading order, rounds each one to black or white, and hands the
//! rounding error on to the four neighbours not yet visited: 7/16 to the right, 3/16 below left, 5/16 below and
//! 1/16 below right. What one pixel gets wrong, the next ones make up for.

use algoviz::prelude::*;

type Picture = Vec<Vec<f64>>;

const BAYER: [[i64; 4]; 4] = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
const SHARES: [[i64; 3]; 4] = [[0, 1, 7], [1, -1, 3], [1, 0, 5], [1, 1, 1]]; // (down, right, sixteenths) for each neighbour
const DETAILED_ROWS: usize = 2; // rows shown pixel by pixel; the rest are shown a row at a time
const GAP: f64 = -0.5; // the shade of the border between the four pictures
const SHARP: i64 = 3; // field samples along each side of a pixel, so that pixels show as blocks

/// White where the grey is at least one half, black elsewhere.
fn threshold(grey: &Picture) -> Picture {
    let mut out = grey.clone();
    for row in out.iter_mut() {
        for v in row.iter_mut() {
            *v = if *v >= 0.5 { 1.0 } else { 0.0 };
        }
    }
    out
}

/// White where the grey is above the pixel's own threshold from the tiled Bayer matrix.
fn ordered(grey: &Picture) -> Picture {
    let mut out = grey.clone();
    for r in 0..grey.len() {
        for c in 0..grey[0].len() {
            out[r][c] = if grey[r][c] > (BAYER[r % 4][c % 4] as f64 + 0.5) / 16.0 { 1.0 } else { 0.0 };
        }
    }
    out
}

/// The four pictures in a square: grey and thresholded on top, ordered and diffused below, with a border
/// between them and a row above each pair for its name.
fn shade(quadrants: &[Picture; 4], h: i64, w: i64, x: f64, y: f64) -> f64 {
    let c = (2 * w).min((x + 0.5) as i64);
    let row = (2 * h + 1).min((y + 0.5) as i64);
    if c == w || row == h || row == 2 * h + 1 {
        return GAP;
    }
    let picture = &quadrants[(if row > h { 0 } else { 2 }) + (if c > w { 1 } else { 0 })];
    let r = if row > h { 2 * h - row } else { h - 1 - row };
    let value = picture[r as usize][(if c > w { c - w - 1 } else { c }) as usize];
    if value > 0.0 { (value * 100.0 + 0.5) as i64 as f64 / 100.0 } else { value } // to two places, for display
}

fn update(mosaic: &TracedPlane, quadrants: &[Picture; 4], h: i64, w: i64) {
    mosaic.set_field_scaled(
        SHARP * (2 * w + 1),
        SHARP * (2 * h + 2),
        |x, y| shade(quadrants, h, w, x, y),
        false,
        GAP,
        1.0,
    );
}

/// Floyd-Steinberg error diffusion in place on the buffer, which starts as the grey image.
fn diffuse(
    buffer: &mut TracedGrid,
    t: &Tracer,
    h: usize,
    w: usize,
    quadrants: &mut [Picture; 4],
    mosaic: &TracedPlane,
) -> Picture {
    let mut work: Picture = vec![vec![0.0; w]; h];
    for (r, row) in work.iter_mut().enumerate() {
        for (c, v) in row.iter_mut().enumerate() {
            *v = buffer.real_value(r, c);
        }
    }
    let mut out: Picture = vec![vec![0.0; w]; h];
    for r in 0..h {
        let detailed = r < DETAILED_ROWS;
        if r == DETAILED_ROWS {
            t.note("The other rows go the same way; each is shown when it is done");
        }
        if !detailed {
            t.pause();
        }
        for c in 0..w {
            let old = work[r][c];
            let now = if old >= 0.5 { 1.0 } else { 0.0 };
            let error = old - now;
            out[r][c] = now;
            buffer.set_real(r, c, now);
            buffer.mark(r, c, if now == 1.0 { "visited" } else { "done" });
            for share in &SHARES {
                let nr = r as i64 + share[0];
                let nc = c as i64 + share[1];
                if nr < h as i64 && 0 <= nc && nc < w as i64 {
                    work[nr as usize][nc as usize] += error * share[2] as f64 / 16.0;
                    buffer.set_real(nr, nc, work[nr as usize][nc as usize]);
                }
            }
        }
        if !detailed {
            t.resume();
            for c in 0..w {
                buffer.set_real(r, c, out[r][c]);
                buffer.mark(r, c, if out[r][c] == 1.0 { "visited" } else { "done" });
            }
        }
        quadrants[3][r][..w].copy_from_slice(&out[r][..w]);
        update(mosaic, quadrants, h as i64, w as i64);
    }
    out
}

/// The share of white pixels, in percent, rounded down.
fn white_share(picture: &Picture) -> i64 {
    let mut white = 0;
    for row in picture {
        for &v in row {
            if v == 1.0 {
                white += 1;
            }
        }
    }
    white * 100 / (picture.len() * picture[0].len()) as i64
}

/// The average grey, in percent of white, rounded down.
fn white_share_of_grey(grey: &Picture) -> i64 {
    let mut total = 0.0;
    for row in grey {
        for &v in row {
            total += v;
        }
    }
    (total * 100.0 / (grey.len() * grey[0].len()) as f64) as i64
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "White");
    t.legend("done", "Black");
    let levels = input["levels"].as_i64();
    let mut grey: Picture = Vec::new();
    for row in input["image"].as_array() {
        let values: Vec<f64> = row.as_array().iter().map(|x| x.as_i64() as f64 / levels as f64).collect();
        grey.push(values);
    }
    let h = grey.len() as i64;
    let w = grey[0].len() as i64;
    // Four pictures in a square: grey and thresholded on top, ordered and diffused below, with a border
    // between them and a row above each pair for its name.
    let blank: Picture = vec![vec![GAP; w as usize]; h as usize];
    let mut quadrants: [Picture; 4] = [grey.clone(), blank.clone(), blank.clone(), blank];
    let mut mosaic = t.plane(
        "pictures",
        &Json::object(vec![
            ("x_min", Json::from(-0.5)),
            ("x_max", Json::from((2 * w) as f64 + 0.5)),
            ("y_min", Json::from(-0.5)),
            ("y_max", Json::from((2 * h) as f64 + 1.5)),
        ]),
    );

    let names = ["grey", "threshold", "Bayer 4x4", "error diffusion"];
    for (k, name) in names.iter().enumerate() {
        let k = k as i64;
        let y = if k < 2 { 2 * h + 1 } else { h };
        mosaic.add_with(((w + 1) * (k % 2)) as f64 + (w - 1) as f64 / 2.0, y, *name, "diamond");
    }
    update(&mosaic, &quadrants, h, w);
    t.set("grey", white_share_of_grey(&grey));

    quadrants[1] = threshold(&grey);
    update(&mosaic, &quadrants, h, w);
    t.set("threshold", white_share(&quadrants[1]));
    t.note("Threshold at one half: every shade becomes black or white, and the steps between them are lost");

    quadrants[2] = ordered(&grey);
    update(&mosaic, &quadrants, h, w);
    t.set("Bayer", white_share(&quadrants[2]));
    t.note("Ordered dithering: each pixel has its own threshold from the 4x4 Bayer matrix");

    t.note("Error diffusion: round each pixel and pass the error on, 7/16 right, 3/16, 5/16 and 1/16 below");
    let rows: Vec<String> = (0..h).map(|r| r.to_string()).collect();
    let cols: Vec<String> = (0..w).map(|c| c.to_string()).collect();
    let values: Vec<Json> = grey.iter().map(Json::from).collect();
    let mut buffer = t.grid(
        "buffer",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", Json::from(&rows)),
            ("col_labels", Json::from(&cols)),
        ]),
    );
    let out = diffuse(&mut buffer, t, h as usize, w as usize, &mut quadrants, &mosaic);
    t.set("diffusion", white_share(&out));
}
