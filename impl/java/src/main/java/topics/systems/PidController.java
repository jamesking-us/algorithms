// A PID controller holding a room at a target temperature. Each tick it reads the thermometer, takes
// the error (target minus reading) and sets the heater to the sum of three terms: proportional to the
// error now, to the error summed over the past (integral), and to how fast the error is changing
// (derivative). The room is a small simulation with lag: the heater warms up gradually, the room follows
// the heater and leaks heat outside, and the thermometer reports the room as it was a few ticks ago.
package topics.systems;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PidController {
    private static final int DELAY = 3; // ticks between the room reaching a temperature and the thermometer reporting it
    private static final double HEATER = 0.5; // how far the heater moves toward its setting each tick
    private static final double ROOM = 0.2; // how far the room moves toward the heater's temperature plus the outside's

    /** A number to one decimal place. */
    static String tenths(double value) {
        long scaled = (long) (Math.abs(value) * 10.0 + 0.5);
        String sign = value < 0.0 && scaled > 0 ? "-" : "";
        return sign + (scaled / 10) + "." + (scaled % 10);
    }

    public static void run(Json input, Tracer t) {
        double kp = input.get("kp").asDouble();
        double ki = input.get("ki").asDouble();
        double kd = input.get("kd").asDouble();
        double target = input.get("target").asDouble();
        int ticks = input.get("ticks").asInt();
        boolean limited = input.has("cap"); // the heater can give at most `cap`
        double cap = limited ? input.get("cap").asDouble() : 0.0;
        boolean window = input.has("cold"); // [from tick, to tick, outside temperature]: a window left open
        int from = window ? input.get("cold").get(0).asInt() : 0;
        int to = window ? input.get("cold").get(1).asInt() : 0;
        double cold = window ? input.get("cold").get(2).asDouble() : 0.0;
        List<String> terms = new ArrayList<>(List.of("output", "P"));
        if (ki != 0) {
            terms.add("I");
        }
        if (kd != 0) {
            terms.add("D");
        }
        TracedPlot roomChart = t.plot("room", List.of("thermometer", "outside"), "tick", "degrees",
                new PlotOptions().steps("outside"));
        roomChart.reference("target", target);
        TracedPlot chart = t.plot("controller", terms, "tick", "heater setting");
        if (limited) {
            chart.reference("heater limit", cap);
        }
        double[] readings = new double[DELAY]; // what the thermometer will report over the next ticks
        double room = 0.0;
        double heater = 0.0;
        double outside = 0.0;
        double integral = 0.0;
        double previous = 0.0;
        double highest = 0.0;
        int atLimit = 0; // ticks in a row with the heater at its limit
        boolean explained = false;
        roomChart.add("outside", 0, outside);
        for (int tick = 0; tick < ticks; tick++) {
            double now = window && from <= tick && tick < to ? cold : 0.0;
            if (now != outside) {
                roomChart.add("outside", tick, outside);
                outside = now;
                roomChart.add("outside", tick, outside);
                t.note(outside < 0.0 ? "A window is opened: outside drops to " + tenths(outside)
                        : "The window is closed again");
            }
            double measured = readings[0];
            double error = target - measured;
            double p = kp * error;
            integral = integral + ki * error;
            double d = tick == 0 ? 0.0 : kd * (error - previous);
            previous = error;
            double output = p + integral + d;
            if (limited && output >= cap) {
                output = cap;
                atLimit++;
                if (atLimit == 5 && ki != 0 && !explained) {
                    explained = true;
                    t.note("The heater has been at its limit of " + tenths(cap) + " for 5 ticks, but the integral "
                            + "term goes on adding up the error: it is winding up");
                }
            } else {
                atLimit = 0;
            }
            if (output < 0.0) {
                output = 0.0;
            }
            heater = heater + HEATER * (output - heater);
            room = room + ROOM * (heater - (room - outside));
            System.arraycopy(readings, 1, readings, 0, DELAY - 1);
            readings[DELAY - 1] = room;
            roomChart.add("thermometer", tick, measured);
            chart.add("output", tick, output);
            chart.add("P", tick, p);
            if (ki != 0) {
                chart.add("I", tick, integral);
            }
            if (kd != 0) {
                chart.add("D", tick, d);
            }
            if (measured > highest) {
                highest = measured;
            }
        }
        roomChart.add("outside", ticks - 1, outside);
        t.note("Last reading " + tenths(target - previous) + ", an error of " + tenths(previous)
                + "; the highest reading was " + tenths(highest) + ", against a target of " + tenths(target));
    }
}
