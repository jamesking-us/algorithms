// A PID controller holding a room at a target temperature. Each tick it reads the thermometer, takes
// the error (target minus reading) and sets the heater to the sum of three terms: proportional to the
// error now, to the error summed over the past (integral), and to how fast the error is changing
// (derivative). The room is a small simulation with lag: the heater warms up gradually, the room follows
// the heater and leaks heat outside, and the thermometer reports the room as it was a few ticks ago.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class PidController
{
    private const int Delay = 3; // ticks between the room reaching a temperature and the thermometer reporting it
    private const double Heater = 0.5; // how far the heater moves toward its setting each tick
    private const double Room = 0.2; // how far the room moves toward the heater's temperature plus the outside's, each tick

    /// <summary>A number to one decimal place.</summary>
    private static string Tenths(double value)
    {
        long scaled = (long)(Math.Abs(value) * 10.0 + 0.5);
        string sign = value < 0.0 && scaled > 0 ? "-" : "";
        return $"{sign}{scaled / 10}.{scaled % 10}";
    }

    public static void Run(JsonElement input, Tracer t)
    {
        double kp = input.GetProperty("kp").GetDouble();
        double ki = input.GetProperty("ki").GetDouble();
        double kd = input.GetProperty("kd").GetDouble();
        double target = input.GetProperty("target").GetDouble();
        int ticks = input.GetProperty("ticks").GetInt32();
        double? cap = input.TryGetProperty("cap", out JsonElement limit) ? limit.GetDouble() : null; // the most the heater can give
        int[]? window = null; // [from tick, to tick]: a window left open, with the outside at `cold`
        double cold = 0.0;
        if (input.TryGetProperty("cold", out JsonElement open))
        {
            window = [open[0].GetInt32(), open[1].GetInt32()];
            cold = open[2].GetDouble();
        }
        var terms = new List<string> { "output", "P" };
        if (ki != 0)
        {
            terms.Add("I");
        }
        if (kd != 0)
        {
            terms.Add("D");
        }
        TracedPlot roomChart = t.Plot("room", ["thermometer", "outside"], "tick", "degrees", steps: ["outside"]);
        roomChart.Reference("target", target);
        TracedPlot chart = t.Plot("controller", terms, "tick", "heater setting");
        if (cap is double top)
        {
            chart.Reference("heater limit", top);
        }
        var readings = new List<double>(new double[Delay]); // what the thermometer will report over the next ticks
        double room = 0.0, heater = 0.0, outside = 0.0, integral = 0.0, previous = 0.0, highest = 0.0;
        int atLimit = 0; // ticks in a row with the heater at its limit
        bool explained = false;
        roomChart.Add("outside", 0, outside);
        for (int tick = 0; tick < ticks; tick++)
        {
            double now = window is not null && window[0] <= tick && tick < window[1] ? cold : 0.0;
            if (now != outside)
            {
                roomChart.Add("outside", tick, outside);
                outside = now;
                roomChart.Add("outside", tick, outside);
                t.Note(outside < 0.0 ? $"A window is opened: outside drops to {Tenths(outside)}" : "The window is closed again");
            }
            double measured = readings[0];
            double error = target - measured;
            double p = kp * error;
            integral = integral + ki * error;
            double d = tick == 0 ? 0.0 : kd * (error - previous);
            previous = error;
            double output = p + integral + d;
            if (cap is double most && output >= most)
            {
                output = most;
                atLimit++;
                if (atLimit == 5 && ki != 0 && !explained)
                {
                    explained = true;
                    t.Note($"The heater has been at its limit of {Tenths(most)} for 5 ticks, but the integral term " +
                           "goes on adding up the error: it is winding up");
                }
            }
            else
            {
                atLimit = 0;
            }
            if (output < 0.0)
            {
                output = 0.0;
            }
            heater = heater + Heater * (output - heater);
            room = room + Room * (heater - (room - outside));
            readings.RemoveAt(0);
            readings.Add(room);
            roomChart.Add("thermometer", tick, measured);
            chart.Add("output", tick, output);
            chart.Add("P", tick, p);
            if (ki != 0)
            {
                chart.Add("I", tick, integral);
            }
            if (kd != 0)
            {
                chart.Add("D", tick, d);
            }
            if (measured > highest)
            {
                highest = measured;
            }
        }
        roomChart.Add("outside", ticks - 1, outside);
        t.Note($"Last reading {Tenths(target - previous)}, an error of {Tenths(previous)}; the highest reading was " +
               $"{Tenths(highest)}, against a target of {Tenths(target)}");
    }
}
