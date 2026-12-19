//! Kalman filter: track position and velocity from noisy position readings by alternating a prediction and a correction.
//!
//! The state is the position p and velocity v, with a 2-by-2 covariance P saying how uncertain they are.
//! Predict: the object moves on at its velocity for one time step, p = p + v, and the uncertainty grows: P becomes
//! F P F^T + Q, where Q is how much the motion itself can wander. Update: a reading z of the position arrives
//! with variance r. The gain K = P_pp / (P_pp + r) says how far to trust it over the prediction; the estimate
//! moves K of the way towards z, the velocity is corrected through the covariance, and the uncertainty shrinks.

use algoviz::prelude::*;

const ROWS: [&str; 7] = ["reading z", "predicted p", "predicted var", "gain K", "estimate p", "estimate v", "variance"];

/// Estimates of position and velocity and their covariance [[pp, pv], [pv, vv]].
struct Filter {
    p: f64,
    v: f64,
    pp: f64,
    pv: f64,
    vv: f64,
}

impl Filter {
    fn new(position: f64, velocity: f64, variance: f64) -> Filter {
        Filter { p: position, v: velocity, pp: variance, pv: 0.0, vv: variance }
    }

    /// Move on one time step: p = p + v, and P = F P F^T + Q with F = [[1, 1], [0, 1]].
    fn predict(&mut self, q_position: f64, q_velocity: f64) {
        self.p += self.v;
        let next_pp = self.pp + 2.0 * self.pv + self.vv + q_position;
        let next_pv = self.pv + self.vv;
        let next_vv = self.vv + q_velocity;
        self.pp = next_pp;
        self.pv = next_pv;
        self.vv = next_vv;
    }

    /// Correct the prediction with a reading of the position whose variance is r. Returns the gain.
    fn update(&mut self, z: f64, r: f64) -> f64 {
        let s = self.pp + r; // the variance of the difference between reading and prediction
        let k_p = self.pp / s;
        let k_v = self.pv / s;
        let innovation = z - self.p;
        self.p += k_p * innovation;
        self.v += k_v * innovation;
        // P = (I - K H) P, with H = [1, 0]: the reading only sees the position.
        let next_vv = self.vv - k_v * self.pv;
        let next_pv = (1.0 - k_p) * self.pv;
        let next_pp = (1.0 - k_p) * self.pp;
        self.pp = next_pp;
        self.pv = next_pv;
        self.vv = next_vv;
        k_p
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "No reading");
    let readings = &input["readings"];
    let steps = readings.len();
    let mut values = Vec::new();
    let mut first = vec![Json::Null];
    for reading in readings.as_array() {
        first.push(reading.clone());
    }
    values.push(Json::Array(first));
    for _ in 1..ROWS.len() {
        values.push(Json::Array(vec![Json::Null; steps + 1]));
    }
    let columns: Vec<String> = (0..=steps).map(|k| k.to_string()).collect();
    let mut table = t.grid(
        "filter",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", Json::from(ROWS)),
            ("col_labels", Json::from(columns)),
        ]),
    );
    let track = t.plot("track", &["truth", "reading", "estimate"], "time", "position");
    let spread = t.plot("uncertainty", &["variance"], "time", "position variance");

    let mut kalman = Filter::new(input["position"].as_f64(), input["velocity"].as_f64(), input["variance"].as_f64());
    table.set_real(4, 0, kalman.p);
    table.set_real(5, 0, kalman.v);
    table.set_real(6, 0, kalman.pp);
    track.add("estimate", 0, kalman.p);
    spread.add("variance", 0, kalman.pp);
    let truth = &input["truth"];
    for k in 1..=steps {
        track.add("truth", k, truth[k - 1].as_f64());
        kalman.predict(input["q_position"].as_f64(), input["q_velocity"].as_f64());
        table.set_real(1, k, kalman.p);
        table.set_real(2, k, kalman.pp);
        spread.add("variance", k as f64 - 0.5, kalman.pp);
        if readings[k - 1].is_null() {
            // No reading this step: the prediction is all there is, and its uncertainty stands.
            table.mark(0, k, "rejected");
        } else {
            let z = table.get_real(0, k);
            track.add("reading", k, z);
            let gain = kalman.update(z, input["r"].as_f64());
            table.set_real(3, k, gain);
        }
        table.set_real(4, k, kalman.p);
        table.set_real(5, k, kalman.v);
        table.set_real(6, k, kalman.pp);
        track.add("estimate", k, kalman.p);
        spread.add("variance", k, kalman.pp);
    }
}
