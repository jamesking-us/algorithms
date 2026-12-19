// Edge detection (Canny) and the Hough transform on a small grey image.
//
// Canny: blur the image a little, so that single noisy pixels do not look like edges; measure the gradient
// at every pixel with the Sobel filters; keep only pixels whose gradient is at least as strong as both
// neighbours across the edge (non-maximum suppression), which thins every edge to one pixel; then call a
// pixel strong above the high threshold and weak above the low one, and keep a weak pixel only if a chain of
// weak pixels joins it to a strong one (hysteresis). Hough: every edge pixel votes for each line through it,
// written as x cos(theta) + y sin(theta) = rho; lines that many pixels lie on collect many votes.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Image = std::vector<std::vector<double>>;
using Kernel = std::array<std::array<int, 3>, 3>;

constexpr Kernel GAUSS = {{{1, 2, 1}, {2, 4, 2}, {1, 2, 1}}};  // weights out of 16
constexpr Kernel SOBEL_X = {{{-1, 0, 1}, {-2, 0, 2}, {-1, 0, 1}}};
constexpr Kernel SOBEL_Y = {{{-1, -2, -1}, {0, 0, 0}, {1, 2, 1}}};
constexpr double TAN_22_5 = 0.41421356237309503;  // tan(22.5 degrees): below this slope the gradient counts as horizontal
constexpr double TAN_67_5 = 2.414213562373095;    // tan(67.5 degrees): above this it counts as vertical
constexpr int ANGLES = 12;                        // theta = 0, 15, ..., 165 degrees
constexpr int STEP = 15;
constexpr int SHARP = 3;  // field samples along each side of a pixel, so that pixels show as blocks

std::vector<double> table(bool sine) {
  std::vector<double> out;
  for (int k = 0; k < ANGLES; k++) {
    const double angle = k * fmath::PI / ANGLES;
    out.push_back(sine ? fmath::sin(angle) : fmath::cos(angle));
  }
  return out;
}

const std::vector<double> COS = table(false);
const std::vector<double> SIN = table(true);

double& at(Image& a, int r, int c) { return a[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]; }
double at(const Image& a, int r, int c) { return a[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]; }

// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  while (true) {
    const double next = 0.5 * (r + x / r);
    if (next >= r) return r;
    r = next;
  }
}

// A value that is never negative, rounded to one decimal place for display.
double tenths(double value) { return static_cast<int>(value * 10.0 + 0.5) / 10.0; }

// The image filtered with a 3x3 kernel, divided by scale. The outermost pixels are copied (blur) or 0.
Image filtered(const Image& image, const Kernel& kernel, double scale) {
  const int h = static_cast<int>(image.size()), w = static_cast<int>(image[0].size());
  Image out(static_cast<std::size_t>(h), std::vector<double>(static_cast<std::size_t>(w), 0.0));
  for (int r = 0; r < h; r++)
    for (int c = 0; c < w; c++) at(out, r, c) = scale > 1.0 ? at(image, r, c) : 0.0;
  for (int r = 1; r < h - 1; r++) {
    for (int c = 1; c < w - 1; c++) {
      double total = 0.0;
      for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
          total += static_cast<double>(kernel[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)]) *
                   at(image, r - 1 + i, c - 1 + j);
      at(out, r, c) = total / scale;
    }
  }
  return out;
}

// The step (dr, dc) to the neighbour across the edge, along the gradient, rounded to one of four directions.
std::pair<int, int> across(double gx, double gy) {
  const double ax = std::abs(gx), ay = std::abs(gy);
  if (ay <= TAN_22_5 * ax) return {0, 1};  // the gradient runs left to right: the edge is vertical
  if (ay >= TAN_67_5 * ax) return {1, 0};  // the gradient runs up and down: the edge is horizontal
  return gx * gy > 0.0 ? std::pair<int, int>{1, 1} : std::pair<int, int>{1, -1};
}

// Non-maximum suppression: keep a pixel only where its gradient is at least as strong as both neighbours
// across the edge (strictly stronger than the one before, so that a two-pixel ridge keeps one pixel).
Image thin(const Image& magnitude, const Image& gx, const Image& gy) {
  const int h = static_cast<int>(magnitude.size()), w = static_cast<int>(magnitude[0].size());
  Image out(static_cast<std::size_t>(h), std::vector<double>(static_cast<std::size_t>(w), 0.0));
  for (int r = 1; r < h - 1; r++) {
    for (int c = 1; c < w - 1; c++) {
      const auto [dr, dc] = across(at(gx, r, c), at(gy, r, c));
      const double m = at(magnitude, r, c);
      if (m > at(magnitude, r - dr, c - dc) && m >= at(magnitude, r + dr, c + dc)) at(out, r, c) = m;
    }
  }
  return out;
}

// Find strong and weak pixels and keep the weak ones joined to a strong one. Returns the edge pixels.
std::vector<std::pair<int, int>> hysteresis(TracedPlane& picture, const Image& thinned, double low, double high,
                                            Tracer& t) {
  const int h = static_cast<int>(thinned.size()), w = static_cast<int>(thinned[0].size());
  std::vector<std::vector<int>> point(static_cast<std::size_t>(h), std::vector<int>(static_cast<std::size_t>(w), -1));
  std::vector<int> strong, weak;
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w; c++) {
      if (at(thinned, r, c) >= low) {
        const int p = picture.add(c, h - 1 - r);
        point[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = p;
        (at(thinned, r, c) >= high ? strong : weak).push_back(p);
      }
    }
  }
  picture.mark_all(strong, "done");
  picture.mark_all(weak, "frontier");
  t.set("strong", static_cast<int>(strong.size()));
  t.set("weak", static_cast<int>(weak.size()));
  t.note("Keep each weak pixel that a chain of weak pixels joins to a strong one");
  std::vector<std::vector<bool>> kept(static_cast<std::size_t>(h), std::vector<bool>(static_cast<std::size_t>(w)));
  std::deque<std::pair<int, int>> queue;
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w; c++) {
      kept[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = at(thinned, r, c) >= high;
      if (at(thinned, r, c) >= high) queue.emplace_back(r, c);
    }
  }
  while (!queue.empty()) {
    const auto [r, c] = queue.front();
    queue.pop_front();
    for (int dr = -1; dr <= 1; dr++) {
      for (int dc = -1; dc <= 1; dc++) {
        const int nr = r + dr, nc = c + dc;
        if (nr < 0 || nr >= h || nc < 0 || nc >= w) continue;
        const auto ur = static_cast<std::size_t>(nr), uc = static_cast<std::size_t>(nc);
        if (point[ur][uc] >= 0 && !kept[ur][uc]) {
          kept[ur][uc] = true;
          picture.mark(point[ur][uc], "done");
          queue.emplace_back(nr, nc);
        }
      }
    }
  }
  std::vector<int> lonely;
  std::vector<std::pair<int, int>> edges;
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w; c++) {
      const auto ur = static_cast<std::size_t>(r), uc = static_cast<std::size_t>(c);
      if (point[ur][uc] < 0) continue;
      if (kept[ur][uc])
        edges.emplace_back(r, c);
      else
        lonely.push_back(point[ur][uc]);
    }
  }
  if (!lonely.empty()) {
    picture.mark_all(lonely, "rejected");
    picture.remove_all(lonely);
  }
  t.set("edge pixels", static_cast<int>(strong.size() + weak.size() - lonely.size()));
  return edges;
}

// The smallest whole number at least as large as the image's diagonal: no rho is larger.
int reach(int h, int w) {
  int d = 0;
  while (d * d < (w - 1) * (w - 1) + (h - 1) * (h - 1)) d++;
  return d;
}

using Votes = std::vector<std::vector<int>>;

// Every edge pixel votes once for each angle. Returns the accumulator, indexed [angle][rho + w - 1].
Votes hough(TracedPlane& votes, const std::vector<std::pair<int, int>>& edges, int h, int w, Tracer& t) {
  const int lowest = 1 - w;  // x cos(theta) + y sin(theta) is never below -(w - 1), since sin(theta) >= 0
  const int bins = reach(h, w) - lowest + 1;
  Votes acc(ANGLES, std::vector<int>(static_cast<std::size_t>(bins), 0));
  for (std::size_t n = 0; n < edges.size(); n++) {
    const auto [r, c] = edges[n];
    const double x = c, y = h - 1 - r;
    for (int k = 0; k < ANGLES; k++) {
      const double rho = x * COS[static_cast<std::size_t>(k)] + y * SIN[static_cast<std::size_t>(k)];
      acc[static_cast<std::size_t>(k)][static_cast<std::size_t>(static_cast<int>(std::floor(rho + 0.5)) - lowest)] += 1;
    }
    if (n + 1 == edges.size() || edges[n + 1].first != r) {  // show the votes after each row of the image
      votes.set_field(
          ANGLES, bins,
          [&](double a, double p) {
            return static_cast<double>(acc[static_cast<std::size_t>(static_cast<int>(a + 0.5) / STEP)]
                                          [static_cast<std::size_t>(static_cast<int>(p - lowest + 0.5))]);
          },
          false, 0, h);
      t.set("votes cast", static_cast<int>(n + 1) * ANGLES);
    }
  }
  return acc;
}

// Up to `count` (angle, rho bin) cells with the most votes, at least `least`, none next to one already taken
// (the angle wraps round). Ties go to the smaller angle, then the smaller rho.
std::vector<std::pair<int, int>> strongest(const Votes& acc, int count, int least) {
  std::vector<std::pair<int, int>> taken;
  for (int n = 0; n < count; n++) {
    std::optional<std::pair<int, int>> pick;
    int most = least - 1;
    for (int k = 0; k < ANGLES; k++) {
      const auto& row = acc[static_cast<std::size_t>(k)];
      for (int b = 0; b < static_cast<int>(row.size()); b++) {
        bool near = false;
        for (const auto& [tk, tb] : taken) {
          const int dk = (k - tk + ANGLES) % ANGLES;
          if ((dk <= 1 || dk == ANGLES - 1) && std::abs(b - tb) <= 1) near = true;
        }
        if (row[static_cast<std::size_t>(b)] > most && !near) {
          pick = std::pair<int, int>{k, b};
          most = row[static_cast<std::size_t>(b)];
        }
      }
    }
    if (!pick) break;
    taken.push_back(*pick);
  }
  return taken;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Edge");
  t.legend("frontier", "Weak, not yet joined");
  t.legend("rejected", "Weak, alone");
  t.legend("target", "Line found");
  Image image;
  for (const Json& row : input["image"].as_array()) {
    std::vector<double> values;
    for (const Json& x : row.as_array()) values.push_back(x.as_double());
    image.push_back(values);
  }
  const int h = static_cast<int>(image.size()), w = static_cast<int>(image[0].size());
  if (input.contains("noise") && input["noise"].as_int() > 0) {
    Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
    const int spread = static_cast<int>(input["noise"].as_int());
    for (int r = 0; r < h; r++) {
      for (int c = 0; c < w; c++) {
        const int draw = prng.next_int(2 * spread + 1);
        const double shaken = at(image, r, c) + draw - spread;
        at(image, r, c) = static_cast<double>(std::min(9, std::max(0, static_cast<int>(shaken))));
      }
    }
  }
  TracedPlane picture =
      t.plane("picture", Json(Json::Object{{"x_min", -0.5}, {"x_max", w - 0.5}, {"y_min", -0.5}, {"y_max", h - 0.5}}));
  TracedPlane votes = t.plane("votes", Json(Json::Object{{"x_min", 0},
                                                         {"x_max", (ANGLES - 1) * STEP},
                                                         {"y_min", 1 - w},
                                                         {"y_max", reach(h, w)},
                                                         {"x_label", "theta (degrees)"},
                                                         {"y_label", "rho"}}));

  // Colour the picture with a, row 0 along the top, each pixel a square block, to one decimal place.
  const auto show = [&](const Image& a, double hi) {
    picture.set_field(
        SHARP * w, SHARP * h,
        [&](double x, double y) {
          return tenths(at(a, h - 1 - std::min(h - 1, static_cast<int>(y + 0.5)), std::min(w - 1, static_cast<int>(x + 0.5))));
        },
        false, 0, hi);
  };

  show(image, 9);
  t.note("Blur with weights 1 2 1 / 2 4 2 / 1 2 1, out of 16, so that single noisy pixels count for less");
  const Image blurred = filtered(image, GAUSS, 16.0);
  show(blurred, 9);
  const Image gx = filtered(blurred, SOBEL_X, 1.0);
  const Image gy = filtered(blurred, SOBEL_Y, 1.0);
  Image magnitude(static_cast<std::size_t>(h), std::vector<double>(static_cast<std::size_t>(w), 0.0));
  for (int r = 0; r < h; r++)
    for (int c = 0; c < w; c++) {
      const double sx = at(gx, r, c) * at(gx, r, c);
      const double sy = at(gy, r, c) * at(gy, r, c);
      at(magnitude, r, c) = square_root(sx + sy);
    }
  t.note("Sobel: the gradient's strength at each pixel");
  show(magnitude, 36);
  t.note("Keep only pixels at least as strong as both neighbours across the edge");
  const Image thinned = thin(magnitude, gx, gy);
  show(thinned, 36);
  const int low = static_cast<int>(input["low"].as_int()), high = static_cast<int>(input["high"].as_int());
  t.set("low", low);
  t.set("high", high);
  const std::vector<std::pair<int, int>> edges = hysteresis(picture, thinned, low, high, t);
  show(image, 9);

  t.note("Hough: each edge pixel votes for every line through it, one per angle");
  const Votes acc = hough(votes, edges, h, w, t);
  for (const auto& [k, b] : strongest(acc, static_cast<int>(input["lines"].as_int()), static_cast<int>(input["votes"].as_int()))) {
    const int rho = b + 1 - w;
    const double cosine = COS[static_cast<std::size_t>(k)], sine = SIN[static_cast<std::size_t>(k)];
    const int found = votes.add(k * STEP, rho,
                                std::to_string(acc[static_cast<std::size_t>(k)][static_cast<std::size_t>(b)]) + " votes",
                                "diamond");
    votes.mark(found, "target");
    std::vector<std::pair<double, double>> ends;
    if (std::abs(sine) >= std::abs(cosine)) {  // closer to horizontal: run across from left to right
      ends = {{-0.5, (rho + 0.5 * cosine) / sine}, {w - 0.5, (rho - (w - 0.5) * cosine) / sine}};
    } else {
      ends = {{(rho + 0.5 * sine) / cosine, -0.5}, {(rho - (h - 0.5) * sine) / cosine, h - 0.5}};
    }
    picture.path("theta " + std::to_string(k * STEP) + ", rho " + std::to_string(rho), ends, false, "target");
  }
}

ALGOVIZ_TOPIC("geometry/edge-detection", run)

}  // namespace
