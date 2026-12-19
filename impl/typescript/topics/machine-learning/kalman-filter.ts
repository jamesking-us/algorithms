// Kalman filter: track position and velocity from noisy position readings by alternating a prediction and a correction.
//
// The state is the position p and velocity v, with a 2-by-2 covariance P saying how uncertain they are.
// Predict: the object moves on at its velocity for one time step, p = p + v, and the uncertainty grows: P becomes
// F P F^T + Q, where Q is how much the motion itself can wander. Update: a reading z of the position arrives
// with variance r. The gain K = P_pp / (P_pp + r) says how far to trust it over the prediction; the estimate
// moves K of the way towards z, the velocity is corrected through the covariance, and the uncertainty shrinks.
import type { Tracer } from '#algoviz';

const ROWS = ['reading z', 'predicted p', 'predicted var', 'gain K', 'estimate p', 'estimate v', 'variance'];

/** Estimates of position and velocity and their covariance [[pp, pv], [pv, vv]]. */
class Filter {
  p: number;
  v: number;
  pp: number;
  pv: number;
  vv: number;

  constructor(position: number, velocity: number, variance: number) {
    this.p = position;
    this.v = velocity;
    this.pp = variance;
    this.pv = 0.0;
    this.vv = variance;
  }

  /** Move on one time step: p = p + v, and P = F P F^T + Q with F = [[1, 1], [0, 1]]. */
  predict(qPosition: number, qVelocity: number): void {
    this.p = this.p + this.v;
    const pp = this.pp + 2.0 * this.pv + this.vv + qPosition;
    const pv = this.pv + this.vv;
    const vv = this.vv + qVelocity;
    this.pp = pp;
    this.pv = pv;
    this.vv = vv;
  }

  /** Correct the prediction with a reading of the position whose variance is r. Returns the gain. */
  update(z: number, r: number): number {
    const s = this.pp + r; // the variance of the difference between reading and prediction
    const kP = this.pp / s;
    const kV = this.pv / s;
    const innovation = z - this.p;
    this.p = this.p + kP * innovation;
    this.v = this.v + kV * innovation;
    // P = (I - K H) P, with H = [1, 0]: the reading only sees the position.
    const vv = this.vv - kV * this.pv;
    const pv = (1.0 - kP) * this.pv;
    const pp = (1.0 - kP) * this.pp;
    this.pp = pp;
    this.pv = pv;
    this.vv = vv;
    return kP;
  }
}

interface Input {
  readings: (number | null)[];
  truth: number[];
  position: number;
  velocity: number;
  variance: number;
  q_position: number;
  q_velocity: number;
  r: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'No reading');
  const readings = input.readings;
  const steps = readings.length;
  const values: (number | null)[][] = [[null, ...readings]];
  for (let r = 0; r < ROWS.length - 1; r++) {
    values.push(new Array<number | null>(steps + 1).fill(null));
  }
  const colLabels: string[] = [];
  for (let k = 0; k < steps + 1; k++) {
    colLabels.push(String(k));
  }
  const table = t.grid('filter', { values, row_labels: ROWS, col_labels: colLabels });
  const track = t.plot('track', ['truth', 'reading', 'estimate'], 'time', 'position');
  const spread = t.plot('uncertainty', ['variance'], 'time', 'position variance');

  const kalman = new Filter(input.position, input.velocity, input.variance);
  table.setReal(4, 0, kalman.p);
  table.setReal(5, 0, kalman.v);
  table.setReal(6, 0, kalman.pp);
  track.add('estimate', 0, kalman.p);
  spread.add('variance', 0, kalman.pp);
  const truth = input.truth;
  for (let k = 1; k < steps + 1; k++) {
    track.add('truth', k, truth[k - 1]);
    kalman.predict(input.q_position, input.q_velocity);
    table.setReal(1, k, kalman.p);
    table.setReal(2, k, kalman.pp);
    spread.add('variance', k - 0.5, kalman.pp);
    if (readings[k - 1] === null) {
      // No reading this step: the prediction is all there is, and its uncertainty stands.
      table.mark(0, k, 'rejected');
    } else {
      const z = table.getReal(0, k);
      track.add('reading', k, z);
      const gain = kalman.update(z, input.r);
      table.setReal(3, k, gain);
    }
    table.setReal(4, k, kalman.p);
    table.setReal(5, k, kalman.v);
    table.setReal(6, k, kalman.pp);
    track.add('estimate', k, kalman.p);
    spread.add('variance', k, kalman.pp);
  }
}
