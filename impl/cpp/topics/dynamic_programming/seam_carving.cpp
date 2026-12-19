// Seam carving: make an image narrower by removing, one at a time, the connected top-to-bottom path of
// pixels that carries the least energy.
//
// The energy of a pixel is how much the image changes across it: the difference between its left and right
// neighbours plus the difference between the ones above and below. A vertical seam takes one pixel from each
// row, each within one column of the one above. cost[r][c], the least energy of a seam from the top row down
// to pixel (r, c), is its own energy plus the smallest of the three costs above it. The cheapest cell of the
// bottom row ends the best seam; following the choices back up gives the seam, and every row closes the gap.
#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Image = std::vector<std::vector<int>>;

constexpr int GONE = 0;   // the grey level shown where removed columns used to be
constexpr int SHARP = 3;  // field samples along each side of a pixel, so that pixels show as blocks

int at(const Image& image, int r, int c) {
  return image[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
}

// How much the image changes across pixel (r, c); at an edge the pixel stands in for its missing neighbour.
int energy(const Image& image, int r, int c) {
  const int h = static_cast<int>(image.size()), w = static_cast<int>(image[0].size());
  const int left = at(image, r, std::max(c - 1, 0)), right = at(image, r, std::min(c + 1, w - 1));
  const int up = at(image, std::max(r - 1, 0), c), down = at(image, std::min(r + 1, h - 1), c);
  return std::abs(right - left) + std::abs(down - up);
}

// The column, of c - 1, c and c + 1 in the row above, with the least cost. Ties go to c, then to the left.
int above(const TracedGrid& cost, int r, int c, int w) {
  int best = c;
  if (c > 0 && cost.value(r - 1, c - 1) < cost.value(r - 1, best)) best = c - 1;
  if (c + 1 < w && cost.value(r - 1, c + 1) < cost.value(r - 1, best)) best = c + 1;
  return best;
}

// Fill the cost table for the current width and return the cheapest seam's column in every row.
std::vector<int> find_seam(const Image& energies, TracedGrid& cost) {
  const int h = static_cast<int>(energies.size()), w = static_cast<int>(energies[0].size());
  for (int c = 0; c < w; c++) cost.set(0, c, at(energies, 0, c));
  for (int r = 1; r < h; r++)
    for (int c = 0; c < w; c++) cost.set(r, c, at(energies, r, c) + cost.value(r - 1, above(cost, r, c, w)));
  int end = 0;
  for (int c = 1; c < w; c++)
    if (cost.value(h - 1, c) < cost.value(h - 1, end)) end = c;
  std::vector<int> seam(static_cast<std::size_t>(h), 0);
  seam[static_cast<std::size_t>(h - 1)] = end;
  for (int r = h - 1; r > 0; r--)
    seam[static_cast<std::size_t>(r - 1)] = above(cost, r, seam[static_cast<std::size_t>(r)], w);
  return seam;
}

// Colour the plane with the image, row 0 along the top, each pixel a square block; columns removed so far
// show as GONE.
void show(TracedPlane& plane, const Image& image, int width, int hi) {
  const int h = static_cast<int>(image.size()), w = static_cast<int>(image[0].size());
  plane.set_field(
      SHARP * width, SHARP * h,
      [&](double x, double y) {
        const int r = h - 1 - std::min(h - 1, static_cast<int>(y + 0.5));
        const int c = std::min(width - 1, static_cast<int>(x + 0.5));
        return static_cast<double>(c < w ? at(image, r, c) : GONE);
      },
      false, 0, hi);
}

// Remove `seams` seams from the image, showing each. Returns, for every row, the original columns removed.
Image seam_carving(Image& image, int seams, TracedPlane& picture, TracedPlane& heat, TracedGrid& cost, Tracer& t) {
  const int h = static_cast<int>(image.size()), width = static_cast<int>(image[0].size());
  Image original(static_cast<std::size_t>(h));  // where each remaining pixel started
  for (auto& row : original)
    for (int c = 0; c < width; c++) row.push_back(c);
  Image removed(static_cast<std::size_t>(h));
  int hottest = 0;
  for (int k = 1; k <= seams; k++) {
    const int w = static_cast<int>(image[0].size());
    Image energies(static_cast<std::size_t>(h));
    for (int r = 0; r < h; r++)
      for (int c = 0; c < w; c++) energies[static_cast<std::size_t>(r)].push_back(energy(image, r, c));
    if (k == 1) {
      hottest = energies[0][0];
      for (const auto& row : energies)
        for (int e : row) hottest = std::max(hottest, e);
    }
    show(heat, energies, width, hottest);
    const std::vector<int> seam = find_seam(energies, cost);
    for (int r = 0; r < h; r++) cost.mark(r, seam[static_cast<std::size_t>(r)], "path");
    std::vector<std::pair<double, double>> line;
    for (int r = 0; r < h; r++)
      line.emplace_back(static_cast<double>(seam[static_cast<std::size_t>(r)]), static_cast<double>(h - 1 - r));
    heat.path("seam", line, false, "path");
    picture.path("seam", line, false, "path");
    const int total = cost.value(h - 1, seam[static_cast<std::size_t>(h - 1)]);
    t.set("seam energy", total);
    t.note("Seam " + std::to_string(k) + " costs " + std::to_string(total) + ": remove its pixel from every row");
    for (int r = 0; r < h; r++) {
      const auto row = static_cast<std::size_t>(r);
      const auto gone = static_cast<std::ptrdiff_t>(seam[row]);
      removed[row].push_back(original[row][static_cast<std::size_t>(gone)]);
      image[row].erase(image[row].begin() + gone);
      original[row].erase(original[row].begin() + gone);
      cost.mark(r, seam[row], "idle");
      cost.clear(r, w - 1);
    }
    picture.path("seam", {});
    heat.path("seam", {});
    show(picture, image, width, 9);
    const double from = w - 1.5, to = width - 0.5, top = h - 0.5;
    picture.path("removed", {{from, -0.5}, {to, -0.5}, {to, top}, {from, top}}, true, "rejected", true);
  }
  return removed;
}

// The `count` columns whose energies add up to least, ties to the left, in left-to-right order.
std::vector<int> cheapest_columns(const Image& energies, int count) {
  const int w = static_cast<int>(energies[0].size());
  std::vector<int> totals;
  for (int c = 0; c < w; c++) {
    int total = 0;
    for (const auto& row : energies) total += row[static_cast<std::size_t>(c)];
    totals.push_back(total);
  }
  std::vector<int> chosen;
  for (int k = 0; k < count; k++) {
    int pick = -1;
    for (int c = 0; c < w; c++) {
      const bool taken = std::find(chosen.begin(), chosen.end(), c) != chosen.end();
      if (!taken && (pick < 0 || totals[static_cast<std::size_t>(c)] < totals[static_cast<std::size_t>(pick)]))
        pick = c;
    }
    chosen.push_back(pick);
  }
  std::sort(chosen.begin(), chosen.end());
  return chosen;
}

// The energy, in the original image, of the pixels removed.
int lost(const Image& energies, const Image& removed) {
  int total = 0;
  for (std::size_t r = 0; r < energies.size(); r++)
    for (int c : removed[r]) total += energies[r][static_cast<std::size_t>(c)];
  return total;
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Seam");
  t.legend("rejected", "Removed");
  Image start;
  for (const Json& row : input["image"].as_array()) start.push_back(row.as_int_vector());
  const int h = static_cast<int>(start.size()), width = static_cast<int>(start[0].size());
  const int seams = static_cast<int>(input["seams"].as_int());
  const Json spec(Json::Object{{"x_min", -0.5}, {"x_max", width - 0.5}, {"y_min", -0.5}, {"y_max", h - 0.5}});
  TracedPlane picture = t.plane("picture", spec);
  TracedPlane heat = t.plane("energy", spec);
  std::vector<std::string> rows, cols;
  for (int r = 0; r < h; r++) rows.push_back(std::to_string(r));
  for (int c = 0; c < width; c++) cols.push_back(std::to_string(c));
  TracedGrid cost = t.table("cost", rows, cols);
  show(picture, start, width, 9);
  Image image = start;
  const Image carved = seam_carving(image, seams, picture, heat, cost, t);

  // Compare with two ways that ignore the picture's content: crop the right edge, or drop whole columns.
  Image energies(static_cast<std::size_t>(h));
  for (int r = 0; r < h; r++)
    for (int c = 0; c < width; c++) energies[static_cast<std::size_t>(r)].push_back(energy(start, r, c));
  const std::vector<int> columns = cheapest_columns(energies, seams);
  Image cropped(static_cast<std::size_t>(h)), dropped(static_cast<std::size_t>(h), columns);
  for (auto& row : cropped)
    for (int c = width - seams; c < width; c++) row.push_back(c);
  t.set("energy lost by cropping", lost(energies, cropped));
  t.set("energy lost by dropping columns", lost(energies, dropped));
  t.set("energy lost by seams", lost(energies, carved));
  const int narrow = width - seams;
  std::vector<Image> kept;
  const std::vector<const Image*> ways = {&cropped, &dropped, &carved};
  for (const Image* gone : ways) {
    Image picture_kept(static_cast<std::size_t>(h));
    for (int r = 0; r < h; r++) {
      const auto& out = (*gone)[static_cast<std::size_t>(r)];
      for (int c = 0; c < width; c++)
        if (std::find(out.begin(), out.end(), c) == out.end())
          picture_kept[static_cast<std::size_t>(r)].push_back(at(start, r, c));
    }
    kept.push_back(picture_kept);
  }
  const int across = 3 * narrow + 2;  // three pictures with a column between each
  TracedPlane side = t.plane("crop, columns, seams", Json(Json::Object{{"x_min", -0.5}, {"x_max", across - 0.5},
                                                                       {"y_min", -2.5}, {"y_max", h - 0.5}}));
  side.set_field(
      SHARP * across, SHARP * (h + 2),
      [&](double x, double y) {
        const int c = std::min(across - 1, static_cast<int>(x + 0.5));
        const int row = std::min(h + 1, static_cast<int>(y + 2.5));  // rows 0 and 1 are blank, for the names
        if (row < 2 || c % (narrow + 1) == narrow) return static_cast<double>(GONE);
        return static_cast<double>(at(kept[static_cast<std::size_t>(c / (narrow + 1))], h + 1 - row, c % (narrow + 1)));
      },
      false, 0, 9);
  const char* const names[3] = {"cropped", "columns", "seams"};
  for (int k = 0; k < 3; k++) side.add(k * (narrow + 1) + (narrow - 1) / 2.0, -1.0, std::string(names[k]), "diamond");
  t.note("Left to right: cropped, " + std::to_string(seams) + " cheapest columns dropped, " + std::to_string(seams) +
         " seams carved");
}

ALGOVIZ_TOPIC("dynamic-programming/seam-carving", run)

}  // namespace
