//! Product quantization: compress vectors for nearest-neighbour search. Each vector is cut into a few parts;
//! k-means over each part separately gives a small codebook of centroids, and a vector is stored as the number of
//! the nearest centroid in each part, a few small numbers in place of all its coordinates. To search, the squared
//! distance from the query's part to every centroid of that part goes in a lookup table once; the distance to any
//! stored vector is then the sum of one table entry per part (asymmetric distance: the query is not compressed).
//! The ranking this gives is compared with exact search.
//!
//! The plane shows the first part only (its first two coordinates): its points coloured by code, its centroids and
//! the query. The other parts are trained the same way without being drawn.

use algoviz::prelude::*;

const LOW: f64 = 0.0; // the range the data is drawn from
const HIGH: f64 = 10.0;

type Vector = Vec<f64>;

/// The squared Euclidean distance between two vectors of the same length.
fn squared(a: &[f64], b: &[f64]) -> f64 {
    let mut total = 0.0;
    for k in 0..a.len() {
        let d = a[k] - b[k];
        total += d * d;
    }
    total
}

/// Part m of a vector: its coordinates m*width to (m+1)*width - 1.
fn part_of(v: &[f64], m: usize, width: usize) -> Vector {
    v[m * width..(m + 1) * width].to_vec()
}

/// The centroid closest to the point; the first of them if several are equally close.
fn nearest(point: &[f64], centroids: &[Vector]) -> usize {
    let mut best = 0;
    let mut best_distance = squared(point, &centroids[0]);
    for (c, centroid) in centroids.iter().enumerate().skip(1) {
        let distance = squared(point, centroid);
        if distance < best_distance {
            best = c;
            best_distance = distance;
        }
    }
    best
}

/// Vector numbers from the nearest to the farthest; equal distances keep their order.
fn ranked(distances: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for i in 0..distances.len() {
        let mut k = order.len();
        while k > 0 && distances[order[k - 1]] > distances[i] {
            k -= 1;
        }
        order.insert(k, i);
    }
    order
}

/// One vector: around a randomly chosen centre, or anywhere in the range.
fn draw(prng: &mut Prng, dims: usize, clustered: bool, centres: &[Vector], spread: f64) -> Vector {
    let mut v = Vec::new();
    if clustered {
        let centre = &centres[prng.next_int(centres.len())];
        for &x in centre.iter().take(dims) {
            let g = prng.next_gaussian();
            v.push(x + spread * g);
        }
    } else {
        for _ in 0..dims {
            let u = prng.next_double();
            v.push(LOW + (HIGH - LOW) * u);
        }
    }
    v
}

/// Lloyd's k-means, started from k distinct points chosen at random. With a plane, the points' groups and
/// the centroids are shown as they change.
fn kmeans(
    points: &[Vector],
    k: usize,
    iterations: i64,
    prng: &mut Prng,
    mut plane: Option<&mut TracedPlane>,
    t: &Tracer,
) -> (Vec<Vector>, Vec<Option<usize>>) {
    let mut starts = Vec::new();
    while starts.len() < k {
        let i = prng.next_int(points.len());
        if !starts.contains(&i) {
            starts.push(i);
        }
    }
    let mut centroids: Vec<Vector> = starts.iter().map(|&i| points[i].clone()).collect();
    let mut shown = Vec::new();
    if let Some(plane) = plane.as_deref_mut() {
        for (c, centroid) in centroids.iter().enumerate() {
            shown.push(plane.add_with(centroid[0], centroid[1], format!("c{c}").as_str(), "diamond"));
        }
    }
    let mut codes: Vec<Option<usize>> = vec![None; points.len()];
    for iteration in 1..=iterations {
        let mut changed = 0;
        for (i, point) in points.iter().enumerate() {
            let code = nearest(point, &centroids);
            if Some(code) != codes[i] {
                codes[i] = Some(code);
                changed += 1;
                if let Some(plane) = plane.as_deref() {
                    plane.group(i, code);
                }
            }
        }
        if plane.is_some() {
            t.set("iteration", iteration);
            t.set("codes changed", changed);
        }
        if changed == 0 {
            break;
        }
        for (c, centroid) in centroids.iter_mut().enumerate() {
            let mut members = 0;
            let mut mean = vec![0.0; centroid.len()];
            for (i, point) in points.iter().enumerate() {
                if codes[i] == Some(c) {
                    members += 1;
                    for d in 0..mean.len() {
                        mean[d] += point[d];
                    }
                }
            }
            if members > 0 {
                // an empty cluster keeps its centroid
                for d in 0..mean.len() {
                    centroid[d] = mean[d] / members as f64;
                }
                if let Some(plane) = plane.as_deref_mut() {
                    plane.move_to(shown[c], centroid[0], centroid[1]);
                }
            }
        }
    }
    (centroids, codes)
}

/// For one more query, untraced: how many of the true `top` nearest vectors the codes also rank in the top.
fn overlap(query: &[f64], vectors: &[Vector], codebooks: &[Vec<Vector>], codes: &[Vec<usize>], top: usize) -> i64 {
    let parts = codebooks.len();
    let width = query.len() / parts;
    let mut approximate = vec![0.0; vectors.len()];
    let mut exact = vec![0.0; vectors.len()];
    for i in 0..vectors.len() {
        for m in 0..parts {
            let code = codes[m][i];
            approximate[i] += squared(&part_of(query, m, width), &codebooks[m][code]);
        }
        exact[i] = squared(&vectors[i], query);
    }
    let truth = ranked(&exact);
    let guess = ranked(&approximate);
    let mut found = 0;
    for r in 0..top {
        if truth[..top].contains(&guess[r]) {
            found += 1;
        }
    }
    found
}

/// The number to two decimal places without trailing zeros, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5) as i64;
    let mut text = (hundredths / 100).to_string();
    if hundredths % 100 != 0 {
        text += &format!(".{}", hundredths % 100 / 10);
        if hundredths % 10 != 0 {
            text += &(hundredths % 10).to_string();
        }
    }
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Among the true nearest");
    t.legend("rejected", "Not among the true nearest");
    let mut prng = Prng::new(input["seed"].as_u64());
    let count = input["count"].as_usize();
    let dims = input["dims"].as_usize();
    let parts = input["parts"].as_usize();
    let k = input["centroids"].as_usize();
    let width = dims / parts;
    let clustered = input["data"].as_str() == "clustered";
    let spread = input["spread"].as_f64();
    let mut centres = Vec::new();
    for _ in 0..input["clusters"].as_i64() {
        let mut centre = Vec::new();
        for _ in 0..dims {
            let u = prng.next_double();
            centre.push(LOW + 1.0 + (HIGH - LOW - 2.0) * u);
        }
        centres.push(centre);
    }
    let mut vectors = Vec::new();
    for _ in 0..count {
        vectors.push(draw(&mut prng, dims, clustered, &centres, spread));
    }
    let query = draw(&mut prng, dims, clustered, &centres, spread);
    let names: Vec<String> = (0..count).map(|i| format!("v{}", i + 1)).collect();
    let mut plane = t.plane("part 1", &input["plane"]);
    for (v, name) in vectors.iter().zip(&names) {
        plane.add_with(v[0], v[1], name.as_str(), "dot");
    }
    let q = plane.add_with(query[0], query[1], "q", "diamond");
    plane.mark(q, "target");
    // Train one codebook per part; only the first is drawn.
    let mut codebooks = Vec::new();
    let mut codes: Vec<Vec<usize>> = Vec::new();
    for m in 0..parts {
        let sub: Vec<Vector> = vectors.iter().map(|v| part_of(v, m, width)).collect();
        if m == 1 {
            t.note(format!(
                "Part 1 has its {k} centroids. The other parts are trained the same way, without being drawn"
            ));
        }
        let (centroids, part_codes) =
            kmeans(&sub, k, input["iterations"].as_i64(), &mut prng, if m == 0 { Some(&mut plane) } else { None }, t);
        codebooks.push(centroids);
        codes.push(part_codes.into_iter().map(|c| c.expect("a point without a code")).collect());
    }
    let mut columns: Vec<String> = (0..parts).map(|m| format!("part {}", m + 1)).collect();
    columns.push("PQ".to_string());
    columns.push("exact".to_string());
    let mut stored = t.table("codes", &names, &columns);
    for i in 0..count {
        for m in 0..parts {
            stored.set(i, m, codes[m][i]);
        }
    }
    t.note(format!("Each vector of {dims} numbers is now stored as {parts} codes of 0 to {}", k - 1));
    let part_names = &columns[..parts];
    let centroid_names: Vec<String> = (0..k).map(|c| format!("c{c}")).collect();
    let mut lookup = t.table("query to centroids", part_names, &centroid_names);
    for m in 0..parts {
        let part = part_of(&query, m, width);
        for c in 0..k {
            lookup.set_real(m, c, squared(&part, &codebooks[m][c]));
        }
    }
    let mut approximate = vec![0.0; count];
    let mut exact = vec![0.0; count];
    for i in 0..count {
        for m in 0..parts {
            approximate[i] += lookup.get_real(m, codes[m][i]);
        }
        stored.set_real(i, parts, approximate[i]);
        exact[i] = squared(&vectors[i], &query);
        stored.set_real(i, parts + 1, exact[i]);
    }
    let by_pq = ranked(&approximate);
    let by_exact = ranked(&exact);
    let top = input["top"].as_usize();
    let ranks: Vec<String> = (0..top).map(|r| (r + 1).to_string()).collect();
    let mut results = t.table("nearest", &ranks, &["exact", "PQ"]);
    let mut found = 0;
    for r in 0..top {
        results.set_text(r, 0, &names[by_exact[r]]);
        results.set_text(r, 1, &names[by_pq[r]]);
        if by_exact[..top].contains(&by_pq[r]) {
            found += 1;
            results.mark(r, 1, "target");
        } else {
            results.mark(r, 1, "rejected");
        }
    }
    plane.mark(by_exact[0], "target");
    t.note(format!(
        "Of the {top} true nearest vectors, product quantization ranks {found} in its top {top}, reading {parts} table \
         entries per vector instead of {dims} coordinates"
    ));
    let others = input["more_queries"].as_i64();
    let mut total = 0;
    for _ in 0..others {
        let extra = draw(&mut prng, dims, clustered, &centres, spread);
        total += overlap(&extra, &vectors, &codebooks, &codes, top);
    }
    t.note(format!(
        "Over {others} more queries drawn the same way, it ranks {} of the true {top} in its top {top} on average",
        decimal(total as f64 / others as f64)
    ));
}
