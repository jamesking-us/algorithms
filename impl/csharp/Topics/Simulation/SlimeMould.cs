// Slime mould simulation: many simple agents that follow and lay a chemical trail, after Jeff Jones's
// model of Physarum polycephalum.
//
// Each agent has a position and a heading. Every step it reads the trail at three sensors, ahead and to
// either side, turns towards the strongest, moves one cell forward and deposits trail where it lands.
// Then the trail spreads to neighbouring cells and fades. Agents reinforce the paths other agents made,
// and unused paths evaporate: a network of trails appears and then prunes itself. Food cells give off
// trail of their own, which pulls the network towards them.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

/// <summary>The agents and the trail they share, in a square dish of size by size cells.</summary>
public sealed class SlimeMould
{
    private const double Tau = 6.283185307179586;
    private const int Headings = 16; // an agent faces one of sixteen directions, 22.5 degrees apart
    private const int Tracked = 8; // how many of the agents are drawn as points
    private const double Near = 4.0; // an agent this many cells from a food cell, or closer, counts as near it
    private const string TopTenth = "trail in the strongest tenth of cells"; // the chart's series
    private const string NearFood = "agents near food";

    private readonly int _size;
    private readonly double _reach; // how far ahead the sensors are, in cells
    private readonly int _spread; // how many headings the side sensors are from straight ahead
    private readonly int _turn; // how many headings an agent turns at a time
    private readonly double _deposit;
    private readonly double _decay;
    private readonly bool _sensing;
    private readonly Prng _prng;
    private readonly double[] _dx = new double[Headings];
    private readonly double[] _dy = new double[Headings];
    private readonly double[] _x;
    private readonly double[] _y;
    private readonly int[] _heading;
    private double[,] _trail; // _trail[row, column]; row 0 is the bottom of the dish

    public SlimeMould(int size, int agents, double reach, int spread, int turn, double deposit, double decay,
        bool sensing, Prng prng)
    {
        _size = size;
        _reach = reach;
        _spread = spread;
        _turn = turn;
        _deposit = deposit;
        _decay = decay;
        _sensing = sensing;
        _prng = prng;
        for (int h = 0; h < Headings; h++)
        {
            _dx[h] = Fmath.Cos(Tau * h / Headings);
            _dy[h] = Fmath.Sin(Tau * h / Headings);
        }
        _x = new double[agents];
        _y = new double[agents];
        _heading = new int[agents];
        for (int i = 0; i < agents; i++)
        {
            _x[i] = prng.NextDouble() * size;
            _y[i] = prng.NextDouble() * size;
            _heading[i] = prng.NextInt(Headings);
        }
        _trail = new double[size, size];
    }

    private bool Inside(double x, double y) => 0.0 <= x && x < _size && 0.0 <= y && y < _size;

    /// <summary>The trail under agent i's sensor in the given direction; -1 where the sensor is over the edge.</summary>
    private double Sensed(int i, int heading)
    {
        double x = _x[i] + _reach * _dx[heading];
        double y = _y[i] + _reach * _dy[heading];
        if (!Inside(x, y))
        {
            return -1.0;
        }
        return _trail[(int)y, (int)x];
    }

    /// <summary>The heading agent i takes this step.</summary>
    private int Steer(int i)
    {
        int heading = _heading[i];
        int left = (heading + _turn) % Headings;
        int right = (heading + Headings - _turn) % Headings;
        if (!_sensing)
        {
            // A blind agent wanders: straight on, left or right at random.
            int choice = _prng.NextInt(3);
            return choice == 0 ? heading : choice == 1 ? left : right;
        }
        double ahead = Sensed(i, heading);
        double toLeft = Sensed(i, (heading + _spread) % Headings);
        double toRight = Sensed(i, (heading + Headings - _spread) % Headings);
        if (ahead > toLeft && ahead > toRight)
        {
            return heading;
        }
        if (ahead < toLeft && ahead < toRight)
        {
            // Stronger on both sides: pick one at random.
            return _prng.NextInt(2) == 0 ? left : right;
        }
        if (toLeft > toRight)
        {
            return left;
        }
        if (toRight > toLeft)
        {
            return right;
        }
        return heading;
    }

    /// <summary>Every agent senses, turns, moves and deposits, in order; then food adds trail, and the trail
    /// spreads and fades.</summary>
    public void Step(IReadOnlyList<(int Column, int Row)> food, double foodAmount)
    {
        for (int i = 0; i < _x.Length; i++)
        {
            int heading = Steer(i);
            double x = _x[i] + _dx[heading];
            double y = _y[i] + _dy[heading];
            if (!Inside(x, y))
            {
                // At the wall: stay put and face a random way.
                _heading[i] = _prng.NextInt(Headings);
                continue;
            }
            _heading[i] = heading;
            _x[i] = x;
            _y[i] = y;
            _trail[(int)y, (int)x] += _deposit;
        }
        foreach ((int column, int row) in food)
        {
            _trail[row, column] += foodAmount;
        }
        _trail = Blurred();
    }

    /// <summary>Each cell becomes the average of the nine cells around it (cells beyond the edge count as empty),
    /// times the decay factor.</summary>
    private double[,] Blurred()
    {
        int n = _size;
        double[,] fresh = new double[n, n];
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                double total = 0.0;
                for (int rr = r - 1; rr < r + 2; rr++)
                {
                    for (int cc = c - 1; cc < c + 2; cc++)
                    {
                        if (0 <= rr && rr < n && 0 <= cc && cc < n)
                        {
                            total += _trail[rr, cc];
                        }
                    }
                }
                fresh[r, c] = _decay * total / 9.0;
            }
        }
        return fresh;
    }

    /// <summary>The percentage of all the trail that lies in the strongest tenth of the cells.</summary>
    public double Concentration()
    {
        double[] values = new double[_size * _size];
        for (int r = 0; r < _size; r++)
        {
            for (int c = 0; c < _size; c++)
            {
                values[r * _size + c] = _trail[r, c];
            }
        }
        Array.Sort(values);
        double total = 0.0;
        foreach (double value in values)
        {
            total += value;
        }
        if (total <= 0.0)
        {
            return 0.0;
        }
        double top = 0.0;
        for (int k = 0; k < values.Length / 10; k++)
        {
            top += values[values.Length - 1 - k];
        }
        return 100.0 * top / total;
    }

    /// <summary>The percentage of the agents that are within Near cells of the centre of a food cell.</summary>
    private double NearFoodShare(IReadOnlyList<(int Column, int Row)> food)
    {
        int count = 0;
        for (int i = 0; i < _x.Length; i++)
        {
            bool close = false;
            foreach ((int column, int row) in food)
            {
                double dx = _x[i] - (column + 0.5);
                double dy = _y[i] - (row + 0.5);
                if (dx * dx + dy * dy <= Near * Near)
                {
                    close = true;
                }
            }
            if (close)
            {
                count++;
            }
        }
        return 100.0 * count / _x.Length;
    }

    /// <summary>Colour the plane by the trail, clipped at bright so that food does not outshine the paths.</summary>
    private void Show(TracedPlane plane, TracedPlot chart, List<int> points, IReadOnlyList<(int Column, int Row)> food,
        double bright, int steps, Tracer t)
    {
        t.Set("step", steps);
        plane.SetField(_size, _size, (x, y) =>
        {
            double value = _trail[(int)y, (int)x];
            if (value > bright)
            {
                value = bright;
            }
            return (int)(value * 1000.0 + 0.5) / 1000.0;
        });
        for (int k = 0; k < points.Count; k++)
        {
            plane.Move(points[k], (int)_x[k], (int)_y[k]);
        }
        chart.Add(TopTenth, steps, Concentration());
        if (food.Count > 0)
        {
            chart.Add(NearFood, steps, NearFoodShare(food));
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int size = input.GetProperty("size").GetInt32();
        int agents = input.GetProperty("agents").GetInt32();
        var colony = new SlimeMould(size, agents, input.GetProperty("reach").GetDouble(),
            input.GetProperty("spread").GetInt32(), input.GetProperty("turn").GetInt32(),
            input.GetProperty("deposit").GetDouble(), input.GetProperty("decay").GetDouble(),
            input.GetProperty("sensing").GetBoolean(), new Prng(input.GetProperty("seed").GetUInt64()));
        TracedPlane plane = t.Plane("dish", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = size - 1, y_min = 0, y_max = size - 1 }));
        List<(int Column, int Row)> food =
            input.GetProperty("food").EnumerateArray().Select(cell => (cell[0].GetInt32(), cell[1].GetInt32())).ToList();
        TracedPlot chart = t.Plot("gathering", food.Count > 0 ? [TopTenth, NearFood] : [TopTenth], "step", "percent");
        t.Set("agents", agents);
        foreach ((int column, int row) in food)
        {
            plane.Add(column, row, label: "food", shape: "diamond");
        }
        List<int> points = [];
        for (int k = 0; k < Math.Min(Tracked, agents); k++)
        {
            points.Add(plane.Add((int)colony._x[k], (int)colony._y[k]));
        }
        double bright = input.GetProperty("bright").GetDouble();
        double foodAmount = input.GetProperty("food_amount").GetDouble();
        int total = input.GetProperty("steps").GetInt32();
        int showEvery = input.GetProperty("show_every").GetInt32();
        colony.Show(plane, chart, points, food, bright, 0, t);
        for (int steps = 1; steps <= total; steps++)
        {
            colony.Step(food, foodAmount);
            if (steps % showEvery == 0 || steps == total)
            {
                colony.Show(plane, chart, points, food, bright, steps, t);
            }
        }
    }
}
