// Kalman filter: track position and velocity from noisy position readings by alternating a prediction and a correction.
//
// The state is the position p and velocity v, with a 2-by-2 covariance P saying how uncertain they are.
// Predict: the object moves on at its velocity for one time step, p = p + v, and the uncertainty grows: P becomes
// F P F^T + Q, where Q is how much the motion itself can wander. Update: a reading z of the position arrives
// with variance r. The gain K = P_pp / (P_pp + r) says how far to trust it over the prediction; the estimate
// moves K of the way towards z, the velocity is corrected through the covariance, and the uncertainty shrinks.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::vector<std::string> ROWS = {"reading z", "predicted p", "predicted var", "gain K", "estimate p", "estimate v", "variance"};

// Estimates of position and velocity and their covariance [[pp, pv], [pv, vv]].
class Filter {
 public:
  Filter(double position, double velocity, double variance) : p(position), v(velocity), pp(variance), pv(0.0), vv(variance) {}

  // Move on one time step: p = p + v, and P = F P F^T + Q with F = [[1, 1], [0, 1]].
  void predict(double q_position, double q_velocity) {
    p = p + v;
    const double next_pp = pp + 2.0 * pv + vv + q_position;
    const double next_pv = pv + vv;
    const double next_vv = vv + q_velocity;
    pp = next_pp;
    pv = next_pv;
    vv = next_vv;
  }

  // Correct the prediction with a reading of the position whose variance is r. Returns the gain.
  double update(double z, double r) {
    const double s = pp + r;  // the variance of the difference between reading and prediction
    const double k_p = pp / s;
    const double k_v = pv / s;
    const double innovation = z - p;
    p = p + k_p * innovation;
    v = v + k_v * innovation;
    // P = (I - K H) P, with H = [1, 0]: the reading only sees the position.
    const double next_vv = vv - k_v * pv;
    const double next_pv = (1.0 - k_p) * pv;
    const double next_pp = (1.0 - k_p) * pp;
    pp = next_pp;
    pv = next_pv;
    vv = next_vv;
    return k_p;
  }

  double p;
  double v;
  double pp;
  double pv;
  double vv;
};

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "No reading");
  const Json& readings = input["readings"];
  const int steps = static_cast<int>(readings.size());
  Json::Array values;
  Json::Array first{Json()};
  for (const Json& reading : readings.as_array()) first.push_back(reading);
  values.push_back(Json(first));
  for (std::size_t r = 1; r < ROWS.size(); r++) values.push_back(Json(Json::Array(static_cast<std::size_t>(steps + 1), Json())));
  std::vector<std::string> columns;
  for (int k = 0; k <= steps; k++) columns.push_back(std::to_string(k));
  TracedGrid table =
      t.grid("filter", Json(Json::Object{{"values", Json(values)}, {"row_labels", Json(ROWS)}, {"col_labels", Json(columns)}}));
  TracedPlot track = t.plot("track", {"truth", "reading", "estimate"}, "time", "position");
  TracedPlot spread = t.plot("uncertainty", {"variance"}, "time", "position variance");

  Filter kalman(input["position"].as_double(), input["velocity"].as_double(), input["variance"].as_double());
  table.set_real(4, 0, kalman.p);
  table.set_real(5, 0, kalman.v);
  table.set_real(6, 0, kalman.pp);
  track.add("estimate", 0, kalman.p);
  spread.add("variance", 0, kalman.pp);
  const Json& truth = input["truth"];
  for (int k = 1; k <= steps; k++) {
    track.add("truth", k, truth[k - 1].as_double());
    kalman.predict(input["q_position"].as_double(), input["q_velocity"].as_double());
    table.set_real(1, k, kalman.p);
    table.set_real(2, k, kalman.pp);
    spread.add("variance", k - 0.5, kalman.pp);
    if (readings[k - 1].is_null()) {
      // No reading this step: the prediction is all there is, and its uncertainty stands.
      table.mark(0, k, "rejected");
    } else {
      const double z = table.get_real(0, k);
      track.add("reading", k, z);
      const double gain = kalman.update(z, input["r"].as_double());
      table.set_real(3, k, gain);
    }
    table.set_real(4, k, kalman.p);
    table.set_real(5, k, kalman.v);
    table.set_real(6, k, kalman.pp);
    track.add("estimate", k, kalman.p);
    spread.add("variance", k, kalman.pp);
  }
}

ALGOVIZ_TOPIC("machine-learning/kalman-filter", run)

}  // namespace
