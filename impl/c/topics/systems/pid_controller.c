// A PID controller holding a room at a target temperature. Each tick it reads the thermometer, takes
// the error (target minus reading) and sets the heater to the sum of three terms: proportional to the
// error now, to the error summed over the past (integral), and to how fast the error is changing
// (derivative). The room is a small simulation with lag: the heater warms up gradually, the room follows
// the heater and leaks heat outside, and the thermometer reports the room as it was a few ticks ago.
#include "algoviz/topic.h"

enum { DELAY = 3 };          // ticks between the room reaching a temperature and the thermometer reporting it
static const double heater_rate = 0.5;  // how far the heater moves toward its setting each tick
static const double room_rate = 0.2;    // how far the room moves toward the heater's temperature plus the outside's, each tick

// A number to one decimal place.
static const char *tenths(double value) {
  const long long scaled = (long long)(fabs(value) * 10.0 + 0.5);
  const char *sign = value < 0.0 && scaled > 0 ? "-" : "";
  return av_format("%s%lld.%lld", sign, scaled / 10, scaled % 10);
}

static void run(const AvJson *input, AvTracer *t) {
  const double kp = av_get_real(input, "kp");
  const double ki = av_get_real(input, "ki");
  const double kd = av_get_real(input, "kd");
  const double target = av_get_real(input, "target");
  const int ticks = (int)av_get_int(input, "ticks");
  const bool has_cap = av_has(input, "cap");  // the most the heater can give, if it is limited
  const double cap = has_cap ? av_get_real(input, "cap") : 0.0;
  const bool cold = av_has(input, "cold");  // [from tick, to tick, outside temperature]: a window left open
  const char *terms[4] = {"output", "P"};
  int nterms = 2;
  if (ki != 0) terms[nterms++] = "I";
  if (kd != 0) terms[nterms++] = "D";
  const char *room_series[] = {"thermometer", "outside"};
  const char *steps[] = {"outside"};
  AvPlot *room_chart = av_plot_with(t, "room", room_series, 2, "tick", "degrees",
                                    ((AvPlotOptions){.steps = steps, .step_count = 1}));
  av_plot_reference(room_chart, "target", target);
  AvPlot *chart = av_plot(t, "controller", terms, nterms, "tick", "heater setting");
  if (has_cap) av_plot_reference(chart, "heater limit", cap);
  double readings[DELAY] = {0.0, 0.0, 0.0};  // what the thermometer will report over the next ticks
  double room = 0.0;
  double heater = 0.0;
  double outside = 0.0;
  double integral = 0.0;
  double previous = 0.0;
  double highest = 0.0;
  int at_limit = 0;  // ticks in a row with the heater at its limit
  bool explained = false;
  av_plot_add(room_chart, "outside", 0, outside);
  for (int tick = 0; tick < ticks; tick++) {
    double now = 0.0;
    if (cold) {
      const AvJson *window = av_get(input, "cold");
      if (av_at_int(window, 0) <= tick && tick < av_at_int(window, 1)) now = av_at_real(window, 2);
    }
    if (now != outside) {
      av_plot_add(room_chart, "outside", tick, outside);
      outside = now;
      av_plot_add(room_chart, "outside", tick, outside);
      av_note(t, outside < 0.0 ? av_format("A window is opened: outside drops to %s", tenths(outside))
                               : "The window is closed again");
    }
    const double measured = readings[0];
    const double error = target - measured;
    const double p = kp * error;
    integral = integral + ki * error;
    const double d = tick == 0 ? 0.0 : kd * (error - previous);
    previous = error;
    double output = p + integral + d;
    if (has_cap && output >= cap) {
      output = cap;
      at_limit++;
      if (at_limit == 5 && ki != 0 && !explained) {
        explained = true;
        av_notef(t,
                 "The heater has been at its limit of %s for 5 ticks, but the integral term goes on adding up the "
                 "error: it is winding up",
                 tenths(cap));
      }
    } else {
      at_limit = 0;
    }
    if (output < 0.0) output = 0.0;
    heater = heater + heater_rate * (output - heater);
    room = room + room_rate * (heater - (room - outside));
    for (int k = 0; k + 1 < DELAY; k++) readings[k] = readings[k + 1];
    readings[DELAY - 1] = room;
    av_plot_add(room_chart, "thermometer", tick, measured);
    av_plot_add(chart, "output", tick, output);
    av_plot_add(chart, "P", tick, p);
    if (ki != 0) av_plot_add(chart, "I", tick, integral);
    if (kd != 0) av_plot_add(chart, "D", tick, d);
    if (measured > highest) highest = measured;
  }
  av_plot_add(room_chart, "outside", ticks - 1, outside);
  av_notef(t, "Last reading %s, an error of %s; the highest reading was %s, against a target of %s",
           tenths(target - previous), tenths(previous), tenths(highest), tenths(target));
}

ALGOVIZ_TOPIC("systems/pid-controller", run);
