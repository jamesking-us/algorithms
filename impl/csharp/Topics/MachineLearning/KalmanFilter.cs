// Kalman filter: track position and velocity from noisy position readings by alternating a prediction and a correction.
//
// The state is the position p and velocity v, with a 2-by-2 covariance P saying how uncertain they are.
// Predict: the object moves on at its velocity for one time step, p = p + v, and the uncertainty grows: P becomes
// F P F^T + Q, where Q is how much the motion itself can wander. Update: a reading z of the position arrives
// with variance r. The gain K = P_pp / (P_pp + r) says how far to trust it over the prediction; the estimate
// moves K of the way towards z, the velocity is corrected through the covariance, and the uncertainty shrinks.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class KalmanFilter
{
    private static readonly string[] Rows = ["reading z", "predicted p", "predicted var", "gain K", "estimate p", "estimate v", "variance"];

    /// <summary>Estimates of position and velocity and their covariance [[pp, pv], [pv, vv]].</summary>
    public sealed class Filter(double position, double velocity, double variance)
    {
        public double P = position;
        public double V = velocity;
        public double Pp = variance;
        public double Pv = 0.0;
        public double Vv = variance;

        /// <summary>Move on one time step: p = p + v, and P = F P F^T + Q with F = [[1, 1], [0, 1]].</summary>
        public void Predict(double qPosition, double qVelocity)
        {
            P = P + V;
            double pp = Pp + 2.0 * Pv + Vv + qPosition;
            double pv = Pv + Vv;
            double vv = Vv + qVelocity;
            Pp = pp;
            Pv = pv;
            Vv = vv;
        }

        /// <summary>Correct the prediction with a reading of the position whose variance is r. Returns the gain.</summary>
        public double Update(double z, double r)
        {
            double s = Pp + r; // the variance of the difference between reading and prediction
            double kP = Pp / s;
            double kV = Pv / s;
            double innovation = z - P;
            P = P + kP * innovation;
            V = V + kV * innovation;
            // P = (I - K H) P, with H = [1, 0]: the reading only sees the position.
            double vv = Vv - kV * Pv;
            double pv = (1.0 - kP) * Pv;
            double pp = (1.0 - kP) * Pp;
            Pp = pp;
            Pv = pv;
            Vv = vv;
            return kP;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "No reading");
        JsonElement readings = input.GetProperty("readings");
        int steps = readings.GetArrayLength();
        var values = new List<JsonElement?[]> { readings.EnumerateArray().Select(z => (JsonElement?)z).Prepend(null).ToArray() };
        for (int r = 1; r < Rows.Length; r++)
        {
            values.Add(new JsonElement?[steps + 1]);
        }
        TracedGrid table = t.Grid("filter", JsonSerializer.SerializeToElement(new
        {
            values,
            row_labels = Rows,
            col_labels = Enumerable.Range(0, steps + 1).Select(k => k.ToString()).ToArray(),
        }));
        TracedPlot track = t.Plot("track", ["truth", "reading", "estimate"], "time", "position");
        TracedPlot spread = t.Plot("uncertainty", ["variance"], "time", "position variance");

        var kalman = new Filter(input.GetProperty("position").GetDouble(), input.GetProperty("velocity").GetDouble(),
            input.GetProperty("variance").GetDouble());
        table.SetReal(4, 0, kalman.P);
        table.SetReal(5, 0, kalman.V);
        table.SetReal(6, 0, kalman.Pp);
        track.Add("estimate", 0, kalman.P);
        spread.Add("variance", 0, kalman.Pp);
        JsonElement truth = input.GetProperty("truth");
        for (int k = 1; k <= steps; k++)
        {
            track.Add("truth", k, truth[k - 1].GetDouble());
            kalman.Predict(input.GetProperty("q_position").GetDouble(), input.GetProperty("q_velocity").GetDouble());
            table.SetReal(1, k, kalman.P);
            table.SetReal(2, k, kalman.Pp);
            spread.Add("variance", k - 0.5, kalman.Pp);
            if (readings[k - 1].ValueKind == JsonValueKind.Null)
            {
                // No reading this step: the prediction is all there is, and its uncertainty stands.
                table.Mark(0, k, "rejected");
            }
            else
            {
                double z = table.GetReal(0, k);
                track.Add("reading", k, z);
                double gain = kalman.Update(z, input.GetProperty("r").GetDouble());
                table.SetReal(3, k, gain);
            }
            table.SetReal(4, k, kalman.P);
            table.SetReal(5, k, kalman.V);
            table.SetReal(6, k, kalman.Pp);
            track.Add("estimate", k, kalman.P);
            spread.Add("variance", k, kalman.Pp);
        }
    }
}
