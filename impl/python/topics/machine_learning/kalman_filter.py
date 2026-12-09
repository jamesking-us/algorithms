"""Kalman filter: track position and velocity from noisy position readings by alternating a prediction and a correction.

The state is the position p and velocity v, with a 2-by-2 covariance P saying how uncertain they are.
Predict: the object moves on at its velocity for one time step, p = p + v, and the uncertainty grows: P becomes
F P F^T + Q, where Q is how much the motion itself can wander. Update: a reading z of the position arrives
with variance r. The gain K = P_pp / (P_pp + r) says how far to trust it over the prediction; the estimate
moves K of the way towards z, the velocity is corrected through the covariance, and the uncertainty shrinks.
"""

from algoviz import TracedGrid, TracedPlot, Tracer

ROWS = ["reading z", "predicted p", "predicted var", "gain K", "estimate p", "estimate v", "variance"]


class Filter:
    """Estimates of position and velocity and their covariance [[pp, pv], [pv, vv]]."""

    def __init__(self, position: float, velocity: float, variance: float) -> None:
        self.p = position
        self.v = velocity
        self.pp = variance
        self.pv = 0.0
        self.vv = variance

    def predict(self, q_position: float, q_velocity: float) -> None:
        """Move on one time step: p = p + v, and P = F P F^T + Q with F = [[1, 1], [0, 1]]."""
        self.p = self.p + self.v
        pp = self.pp + 2.0 * self.pv + self.vv + q_position
        pv = self.pv + self.vv
        vv = self.vv + q_velocity
        self.pp = pp
        self.pv = pv
        self.vv = vv

    def update(self, z: float, r: float) -> float:
        """Correct the prediction with a reading of the position whose variance is r. Returns the gain."""
        s = self.pp + r  # the variance of the difference between reading and prediction
        k_p = self.pp / s
        k_v = self.pv / s
        innovation = z - self.p
        self.p = self.p + k_p * innovation
        self.v = self.v + k_v * innovation
        # P = (I - K H) P, with H = [1, 0]: the reading only sees the position.
        vv = self.vv - k_v * self.pv
        pv = (1.0 - k_p) * self.pv
        pp = (1.0 - k_p) * self.pp
        self.pp = pp
        self.pv = pv
        self.vv = vv
        return k_p


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "No reading")
    readings = input["readings"]
    steps = len(readings)
    values = [[None] + readings] + [[None] * (steps + 1) for _ in range(len(ROWS) - 1)]
    table = t.grid("filter", {"values": values, "row_labels": ROWS, "col_labels": [str(k) for k in range(steps + 1)]})
    track = t.plot("track", ["truth", "reading", "estimate"], "time", "position")
    spread = t.plot("uncertainty", ["variance"], "time", "position variance")

    kalman = Filter(input["position"], input["velocity"], input["variance"])
    table.set_real(4, 0, kalman.p)
    table.set_real(5, 0, kalman.v)
    table.set_real(6, 0, kalman.pp)
    track.add("estimate", 0, kalman.p)
    spread.add("variance", 0, kalman.pp)
    truth = input["truth"]
    for k in range(1, steps + 1):
        track.add("truth", k, truth[k - 1])
        kalman.predict(input["q_position"], input["q_velocity"])
        table.set_real(1, k, kalman.p)
        table.set_real(2, k, kalman.pp)
        spread.add("variance", k - 0.5, kalman.pp)
        if readings[k - 1] is None:
            # No reading this step: the prediction is all there is, and its uncertainty stands.
            table.mark(0, k, "rejected")
        else:
            z = table.get_real(0, k)
            track.add("reading", k, z)
            gain = kalman.update(z, input["r"])
            table.set_real(3, k, gain)
        table.set_real(4, k, kalman.p)
        table.set_real(5, k, kalman.v)
        table.set_real(6, k, kalman.pp)
        track.add("estimate", k, kalman.p)
        spread.add("variance", k, kalman.pp)
