//! Weight quantization: store each real weight as a small whole number (a code) with one shared scale and zero point, and see what the rounding costs.

use algoviz::prelude::*;

const FLOAT_BITS: i64 = 32; // the size of one weight before quantization

/// The scale (the real distance between neighbouring codes) and the zero point (the code that stands for 0.0).
///
/// The codes 0 to 2^bits - 1 are spread evenly from the smallest weight to the largest. The range
/// is stretched to include 0.0 first, so that zero keeps an exact code.
fn calibrate(weights: &[f64], bits: i64) -> (f64, i64) {
    let levels = (1i64 << bits) - 1;
    let mut low = 0.0;
    let mut high = 0.0;
    for &w in weights {
        if w < low {
            low = w;
        }
        if w > high {
            high = w;
        }
    }
    let mut scale = (high - low) / levels as f64;
    if scale == 0.0 {
        scale = 1.0; // every weight is 0: any scale will do
    }
    let zero_point = (-low / scale + 0.5).floor() as i64;
    (scale, zero_point)
}

/// The code nearest to the weight, kept inside the range of codes.
fn quantize(w: f64, scale: f64, zero_point: i64, bits: i64) -> i64 {
    let levels = (1i64 << bits) - 1;
    let code = (w / scale + 0.5).floor() as i64 + zero_point;
    0.max(levels.min(code))
}

/// The real number a code stands for.
fn dequantize(code: i64, scale: f64, zero_point: i64) -> f64 {
    (code - zero_point) as f64 * scale
}

/// A linear model with one output: the weighted sum of the inputs.
fn output(weights: &[f64], x: &[f64]) -> f64 {
    let mut total = 0.0;
    for i in 0..weights.len() {
        total += weights[i] * x[i];
    }
    total
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Sign of the output flipped");
    let mut table = t.grid("weights", &input["weights"]);
    let n = table.cols();
    let mut weights = Vec::new();
    for i in 0..n {
        weights.push(table.real_value(0, i));
    }
    let mut inputs: Vec<Vec<f64>> = Vec::new();
    for row in input["inputs"].as_array() {
        inputs.push(row.as_f64_vec());
    }
    let widths = input["bits"].as_i64_vec();
    let mut rows = Vec::new();
    for j in 0..inputs.len() {
        rows.push(format!("x{}", j + 1));
    }
    let mut names = Vec::new();
    for &bits in &widths {
        names.push(format!("{bits}-bit"));
    }
    let mut columns = vec!["float".to_string()];
    columns.extend(names.iter().cloned());
    let mut outputs = t.table("outputs", &rows, &columns);
    let chart = t.plot("rounding error", &names, "weight", "absolute error");

    t.set("memory (bits)", FLOAT_BITS * n as i64);
    let mut exact = Vec::new();
    for x in &inputs {
        exact.push(output(&weights, x));
    }
    for (j, &y) in exact.iter().enumerate() {
        outputs.set_real(j, 0, y);
    }

    for (k, &bits) in widths.iter().enumerate() {
        let (scale, zero_point) = calibrate(&weights, bits);
        t.set("bits", bits);
        t.set("scale", scale);
        t.set("zero point", zero_point);
        let codes = table.add_labelled_row(&format!("{} code", names[k]));
        let values = table.add_labelled_row(&format!("{} value", names[k]));
        let mut restored = Vec::new();
        let mut worst = 0.0;
        for i in 0..n {
            let code = quantize(weights[i], scale, zero_point, bits);
            table.set(codes, i, code);
            let value = dequantize(code, scale, zero_point);
            table.set_real(values, i, value);
            chart.add(&names[k], i + 1, (value - weights[i]).abs());
            restored.push(value);
            if worst < (value - weights[i]).abs() {
                worst = (value - weights[i]).abs();
            }
        }
        t.set("memory (bits)", bits * n as i64);
        t.set("largest error", worst);
        // The same model with the restored weights: how far do its outputs move?
        for (j, x) in inputs.iter().enumerate() {
            let y = output(&restored, x);
            outputs.set_real(j, k + 1, y);
            if (y >= 0.0) != (exact[j] >= 0.0) {
                outputs.mark(j, k + 1, "pivot");
            }
        }
    }
}
