// Watermarking generated text with a green list: before each token is chosen, a hash of the token
// before it splits the vocabulary into a green and a red part, and green tokens get a bonus on their
// scores. A detector that knows the hash, but not the model, counts the green tokens of a text: far
// more of them than chance would give means the text carries the watermark.
//
// The "model" is a scripted table of scores, one column per step: no language model runs here.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr std::uint32_t kFnvOffset = 2166136261u;
constexpr std::uint32_t kFnvPrime = 16777619u;

constexpr int kToken = 0, kGreens = 1;  // the rows of the text table

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::floor(std::fabs(value) * 100.0 + 0.5));
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// The 32-bit FNV-1a hash of the characters of `text`.
std::uint32_t fnv1a(const std::string& text) {
  std::uint32_t h = kFnvOffset;
  for (unsigned char ch : text) {
    h ^= ch;
    h *= kFnvPrime;
  }
  return h;
}

// Is `token` on the green list that follows `previous`? The hash decides, so anyone with the key can tell.
bool is_green(const std::string& key, const std::string& previous, const std::string& token, int green_percent) {
  return fnv1a(key + " " + previous + " " + token) % 100u < static_cast<std::uint32_t>(green_percent);
}

// Newton's method: replace a guess r by the mean of r and x / r, again and again.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  for (int i = 0; i < 40; i++) r = (r + x / r) / 2.0;
  return r;
}

// How many standard deviations the green count lies above what unmarked text would give.
double z_score(int greens, int count, int green_percent) {
  const double share = green_percent / 100.0;
  const double expected = count * share;
  const double deviation = square_root(count * share * (1.0 - share));
  return (greens - expected) / deviation;
}

// Pick the top-scoring token at every step. With a bias, green tokens score that much more.
std::vector<std::string> generate(TracedGrid& scores, const std::vector<std::string>& vocabulary, const std::string& key,
                                  const std::string& start, int bias, int green_percent, TracedGrid& shown, Tracer& t) {
  std::vector<std::string> text;
  std::string previous = start;
  int changed = 0;
  const int size = static_cast<int>(vocabulary.size());
  for (int step = 0; step < scores.cols(); step++) {
    int best = -1;
    int best_score = 0;
    int plain = 0;
    for (int v = 0; v < size; v++) {
      int score = scores.value(v, step);
      if (score > scores.value(plain, step)) plain = v;
      if (bias > 0 && is_green(key, previous, vocabulary[static_cast<std::size_t>(v)], green_percent)) {
        scores.mark(v, step, "visited");
        score += bias;
      }
      if (best == -1 || score > best_score) {
        best = v;
        best_score = score;
      }
    }
    const std::string& chosen = vocabulary[static_cast<std::size_t>(best)];
    if (bias == 0) {
      scores.mark(best, step, "path");
    } else if (is_green(key, previous, chosen, green_percent)) {
      scores.mark(best, step, "done");
    } else {
      scores.mark(best, step, "rejected");
    }
    if (best != plain) {
      changed++;
      t.set("choices changed by the watermark", changed);
    }
    previous = chosen;
    text.push_back(previous);
    shown.set_text(kToken, step, previous);
  }
  return text;
}

// Count the green tokens of a text and score the count. Needs the key and the text, not the model.
std::pair<int, double> detect(const std::vector<std::string>& text, const std::string& key, const std::string& start,
                              int green_percent, double threshold, TracedGrid& shown, TracedPlot& chart, Tracer& t) {
  const int count = static_cast<int>(text.size());
  chart.add("threshold", 1, threshold);
  chart.add("threshold", std::max(count, 2), threshold);
  int greens = 0;
  double z = 0.0;
  std::string previous = start;
  for (int i = 0; i < count; i++) {
    const std::string& token = text[static_cast<std::size_t>(i)];
    const bool green = is_green(key, previous, token, green_percent);
    if (green) greens++;
    shown.set(kGreens, i, greens);
    shown.mark(kGreens, i, green ? "done" : "rejected");
    z = z_score(greens, i + 1, green_percent);
    chart.add("z-score", i + 1, z);
    previous = token;
  }
  t.set("green tokens", greens);
  t.set("z-score", decimal(z));
  return {greens, z};
}

std::vector<std::string> strings(const Json& list) {
  std::vector<std::string> out;
  for (const Json& item : list.as_array()) out.push_back(item.as_string());
  return out;
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "On the green list");
  t.legend("done", "Green token");
  t.legend("rejected", "Red token");
  t.legend("path", "Chosen, no watermark");
  t.legend("frontier", "Swapped afterwards");
  TracedGrid scores = t.grid("scores", input["scores"]);
  const std::vector<std::string> vocabulary = strings(input["scores"]["row_labels"]);
  const std::string key = input["key"].as_string();
  const std::string start = input["start"].as_string();
  const int bias = static_cast<int>(input["bias"].as_int());
  const int green_percent = static_cast<int>(input["green_percent"].as_int());
  const double threshold = input["threshold"].as_double();
  const std::vector<std::string> steps = strings(input["scores"]["col_labels"]);
  TracedGrid shown = t.table("text", {"token", "greens so far"}, steps);
  TracedPlot chart = t.plot("detector", {"z-score", "threshold"}, "tokens read", "z-score");
  t.set("bias", bias);

  std::vector<std::string> text = generate(scores, vocabulary, key, start, bias, green_percent, shown, t);

  // Somebody rewrites a few words before the text reaches the detector.
  for (const Json& edit : input["edits"].as_array()) {
    const int at = static_cast<int>(edit[0].as_int());
    text[static_cast<std::size_t>(at)] = edit[1].as_string();
    shown.set_text(kToken, at, edit[1].as_string());
    shown.mark(kToken, at, "frontier");
  }

  const auto [greens, z] = detect(text, key, start, green_percent, threshold, shown, chart, t);
  const int count = static_cast<int>(text.size());
  const double most = z_score(count, count, green_percent);
  const std::string found = std::to_string(greens) + " of " + std::to_string(count) + " tokens are green: z = " + decimal(z);
  if (z >= threshold) {
    t.note(found + ", at or above " + decimal(threshold) + ". Watermark detected");
  } else if (most < threshold) {
    t.note(found + ". Too short to tell: even " + std::to_string(count) + " green tokens out of " +
           std::to_string(count) + " would only give z = " + decimal(most));
  } else {
    t.note(found + ", below " + decimal(threshold) + ". No watermark detected");
  }
}

ALGOVIZ_TOPIC("language-models/output-watermarking", run)

}  // namespace
