// Convolution: slide a small grid of weights over an image and, at every stop, add up weight times pixel.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Whether the window whose top left corner is (top, left) covers cell (r, c).
bool covers(int top, int left, int size, int r, int c) {
  return top <= r && r < top + size && left <= c && c < left + size;
}

bool on_image(const TracedGrid& image, int r, int c) { return 0 <= r && r < image.rows() && 0 <= c && c < image.cols(); }

// Show where the window is now: clear the cells it has left and mark the cells it has reached.
void move_window(TracedGrid& image, int size, int old_top, int old_left, int top, int left) {
  for (int r = old_top; r < old_top + size; r++) {
    for (int c = old_left; c < old_left + size; c++) {
      if (on_image(image, r, c) && !covers(top, left, size, r, c)) image.mark(r, c, "idle");
    }
  }
  for (int r = top; r < top + size; r++) {
    for (int c = left; c < left + size; c++) {
      if (on_image(image, r, c) && !covers(old_top, old_left, size, r, c)) image.mark(r, c, "active");
    }
  }
}

// The sum of kernel weight times image value over the window at (top, left). Outside the image counts as zero.
int weighted_sum(TracedGrid& image, TracedGrid& kernel, Tracer& t, int top, int left) {
  int total = 0;
  for (int u = 0; u < kernel.rows(); u++) {
    for (int v = 0; v < kernel.cols(); v++) {
      const int r = top + u;
      const int c = left + v;
      if (on_image(image, r, c)) {
        const int pixel = image.get(r, c);
        const int weight = kernel.get(u, v);
        total += pixel * weight;
        t.set("sum", total);
      }
    }
  }
  return total;
}

// Fill `output`: cell (i, j) is the weighted sum for the window `stride` times (i, j) cells from the corner.
//
// `padding` is how far the first window hangs over the top and left edges. The first `shown`
// windows are recorded product by product; after that only each window's sum is.
void convolve(TracedGrid& image, TracedGrid& kernel, TracedGrid& output, Tracer& t, int stride, int padding, int shown) {
  const int size = kernel.rows();
  int old_top = -padding - size;  // before its first stop the window is off the image, above it
  int old_left = -padding;
  for (int i = 0; i < output.rows(); i++) {
    for (int j = 0; j < output.cols(); j++) {
      const int top = i * stride - padding;
      const int left = j * stride - padding;
      move_window(image, size, old_top, old_left, top, left);
      old_top = top;
      old_left = left;
      const int window = i * output.cols() + j;
      if (window == shown) t.note("The remaining windows work the same way: only their sums are shown");
      if (window >= shown) t.pause();
      const int total = weighted_sum(image, kernel, t, top, left);
      if (window >= shown) {
        t.resume();
        t.set("sum", total);
      }
      output.set(i, j, total);
    }
  }
  move_window(image, size, old_top, old_left, image.rows(), old_left);
}

std::vector<std::string> numbers(int count) {
  std::vector<std::string> labels;
  for (int k = 0; k < count; k++) labels.push_back(std::to_string(k));
  return labels;
}

void run(const Json& input, Tracer& t) {
  TracedGrid image = t.grid("image", input["image"]);
  TracedGrid kernel = t.grid("kernel", input["kernel"]);
  const int stride = static_cast<int>(input["stride"].as_int());
  const int padding = static_cast<int>(input["padding"].as_int());
  const int rows = (image.rows() + 2 * padding - kernel.rows()) / stride + 1;
  const int cols = (image.cols() + 2 * padding - kernel.cols()) / stride + 1;
  TracedGrid output = t.table("output", numbers(rows), numbers(cols));
  t.set("stride", stride);
  t.set("padding", padding);
  convolve(image, kernel, output, t, stride, padding, static_cast<int>(input["shown"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/convolution", run)

}  // namespace
