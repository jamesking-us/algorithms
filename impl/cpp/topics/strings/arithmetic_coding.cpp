// Arithmetic coding: narrow an interval once per symbol, in proportion to its probability; the bits name a point inside it.
//
// This is the integer coder of Witten, Neal and Cleary with 8-bit code values. Whenever the
// interval lies in one half of the code values, the leading bit of every number in it is
// known: that bit is sent and the interval is doubled, so it never gets too narrow to split.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int BITS = 8;
const int WHOLE = 1 << BITS;  // code values run from 0 to 255
const int HALF = WHOLE / 2;
const int QUARTER = WHOLE / 4;
const int FROM = 0, TO = 1;  // the rows of the model: each symbol owns the counts from..to-1 of the total
const double LINE = 3.0, SPLIT = 2.0, LABELS = 1.3;  // heights in the picture of the number line

// A table of where each symbol's share of the counts starts and ends.
TracedGrid build_model(const std::string& symbols, const std::vector<int>& counts, Tracer& t) {
  std::vector<std::string> labels;
  for (char ch : symbols) labels.emplace_back(1, ch);
  TracedGrid model = t.table("model", {"from", "to"}, labels);
  int below = 0;
  for (int column = 0; column < static_cast<int>(symbols.size()); column++) {
    model.set(FROM, column, below);
    below += counts[static_cast<std::size_t>(column)];
    model.set(TO, column, below);
  }
  return model;
}

// The interval of code values low..high that every number still possible lies in, drawn on a number line.
class Interval {
 public:
  Interval(std::string alphabet, TracedGrid& table, Tracer& t)
      : symbols(std::move(alphabet)),
        model(&table),
        total(table.value(TO, static_cast<int>(symbols.size()) - 1)),
        t_(&t),
        line(t.plane("number line", Json(Json::Object{{"x_min", 0}, {"x_max", WHOLE}, {"y_min", 0}, {"y_max", 4},
                                                       {"x_label", "code value"}}))) {
    const std::pair<const char*, int> guides[] = {{"quarter", QUARTER}, {"half", HALF}, {"three quarters", HALF + QUARTER}};
    for (const auto& [name, x] : guides) {
      line.path(name, {{static_cast<double>(x), 0.0}, {static_cast<double>(x), 4.0}}, false, "rejected");
      line.add(x, 0.4, std::to_string(x));
    }
    reset();
  }

  // Start again from the whole range of code values.
  void reset() {
    low = 0;
    high = WHOLE - 1;
    show();
  }

  // Draw the interval as a bar from low to high + 1, and show its ends.
  void show() {
    double left = low;
    double right = high + 1;
    line.path("interval", {{left, LINE - 0.2}, {right, LINE - 0.2}, {right, LINE + 0.2}, {left, LINE + 0.2}}, true,
              "active");
    t_->set("interval", std::to_string(low) + ".." + std::to_string(high));
  }

  // Where the given number of counts ends within the interval, rounded down.
  int boundary(int count) const { return low + (high - low + 1) * count / total; }

  // Keep the part of the interval that belongs to the symbol in the given column of the model.
  void narrow(int column) {
    // Show how the interval divides among the symbols, each in proportion to its count.
    std::vector<std::pair<double, double>> comb{{static_cast<double>(low), SPLIT + 0.4}};
    std::vector<int> labels;
    for (int k = 0; k < static_cast<int>(symbols.size()); k++) {
      double left = boundary(model->value(FROM, k));
      double right = boundary(model->value(TO, k));
      comb.insert(comb.end(), {{left, SPLIT}, {right, SPLIT}, {right, SPLIT + 0.4}, {right, SPLIT}});
      labels.push_back(line.add((left + right) / 2.0, LABELS, std::string(1, symbols[static_cast<std::size_t>(k)])));
    }
    line.path("split", comb);
    line.mark(labels[static_cast<std::size_t>(column)], "path");
    int start = model->get(FROM, column);
    int end = model->get(TO, column);
    int new_high = boundary(end) - 1;
    low = boundary(start);
    high = new_high;
    show();
    line.path("split", {});
    line.remove_all(labels);
  }

  std::string symbols;
  TracedGrid* model;
  int total;
  int low = 0;
  int high = WHOLE - 1;

 private:
  Tracer* t_;

 public:
  TracedPlane line;
};

// Narrow the interval for each symbol of the message; send a bit each time it falls in one half.
std::string encode(TracedText& message, Interval& interval, TracedText& bits, Tracer& t) {
  int pending = 0;  // bits whose value is not known yet: each will be the opposite of the next bit sent
  auto send = [&](int bit) {
    bits.append(std::to_string(bit) + std::string(static_cast<std::size_t>(pending), static_cast<char>('0' + 1 - bit)));
    if (pending > 0) {
      pending = 0;
      t.set("pending", pending);
    }
  };

  for (int i = 0; i < message.size(); i++) {
    char ch = message.get(i);
    interval.narrow(static_cast<int>(interval.symbols.find(ch)));
    message.mark(i, "done");
    while (true) {
      if (interval.high < HALF) {
        send(0);  // every number in the interval starts with 0
      } else if (interval.low >= HALF) {
        send(1);  // every number in the interval starts with 1
        interval.low -= HALF;
        interval.high -= HALF;
      } else if (interval.low >= QUARTER && interval.high < HALF + QUARTER) {
        // Astride the middle, and narrow: the first bit is not known yet, but the
        // second will be its opposite. Zoom in on the middle half and remember that.
        pending++;
        t.set("pending", pending);
        interval.low -= QUARTER;
        interval.high -= QUARTER;
      } else {
        break;
      }
      interval.low = 2 * interval.low;
      interval.high = 2 * interval.high + 1;
      interval.show();
    }
  }
  // Two more bits pick a quarter that lies inside the interval, whatever bits come after them.
  pending++;
  send(interval.low < QUARTER ? 0 : 1);
  return bits.str();
}

// Follow the encoder's intervals, choosing at each step the symbol whose part contains the received value.
std::string decode(TracedText& bits, Interval& interval, TracedText& decoded, Tracer& t) {
  int position = 0;  // the next bit to read; past the end, the bits are taken to be 0
  auto next_bit = [&]() {
    int bit = 0;
    if (position < bits.size()) bit = bits.get(position) - '0';
    position++;
    return bit;
  };

  int value = 0;
  for (int k = 0; k < BITS; k++) value = 2 * value + next_bit();
  int point = interval.line.add(value, LINE, std::string("value"), "diamond");
  char end = interval.symbols.back();
  while (true) {
    // Which share of the counts does the value fall in? The same rounding as the encoder's.
    int scaled = ((value - interval.low + 1) * interval.total - 1) / (interval.high - interval.low + 1);
    t.set("scaled", scaled);
    int column = 0;
    while (interval.model->get(TO, column) <= scaled) column++;
    interval.narrow(column);
    decoded.append(std::string(1, interval.symbols[static_cast<std::size_t>(column)]));
    if (interval.symbols[static_cast<std::size_t>(column)] == end) break;
    while (true) {
      if (interval.high < HALF) {
        // the lower half: nothing to take away before doubling
      } else if (interval.low >= HALF) {
        interval.low -= HALF;
        interval.high -= HALF;
        value -= HALF;
      } else if (interval.low >= QUARTER && interval.high < HALF + QUARTER) {
        interval.low -= QUARTER;
        interval.high -= QUARTER;
        value -= QUARTER;
      } else {
        break;
      }
      interval.low = 2 * interval.low;
      interval.high = 2 * interval.high + 1;
      value = 2 * value + next_bit();
      interval.show();
      interval.line.move(point, value, LINE);
    }
  }
  t.set("scaled", Json());
  t.note(std::string(1, end) + " marks the end of the message: the decoder stops");
  return decoded.str();
}

void run(const Json& input, Tracer& t) {
  std::string symbols = input["symbols"].as_string();  // the last one marks the end of the message
  t.legend("done", "Encoded");
  t.legend("path", "Chosen symbol");
  TracedGrid model = build_model(symbols, input["counts"].as_int_vector(), t);
  TracedText message = t.text("message", input["message"].as_string());
  TracedText bits = t.text("bits", "");
  Interval interval(symbols, model, t);
  encode(message, interval, bits, t);
  t.note(std::to_string(message.size()) + " symbols became " + std::to_string(bits.size()) + " bits");
  interval.reset();
  TracedText decoded = t.text("decoded", "");
  decode(bits, interval, decoded, t);
}

ALGOVIZ_TOPIC("strings/arithmetic-coding", run)

}  // namespace
