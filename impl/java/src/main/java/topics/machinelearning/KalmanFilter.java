// Kalman filter: track position and velocity from noisy position readings by alternating a prediction and a correction.
//
// The state is the position p and velocity v, with a 2-by-2 covariance P saying how uncertain they are.
// Predict: the object moves on at its velocity for one time step, p = p + v, and the uncertainty grows: P becomes
// F P F^T + Q, where Q is how much the motion itself can wander. Update: a reading z of the position arrives
// with variance r. The gain K = P_pp / (P_pp + r) says how far to trust it over the prediction; the estimate
// moves K of the way towards z, the velocity is corrected through the covariance, and the uncertainty shrinks.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class KalmanFilter {
    private KalmanFilter() {}

    private static final String ROWS =
            "[\"reading z\", \"predicted p\", \"predicted var\", \"gain K\", \"estimate p\", \"estimate v\", \"variance\"]";

    /** Estimates of position and velocity and their covariance [[pp, pv], [pv, vv]]. */
    static final class Filter {
        double p;
        double v;
        double pp;
        double pv;
        double vv;

        Filter(double position, double velocity, double variance) {
            p = position;
            v = velocity;
            pp = variance;
            pv = 0.0;
            vv = variance;
        }

        /** Move on one time step: p = p + v, and P = F P F^T + Q with F = [[1, 1], [0, 1]]. */
        void predict(double qPosition, double qVelocity) {
            p = p + v;
            double nextPp = pp + 2.0 * pv + vv + qPosition;
            double nextPv = pv + vv;
            double nextVv = vv + qVelocity;
            pp = nextPp;
            pv = nextPv;
            vv = nextVv;
        }

        /** Correct the prediction with a reading of the position whose variance is r. Returns the gain. */
        double update(double z, double r) {
            double s = pp + r; // the variance of the difference between reading and prediction
            double kP = pp / s;
            double kV = pv / s;
            double innovation = z - p;
            p = p + kP * innovation;
            v = v + kV * innovation;
            // P = (I - K H) P, with H = [1, 0]: the reading only sees the position.
            double nextVv = vv - kV * pv;
            double nextPv = (1.0 - kP) * pv;
            double nextPp = (1.0 - kP) * pp;
            pp = nextPp;
            pv = nextPv;
            vv = nextVv;
            return kP;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "No reading");
        List<Json> readings = input.get("readings").asList();
        int steps = readings.size();
        List<String> first = new ArrayList<>(List.of("null"));
        List<String> empty = new ArrayList<>();
        List<String> columns = new ArrayList<>();
        for (int k = 0; k <= steps; k++) {
            if (k > 0) {
                Json reading = readings.get(k - 1);
                first.add(reading.isNull() ? "null" : Double.toString(reading.asDouble()));
            }
            empty.add("null");
            columns.add("\"" + k + "\"");
        }
        List<String> values = new ArrayList<>(List.of("[" + String.join(", ", first) + "]"));
        for (int r = 1; r < 7; r++) {
            values.add("[" + String.join(", ", empty) + "]");
        }
        TracedGrid table = t.grid("filter", Json.parse("{\"values\": [" + String.join(", ", values) + "], \"row_labels\": "
                + ROWS + ", \"col_labels\": [" + String.join(", ", columns) + "]}"));
        TracedPlot track = t.plot("track", List.of("truth", "reading", "estimate"), "time", "position");
        TracedPlot spread = t.plot("uncertainty", List.of("variance"), "time", "position variance");

        Filter kalman = new Filter(input.get("position").asDouble(), input.get("velocity").asDouble(), input.get("variance").asDouble());
        table.setReal(4, 0, kalman.p);
        table.setReal(5, 0, kalman.v);
        table.setReal(6, 0, kalman.pp);
        track.add("estimate", 0, kalman.p);
        spread.add("variance", 0, kalman.pp);
        Json truth = input.get("truth");
        for (int k = 1; k <= steps; k++) {
            track.add("truth", k, truth.get(k - 1).asDouble());
            kalman.predict(input.get("q_position").asDouble(), input.get("q_velocity").asDouble());
            table.setReal(1, k, kalman.p);
            table.setReal(2, k, kalman.pp);
            spread.add("variance", k - 0.5, kalman.pp);
            if (readings.get(k - 1).isNull()) {
                // No reading this step: the prediction is all there is, and its uncertainty stands.
                table.mark(0, k, "rejected");
            } else {
                double z = table.getReal(0, k);
                track.add("reading", k, z);
                double gain = kalman.update(z, input.get("r").asDouble());
                table.setReal(3, k, gain);
            }
            table.setReal(4, k, kalman.p);
            table.setReal(5, k, kalman.v);
            table.setReal(6, k, kalman.pp);
            track.add("estimate", k, kalman.p);
            spread.add("variance", k, kalman.pp);
        }
    }
}
