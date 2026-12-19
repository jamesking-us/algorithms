// Product quantization: compress vectors for nearest-neighbour search. Each vector is cut into a few parts;
// k-means over each part separately gives a small codebook of centroids, and a vector is stored as the number of
// the nearest centroid in each part, a few small numbers in place of all its coordinates. To search, the squared
// distance from the query's part to every centroid of that part goes in a lookup table once; the distance to any
// stored vector is then the sum of one table entry per part (asymmetric distance: the query is not compressed).
// The ranking this gives is compared with exact search.
//
// The plane shows the first part only (its first two coordinates): its points coloured by code, its centroids and
// the query. The other parts are trained the same way without being drawn.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double kLow = 0.0, kHigh = 10.0;  // the range the data is drawn from

using Vec = std::vector<double>;

// The squared Euclidean distance between two vectors of the same length.
double squared(const Vec& a, const Vec& b) {
  double total = 0.0;
  for (std::size_t k = 0; k < a.size(); k++) {
    const double d = a[k] - b[k];
    total += d * d;
  }
  return total;
}

// Part m of a vector: its coordinates m*width to (m+1)*width - 1.
Vec part_of(const Vec& v, int m, int width) {
  return Vec(v.begin() + m * width, v.begin() + (m + 1) * width);
}

// The centroid closest to the point; the first of them if several are equally close.
int nearest(const Vec& point, const std::vector<Vec>& centroids) {
  int best = 0;
  double best_distance = squared(point, centroids[0]);
  for (int c = 1; c < static_cast<int>(centroids.size()); c++) {
    const double distance = squared(point, centroids[static_cast<std::size_t>(c)]);
    if (distance < best_distance) {
      best = c;
      best_distance = distance;
    }
  }
  return best;
}

// Vector numbers from the nearest to the farthest; equal distances keep their order.
std::vector<int> ranked(const Vec& distances) {
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(distances.size()); i++) {
    std::size_t k = order.size();
    while (k > 0 && distances[static_cast<std::size_t>(order[k - 1])] > distances[static_cast<std::size_t>(i)]) k--;
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(k), i);
  }
  return order;
}

// One vector: around a randomly chosen centre, or anywhere in the range.
Vec draw(Prng& prng, int dims, bool clustered, const std::vector<Vec>& centres, double spread) {
  Vec v;
  if (clustered) {
    const Vec& centre = centres[static_cast<std::size_t>(prng.next_int(static_cast<int>(centres.size())))];
    for (int k = 0; k < dims; k++) {
      const double g = prng.next_gaussian();
      v.push_back(centre[static_cast<std::size_t>(k)] + spread * g);
    }
  } else {
    for (int k = 0; k < dims; k++) {
      const double u = prng.next_double();
      v.push_back(kLow + (kHigh - kLow) * u);
    }
  }
  return v;
}

// Lloyd's k-means, started from k distinct points chosen at random. With a plane, the points' groups and
// the centroids are shown as they change.
std::pair<std::vector<Vec>, std::vector<int>> kmeans(const std::vector<Vec>& points, int k, int iterations, Prng& prng,
                                                     TracedPlane* plane, Tracer& t) {
  std::vector<int> starts;
  while (static_cast<int>(starts.size()) < k) {
    const int i = prng.next_int(static_cast<int>(points.size()));
    if (std::find(starts.begin(), starts.end(), i) == starts.end()) starts.push_back(i);
  }
  std::vector<Vec> centroids;
  for (int i : starts) centroids.push_back(points[static_cast<std::size_t>(i)]);
  std::vector<int> shown;
  if (plane != nullptr) {
    for (int c = 0; c < k; c++) {
      const Vec& centroid = centroids[static_cast<std::size_t>(c)];
      shown.push_back(plane->add(centroid[0], centroid[1], "c" + std::to_string(c), "diamond"));
    }
  }
  std::vector<int> codes(points.size(), -1);
  for (int iteration = 1; iteration <= iterations; iteration++) {
    int changed = 0;
    for (int i = 0; i < static_cast<int>(points.size()); i++) {
      const int code = nearest(points[static_cast<std::size_t>(i)], centroids);
      if (code != codes[static_cast<std::size_t>(i)]) {
        codes[static_cast<std::size_t>(i)] = code;
        changed++;
        if (plane != nullptr) plane->group(i, code);
      }
    }
    if (plane != nullptr) {
      t.set("iteration", iteration);
      t.set("codes changed", changed);
    }
    if (changed == 0) break;
    for (int c = 0; c < k; c++) {
      Vec& centroid = centroids[static_cast<std::size_t>(c)];
      int members = 0;
      Vec mean(centroid.size(), 0.0);
      for (std::size_t i = 0; i < points.size(); i++) {
        if (codes[i] == c) {
          members++;
          for (std::size_t d = 0; d < mean.size(); d++) mean[d] += points[i][d];
        }
      }
      if (members > 0) {  // an empty cluster keeps its centroid
        for (std::size_t d = 0; d < mean.size(); d++) centroid[d] = mean[d] / members;
        if (plane != nullptr) plane->move(shown[static_cast<std::size_t>(c)], centroid[0], centroid[1]);
      }
    }
  }
  return {centroids, codes};
}

// For one more query, untraced: how many of the true `top` nearest vectors the codes also rank in the top.
int overlap(const Vec& query, const std::vector<Vec>& vectors, const std::vector<std::vector<Vec>>& codebooks,
            const std::vector<std::vector<int>>& codes, int top) {
  const int parts = static_cast<int>(codebooks.size());
  const int width = static_cast<int>(query.size()) / parts;
  Vec approximate(vectors.size(), 0.0);
  Vec exact(vectors.size(), 0.0);
  for (std::size_t i = 0; i < vectors.size(); i++) {
    for (int m = 0; m < parts; m++) {
      const std::size_t code = static_cast<std::size_t>(codes[static_cast<std::size_t>(m)][i]);
      approximate[i] += squared(part_of(query, m, width), codebooks[static_cast<std::size_t>(m)][code]);
    }
    exact[i] = squared(vectors[i], query);
  }
  const std::vector<int> truth = ranked(exact);
  const std::vector<int> guess = ranked(approximate);
  int found = 0;
  for (int r = 0; r < top; r++) {
    if (std::find(truth.begin(), truth.begin() + top, guess[static_cast<std::size_t>(r)]) != truth.begin() + top) found++;
  }
  return found;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::fabs(value) * 100.0 + 0.5);
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Among the true nearest");
  t.legend("rejected", "Not among the true nearest");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const int count = static_cast<int>(input["count"].as_int());
  const int dims = static_cast<int>(input["dims"].as_int());
  const int parts = static_cast<int>(input["parts"].as_int());
  const int k = static_cast<int>(input["centroids"].as_int());
  const int width = dims / parts;
  const bool clustered = input["data"].as_string() == "clustered";
  const double spread = input["spread"].as_double();
  std::vector<Vec> centres;
  for (int c = 0; c < static_cast<int>(input["clusters"].as_int()); c++) {
    Vec centre;
    for (int d = 0; d < dims; d++) {
      const double u = prng.next_double();
      centre.push_back(kLow + 1.0 + (kHigh - kLow - 2.0) * u);
    }
    centres.push_back(centre);
  }
  std::vector<Vec> vectors;
  for (int i = 0; i < count; i++) vectors.push_back(draw(prng, dims, clustered, centres, spread));
  const Vec query = draw(prng, dims, clustered, centres, spread);
  std::vector<std::string> names;
  for (int i = 0; i < count; i++) names.push_back("v" + std::to_string(i + 1));
  TracedPlane plane = t.plane("part 1", input["plane"]);
  for (int i = 0; i < count; i++) {
    const Vec& v = vectors[static_cast<std::size_t>(i)];
    plane.add(v[0], v[1], names[static_cast<std::size_t>(i)]);
  }
  const int q = plane.add(query[0], query[1], "q", "diamond");
  plane.mark(q, "target");
  // Train one codebook per part; only the first is drawn.
  std::vector<std::vector<Vec>> codebooks;
  std::vector<std::vector<int>> codes;
  for (int m = 0; m < parts; m++) {
    std::vector<Vec> sub;
    for (const Vec& v : vectors) sub.push_back(part_of(v, m, width));
    if (m == 1) {
      t.note("Part 1 has its " + std::to_string(k) +
             " centroids. The other parts are trained the same way, without being drawn");
    }
    auto [centroids, part_codes] = kmeans(sub, k, static_cast<int>(input["iterations"].as_int()), prng,
                                          m == 0 ? &plane : nullptr, t);
    codebooks.push_back(centroids);
    codes.push_back(part_codes);
  }
  std::vector<std::string> columns;
  for (int m = 0; m < parts; m++) columns.push_back("part " + std::to_string(m + 1));
  columns.push_back("PQ");
  columns.push_back("exact");
  TracedGrid stored = t.table("codes", names, columns);
  for (int i = 0; i < count; i++) {
    for (int m = 0; m < parts; m++) stored.set(i, m, codes[static_cast<std::size_t>(m)][static_cast<std::size_t>(i)]);
  }
  t.note("Each vector of " + std::to_string(dims) + " numbers is now stored as " + std::to_string(parts) +
         " codes of 0 to " + std::to_string(k - 1));
  std::vector<std::string> part_names(columns.begin(), columns.begin() + parts);
  std::vector<std::string> centroid_names;
  for (int c = 0; c < k; c++) centroid_names.push_back("c" + std::to_string(c));
  TracedGrid lookup = t.table("query to centroids", part_names, centroid_names);
  for (int m = 0; m < parts; m++) {
    const Vec part = part_of(query, m, width);
    for (int c = 0; c < k; c++) {
      lookup.set_real(m, c, squared(part, codebooks[static_cast<std::size_t>(m)][static_cast<std::size_t>(c)]));
    }
  }
  Vec approximate(static_cast<std::size_t>(count), 0.0);
  Vec exact(static_cast<std::size_t>(count), 0.0);
  for (int i = 0; i < count; i++) {
    const std::size_t index = static_cast<std::size_t>(i);
    for (int m = 0; m < parts; m++) approximate[index] += lookup.get_real(m, codes[static_cast<std::size_t>(m)][index]);
    stored.set_real(i, parts, approximate[index]);
    exact[index] = squared(vectors[index], query);
    stored.set_real(i, parts + 1, exact[index]);
  }
  const std::vector<int> by_pq = ranked(approximate);
  const std::vector<int> by_exact = ranked(exact);
  const int top = static_cast<int>(input["top"].as_int());
  std::vector<std::string> ranks;
  for (int r = 0; r < top; r++) ranks.push_back(std::to_string(r + 1));
  TracedGrid results = t.table("nearest", ranks, {"exact", "PQ"});
  int found = 0;
  for (int r = 0; r < top; r++) {
    const std::size_t rank = static_cast<std::size_t>(r);
    results.set_text(r, 0, names[static_cast<std::size_t>(by_exact[rank])]);
    results.set_text(r, 1, names[static_cast<std::size_t>(by_pq[rank])]);
    if (std::find(by_exact.begin(), by_exact.begin() + top, by_pq[rank]) != by_exact.begin() + top) {
      found++;
      results.mark(r, 1, "target");
    } else {
      results.mark(r, 1, "rejected");
    }
  }
  plane.mark(by_exact[0], "target");
  t.note("Of the " + std::to_string(top) + " true nearest vectors, product quantization ranks " + std::to_string(found) +
         " in its top " + std::to_string(top) + ", reading " + std::to_string(parts) + " table entries per vector instead of " +
         std::to_string(dims) + " coordinates");
  const int others = static_cast<int>(input["more_queries"].as_int());
  int total = 0;
  for (int j = 0; j < others; j++) {
    const Vec extra = draw(prng, dims, clustered, centres, spread);
    total += overlap(extra, vectors, codebooks, codes, top);
  }
  t.note("Over " + std::to_string(others) + " more queries drawn the same way, it ranks " +
         decimal(static_cast<double>(total) / others) + " of the true " + std::to_string(top) + " in its top " +
         std::to_string(top) + " on average");
}

ALGOVIZ_TOPIC("language-models/product-quantization", run)

}  // namespace
