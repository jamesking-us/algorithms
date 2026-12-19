// A PID controller holding a room at a target temperature. Each tick it reads the thermometer, takes
// the error (target minus reading) and sets the heater to the sum of three terms: proportional to the
// error now, to the error summed over the past (integral), and to how fast the error is changing
// (derivative). The room is a small simulation with lag: the heater warms up gradually, the room follows
// the heater and leaks heat outside, and the thermometer reports the room as it was a few ticks ago.
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kDelay = 3;        // ticks between the room reaching a temperature and the thermometer reporting it
const double kHeater = 0.5;  // how far the heater moves toward its setting each tick
const double kRoom = 0.2;    // how far the room moves toward the heater's temperature plus the outside's, each tick

// A number to one decimal place.
std::string tenths(double value) {
  const long long scaled = static_cast<long long>(std::fabs(value) * 10.0 + 0.5);
  const std::string sign = value < 0.0 && scaled > 0 ? "-" : "";
  return sign + std::to_string(scaled / 10) + "." + std::to_string(scaled % 10);
}

void run(const Json& input, Tracer& t) {
  const double kp = input["kp"].as_double();
  const double ki = input["ki"].as_double();
  const double kd = input["kd"].as_double();
  const double target = input["target"].as_double();
  const int ticks = static_cast<int>(input["ticks"].as_int());
  std::optional<double> cap;  // the most the heater can give, if it is limited
  if (input.contains("cap")) cap = input["cap"].as_double();
  const bool cold = input.contains("cold");  // [from tick, to tick, outside temperature]: a window left open
  std::vector<std::string> terms = {"output", "P"};
  if (ki != 0) terms.push_back("I");
  if (kd != 0) terms.push_back("D");
  TracedPlot room_chart = t.plot("room", {"thermometer", "outside"}, "tick", "degrees", PlotOptions{.steps = {"outside"}});
  room_chart.reference("target", target);
  TracedPlot chart = t.plot("controller", terms, "tick", "heater setting");
  if (cap) chart.reference("heater limit", *cap);
  std::vector<double> readings(kDelay, 0.0);  // what the thermometer will report over the next ticks
  double room = 0.0;
  double heater = 0.0;
  double outside = 0.0;
  double integral = 0.0;
  double previous = 0.0;
  double highest = 0.0;
  int at_limit = 0;  // ticks in a row with the heater at its limit
  bool explained = false;
  room_chart.add("outside", 0, outside);
  for (int tick = 0; tick < ticks; tick++) {
    double now = 0.0;
    if (cold && input["cold"][0].as_int() <= tick && tick < input["cold"][1].as_int()) now = input["cold"][2].as_double();
    if (now != outside) {
      room_chart.add("outside", tick, outside);
      outside = now;
      room_chart.add("outside", tick, outside);
      t.note(outside < 0.0 ? "A window is opened: outside drops to " + tenths(outside) : "The window is closed again");
    }
    const double measured = readings[0];
    const double error = target - measured;
    const double p = kp * error;
    integral = integral + ki * error;
    const double d = tick == 0 ? 0.0 : kd * (error - previous);
    previous = error;
    double output = p + integral + d;
    if (cap && output >= *cap) {
      output = *cap;
      at_limit++;
      if (at_limit == 5 && ki != 0 && !explained) {
        explained = true;
        t.note("The heater has been at its limit of " + tenths(*cap) +
               " for 5 ticks, but the integral term goes on adding up the error: it is winding up");
      }
    } else {
      at_limit = 0;
    }
    if (output < 0.0) output = 0.0;
    heater = heater + kHeater * (output - heater);
    room = room + kRoom * (heater - (room - outside));
    readings.erase(readings.begin());
    readings.push_back(room);
    room_chart.add("thermometer", tick, measured);
    chart.add("output", tick, output);
    chart.add("P", tick, p);
    if (ki != 0) chart.add("I", tick, integral);
    if (kd != 0) chart.add("D", tick, d);
    if (measured > highest) highest = measured;
  }
  room_chart.add("outside", ticks - 1, outside);
  t.note("Last reading " + tenths(target - previous) + ", an error of " + tenths(previous) + "; the highest reading was " +
         tenths(highest) + ", against a target of " + tenths(target));
}

ALGOVIZ_TOPIC("systems/pid-controller", run)

}  // namespace
