// Dithering: show a grey image with black and white pixels only, so that from a distance the greys survive.
//
// Thresholding turns each pixel white if it is at least half grey and black if not, which wipes out every
// shade in between and draws bands. Ordered dithering compares each pixel with its own threshold from a
// repeating 4x4 Bayer matrix, so a grey becomes a fixed pattern with the right share of white. Floyd-Steinberg
// error diffusion goes through the pixels in reading order, rounds each one to black or white, and hands the
// rounding error on to the four neighbours not yet visited: 7/16 to the right, 3/16 below left, 5/16 below and
// 1/16 below right. What one pixel gets wrong, the next ones make up for.
#include <algorithm>
#include <array>
#include <functional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Picture = std::vector<std::vector<double>>;

constexpr int BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
constexpr int SHARES[4][3] = {{0, 1, 7}, {1, -1, 3}, {1, 0, 5}, {1, 1, 1}};  // (down, right, sixteenths) for each neighbour
constexpr int DETAILED_ROWS = 2;  // rows shown pixel by pixel; the rest are shown a row at a time
constexpr double GAP = -0.5;      // the shade of the border between the four pictures
constexpr int SHARP = 3;          // field samples along each side of a pixel, so that pixels show as blocks

double& at(Picture& a, int r, int c) { return a[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]; }
double at(const Picture& a, int r, int c) { return a[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]; }

// White where the grey is at least one half, black elsewhere.
Picture threshold(const Picture& grey) {
  Picture out = grey;
  for (auto& row : out)
    for (double& v : row) v = v >= 0.5 ? 1.0 : 0.0;
  return out;
}

// White where the grey is above the pixel's own threshold from the tiled Bayer matrix.
Picture ordered(const Picture& grey) {
  Picture out = grey;
  for (int r = 0; r < static_cast<int>(grey.size()); r++)
    for (int c = 0; c < static_cast<int>(grey[0].size()); c++)
      at(out, r, c) = at(grey, r, c) > (BAYER[r % 4][c % 4] + 0.5) / 16.0 ? 1.0 : 0.0;
  return out;
}

// Floyd-Steinberg error diffusion in place on the buffer, which starts as the grey image.
Picture diffuse(TracedGrid& buffer, Tracer& t, int h, int w, Picture& shown, const std::function<void()>& update) {
  Picture work(static_cast<std::size_t>(h), std::vector<double>(static_cast<std::size_t>(w), 0.0));
  for (int r = 0; r < h; r++)
    for (int c = 0; c < w; c++) at(work, r, c) = buffer.real_value(r, c);
  Picture out(static_cast<std::size_t>(h), std::vector<double>(static_cast<std::size_t>(w), 0.0));
  for (int r = 0; r < h; r++) {
    const bool detailed = r < DETAILED_ROWS;
    if (r == DETAILED_ROWS) t.note("The other rows go the same way; each is shown when it is done");
    if (!detailed) t.pause();
    for (int c = 0; c < w; c++) {
      const double old = at(work, r, c);
      const double now = old >= 0.5 ? 1.0 : 0.0;
      const double error = old - now;
      at(out, r, c) = now;
      buffer.set_real(r, c, now);
      buffer.mark(r, c, now == 1.0 ? "visited" : "done");
      for (const auto& share : SHARES) {
        const int nr = r + share[0], nc = c + share[1];
        if (nr < h && 0 <= nc && nc < w) {
          at(work, nr, nc) += error * share[2] / 16.0;
          buffer.set_real(nr, nc, at(work, nr, nc));
        }
      }
    }
    if (!detailed) {
      t.resume();
      for (int c = 0; c < w; c++) {
        buffer.set_real(r, c, at(out, r, c));
        buffer.mark(r, c, at(out, r, c) == 1.0 ? "visited" : "done");
      }
    }
    for (int c = 0; c < w; c++) at(shown, r, c) = at(out, r, c);
    update();
  }
  return out;
}

// The share of white pixels, in percent, rounded down.
int white_share(const Picture& picture) {
  int white = 0;
  for (const auto& row : picture)
    for (double v : row)
      if (v == 1.0) white++;
  return white * 100 / static_cast<int>(picture.size() * picture[0].size());
}

// The average grey, in percent of white, rounded down.
int white_share_of_grey(const Picture& grey) {
  double total = 0.0;
  for (const auto& row : grey)
    for (double v : row) total += v;
  return static_cast<int>(total * 100.0 / static_cast<double>(grey.size() * grey[0].size()));
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "White");
  t.legend("done", "Black");
  const int levels = static_cast<int>(input["levels"].as_int());
  Picture grey;
  for (const Json& row : input["image"].as_array()) {
    std::vector<double> values;
    for (const Json& x : row.as_array()) values.push_back(static_cast<double>(x.as_int()) / levels);
    grey.push_back(values);
  }
  const int h = static_cast<int>(grey.size()), w = static_cast<int>(grey[0].size());
  // Four pictures in a square: grey and thresholded on top, ordered and diffused below, with a border
  // between them and a row above each pair for its name.
  const Picture blank(static_cast<std::size_t>(h), std::vector<double>(static_cast<std::size_t>(w), GAP));
  std::array<Picture, 4> quadrants = {grey, blank, blank, blank};
  TracedPlane mosaic = t.plane(
      "pictures", Json(Json::Object{{"x_min", -0.5}, {"x_max", 2 * w + 0.5}, {"y_min", -0.5}, {"y_max", 2 * h + 1.5}}));

  const auto shade = [&](double x, double y) {
    const int c = std::min(2 * w, static_cast<int>(x + 0.5)), row = std::min(2 * h + 1, static_cast<int>(y + 0.5));
    if (c == w || row == h || row == 2 * h + 1) return GAP;
    const Picture& picture = quadrants[static_cast<std::size_t>((row > h ? 0 : 2) + (c > w ? 1 : 0))];
    const double value = at(picture, row > h ? 2 * h - row : h - 1 - row, c > w ? c - w - 1 : c);
    return value > 0.0 ? static_cast<int>(value * 100.0 + 0.5) / 100.0 : value;  // to two places, for display
  };
  const std::function<void()> update = [&]() {
    mosaic.set_field(SHARP * (2 * w + 1), SHARP * (2 * h + 2), shade, false, GAP, 1.0);
  };

  const char* const names[4] = {"grey", "threshold", "Bayer 4x4", "error diffusion"};
  for (int k = 0; k < 4; k++) {
    const double y = k < 2 ? 2 * h + 1 : h;
    mosaic.add((w + 1) * (k % 2) + (w - 1) / 2.0, y, std::string(names[k]), "diamond");
  }
  update();
  t.set("grey", white_share_of_grey(grey));

  quadrants[1] = threshold(grey);
  update();
  t.set("threshold", white_share(quadrants[1]));
  t.note("Threshold at one half: every shade becomes black or white, and the steps between them are lost");

  quadrants[2] = ordered(grey);
  update();
  t.set("Bayer", white_share(quadrants[2]));
  t.note("Ordered dithering: each pixel has its own threshold from the 4x4 Bayer matrix");

  t.note("Error diffusion: round each pixel and pass the error on, 7/16 right, 3/16, 5/16 and 1/16 below");
  std::vector<std::string> rows, cols;
  for (int r = 0; r < h; r++) rows.push_back(std::to_string(r));
  for (int c = 0; c < w; c++) cols.push_back(std::to_string(c));
  Json::Array values;
  for (const auto& row : grey) values.push_back(Json(row));
  TracedGrid buffer =
      t.grid("buffer", Json(Json::Object{{"values", Json(values)}, {"row_labels", Json(rows)}, {"col_labels", Json(cols)}}));
  const Picture out = diffuse(buffer, t, h, w, quadrants[3], update);
  t.set("diffusion", white_share(out));
}

ALGOVIZ_TOPIC("geometry/floyd-steinberg-dithering", run)

}  // namespace
