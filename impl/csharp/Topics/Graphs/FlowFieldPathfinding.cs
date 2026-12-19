// Crowd pathfinding with a flow field, and the funnel algorithm that straightens a path through cells.
//
// When many agents head for the same goal, search once, backwards from the goal: a breadth-first search over
// the grid gives every open cell its distance to the goal, and each cell then points to the neighbour that is
// one step nearer. That field of arrows is the flow field; every agent, wherever it stands, just follows the
// arrow under it. Searching from each agent with A* instead costs a search per agent. A path through cells
// still turns only at right angles; the funnel algorithm pulls it tight, like a string, into the shortest line
// that stays inside the cells it passes through.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class FlowFieldPathfinding
{
    private static readonly (int Dr, int Dc)[] Steps = [(-1, 0), (0, 1), (1, 0), (0, -1)]; // up, right, down, left: the order ties are broken in
    private static readonly string[] Arrows = ["↑", "→", "↓", "←"];
    private const int Sharp = 3; // field samples along each side of a cell, so that cells show as blocks

    /// <summary>Breadth-first search from the goal. Returns each cell's number of steps to the goal (-1 if none).</summary>
    public static int[,] Distances(string[] cells, (int R, int C) goal, TracedGrid cost)
    {
        int rows = cells.Length, cols = cells[0].Length;
        var dist = new int[rows, cols];
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                dist[r, c] = -1;
            }
        }
        dist[goal.R, goal.C] = 0;
        cost.Set(goal.R, goal.C, 0);
        var queue = new Queue<(int, int)>();
        queue.Enqueue(goal);
        while (queue.Count > 0)
        {
            var (r, c) = queue.Dequeue();
            foreach (var (dr, dc) in Steps)
            {
                int nr = r + dr, nc = c + dc;
                if (0 <= nr && nr < rows && 0 <= nc && nc < cols && cells[nr][nc] != '#' && dist[nr, nc] < 0)
                {
                    dist[nr, nc] = dist[r, c] + 1;
                    cost.Set(nr, nc, dist[nr, nc]);
                    queue.Enqueue((nr, nc));
                }
            }
        }
        return dist;
    }

    /// <summary>Point every reachable cell at its nearest neighbour. Returns the step index for each cell (-1 for none).</summary>
    public static int[,] Flow(int[,] dist, TracedGrid cost)
    {
        int rows = dist.GetLength(0), cols = dist.GetLength(1);
        var arrow = new int[rows, cols];
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                arrow[r, c] = -1;
                if (dist[r, c] <= 0)
                {
                    continue; // a wall, an unreachable cell or the goal itself
                }
                for (int k = 0; k < Steps.Length; k++) // the first neighbour one step nearer the goal
                {
                    int nr = r + Steps[k].Dr, nc = c + Steps[k].Dc;
                    if (0 <= nr && nr < rows && 0 <= nc && nc < cols && dist[nr, nc] == dist[r, c] - 1)
                    {
                        arrow[r, c] = k;
                        break;
                    }
                }
                cost.SetText(r, c, Arrows[arrow[r, c]]);
            }
        }
        return arrow;
    }

    /// <summary>
    /// A* from start to goal with the Manhattan distance as the estimate. Returns how many cells it expanded.
    /// The open cell with the least f = g + h goes next; ties go to the smaller h, then to the earlier cell.
    /// </summary>
    public static int AStar(string[] cells, (int R, int C) start, (int R, int C) goal)
    {
        int rows = cells.Length, cols = cells[0].Length;
        var g = new int[rows, cols];
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                g[r, c] = -1;
            }
        }
        var closed = new bool[rows, cols];
        g[start.R, start.C] = 0;
        var frontier = new List<(int R, int C)> { start };
        int expanded = 0;
        while (frontier.Count > 0)
        {
            int pick = 0;
            for (int i = 1; i < frontier.Count; i++)
            {
                if (Better(frontier[i], frontier[pick], g, goal))
                {
                    pick = i;
                }
            }
            var (r, c) = frontier[pick];
            frontier.RemoveAt(pick);
            if (closed[r, c])
            {
                continue;
            }
            closed[r, c] = true;
            expanded++;
            if ((r, c) == goal)
            {
                break;
            }
            foreach (var (dr, dc) in Steps)
            {
                int nr = r + dr, nc = c + dc;
                if (0 <= nr && nr < rows && 0 <= nc && nc < cols && cells[nr][nc] != '#' && !closed[nr, nc])
                {
                    if (g[nr, nc] < 0 || g[r, c] + 1 < g[nr, nc])
                    {
                        g[nr, nc] = g[r, c] + 1;
                        frontier.Add((nr, nc));
                    }
                }
            }
        }
        return expanded;
    }

    /// <summary>Whether open cell a goes before open cell b in A*.</summary>
    private static bool Better((int R, int C) a, (int R, int C) b, int[,] g, (int R, int C) goal)
    {
        int ha = Math.Abs(a.R - goal.R) + Math.Abs(a.C - goal.C);
        int hb = Math.Abs(b.R - goal.R) + Math.Abs(b.C - goal.C);
        int fa = g[a.R, a.C] + ha, fb = g[b.R, b.C] + hb;
        if (fa != fb)
        {
            return fa < fb;
        }
        if (ha != hb)
        {
            return ha < hb;
        }
        return a.R != b.R ? a.R < b.R : a.C < b.C;
    }

    /// <summary>Twice the signed area of triangle a, b, c: positive when c is to the left of a -> b.</summary>
    private static double Area2((double X, double Y) a, (double X, double Y) b, (double X, double Y) c) =>
        (b.X - a.X) * (c.Y - a.Y) - (b.Y - a.Y) * (c.X - a.X);

    /// <summary>
    /// The edge shared by each pair of neighbouring cells on the route, as (left, right) seen walking forward.
    /// A cell (r, c) is the unit square centred on (c, rows - 1 - r); the route's ends are portals of one point.
    /// </summary>
    public static List<((double X, double Y) Left, (double X, double Y) Right)> Portals(List<(int R, int C)> route, int rows)
    {
        (double X, double Y) first = (route[0].C, rows - 1 - route[0].R);
        var edges = new List<((double X, double Y), (double X, double Y))> { (first, first) };
        for (int k = 0; k + 1 < route.Count; k++)
        {
            var (r, c) = route[k];
            var (nr, nc) = route[k + 1];
            double x = c, y = rows - 1 - r;
            int dx = nc - c, dy = r - nr; // the step, with y pointing up
            double mx = x + dx * 0.5, my = y + dy * 0.5; // the middle of the shared edge
            // The left end is a quarter turn anticlockwise from the step, the right end a quarter turn clockwise.
            edges.Add(((mx - dy * 0.5, my + dx * 0.5), (mx + dy * 0.5, my - dx * 0.5)));
        }
        (double X, double Y) last = (route[^1].C, rows - 1 - route[^1].R);
        edges.Add((last, last));
        return edges;
    }

    /// <summary>
    /// The simple stupid funnel algorithm: keep a funnel from the apex to the left and right sides of the gates
    /// passed so far; narrow it gate by gate; when one side crosses the other, its end is a corner of the path.
    /// </summary>
    public static List<(double X, double Y)> Funnel(List<((double X, double Y) Left, (double X, double Y) Right)> gates,
        TracedPlane crowd)
    {
        var apex = gates[0].Left;
        var left = apex;
        var right = apex;
        int apexAt = 0, leftAt = 0, rightAt = 0;
        var corners = new List<(double X, double Y)> { apex };
        crowd.Path("taut path", corners, state: "path");
        int i = 1;
        while (i < gates.Count)
        {
            var (newLeft, newRight) = gates[i];
            if (Area2(apex, right, newRight) >= 0.0) // the right side can swing in (or stay)
            {
                if (apex == right || Area2(apex, left, newRight) < 0.0)
                {
                    (right, rightAt) = (newRight, i);
                }
                else // it would cross the left side: the left end is a corner
                {
                    Turn(corners, left, crowd);
                    apex = right = left;
                    apexAt = rightAt = leftAt;
                    i = apexAt + 1;
                    continue;
                }
            }
            if (Area2(apex, left, newLeft) <= 0.0) // the left side can swing in (or stay)
            {
                if (apex == left || Area2(apex, right, newLeft) > 0.0)
                {
                    (left, leftAt) = (newLeft, i);
                }
                else // it would cross the right side: the right end is a corner
                {
                    Turn(corners, right, crowd);
                    apex = left = right;
                    apexAt = leftAt = rightAt;
                    i = apexAt + 1;
                    continue;
                }
            }
            crowd.Path("funnel", [left, apex, right], state: "frontier");
            i++;
        }
        crowd.Path("funnel", []);
        Turn(corners, gates[^1].Left, crowd);
        return corners;
    }

    /// <summary>Add a point to the taut path, unless it adds nothing: a repeat, or a point straight on from the last.</summary>
    private static void Turn(List<(double X, double Y)> corners, (double X, double Y) p, TracedPlane crowd)
    {
        if (p == corners[^1])
        {
            return;
        }
        if (corners.Count >= 2 && Area2(corners[^2], corners[^1], p) == 0.0)
        {
            corners[^1] = p;
            crowd.Path("taut path", corners, state: "path");
        }
        else
        {
            corners.Add(p);
            crowd.Extend("taut path", p.X, p.Y);
        }
    }

    /// <summary>The length of a path, with square roots by Newton's method.</summary>
    private static double Length(List<(double X, double Y)> points)
    {
        double total = 0.0;
        for (int k = 0; k + 1 < points.Count; k++)
        {
            var (a, b) = (points[k], points[k + 1]);
            total += SquareRoot((b.X - a.X) * (b.X - a.X) + (b.Y - a.Y) * (b.Y - a.Y));
        }
        return total;
    }

    /// <summary>Newton's method from above: each step lands nearer the root, until it stops getting smaller.</summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double r = x > 1.0 ? x : 1.0;
        while (true)
        {
            double next = 0.5 * (r + x / r);
            if (next >= r)
            {
                return r;
            }
            r = next;
        }
    }

    /// <summary>The number to one decimal place, written the same way in every language.</summary>
    private static string OneDecimal(double value)
    {
        int tenths = (int)(value * 10.0 + 0.5);
        return $"{tenths / 10}.{tenths % 10}";
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Goal");
        t.Legend("frontier", "Funnel");
        t.Legend("path", "Taut path");
        t.Legend("visited", "Cells walked");
        t.Legend("rejected", "Wall");
        string[] cells = input.GetProperty("map").EnumerateArray().Select(row => row.GetString()!).ToArray();
        int rows = cells.Length, cols = cells[0].Length;
        (int R, int C) goal = (0, 0);
        for (int r = rows - 1; r >= 0; r--)
        {
            for (int c = cols - 1; c >= 0; c--)
            {
                if (cells[r][c] == 'G')
                {
                    goal = (r, c);
                }
            }
        }
        var agents = new List<(string Name, int R, int C)>();
        foreach (char name in "ABCDEF")
        {
            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    if (cells[r][c] == name)
                    {
                        agents.Add((name.ToString(), r, c));
                    }
                }
            }
        }
        TracedGrid cost = t.Grid("cost", JsonSerializer.SerializeToElement(new { cells }));
        TracedPlane crowd = t.Plane("crowd",
            JsonSerializer.SerializeToElement(new { x_min = -0.5, x_max = cols - 0.5, y_min = -0.5, y_max = rows - 0.5 }));
        for (int r = 0; r < rows; r++) // each run of wall cells along a row is one shaded rectangle
        {
            int c = 0;
            while (c < cols)
            {
                if (cells[r][c] != '#')
                {
                    c++;
                    continue;
                }
                int end = c;
                while (end + 1 < cols && cells[r][end + 1] == '#')
                {
                    end++;
                }
                double y = rows - 1 - r;
                crowd.Path($"wall {r + 1}.{c + 1}", [(c - 0.5, y - 0.5), (end + 0.5, y - 0.5), (end + 0.5, y + 0.5),
                    (c - 0.5, y + 0.5)], state: "rejected", fill: true);
                c = end + 1;
            }
        }
        int goalDot = crowd.Add(goal.C, rows - 1 - goal.R, "goal", "diamond");
        crowd.Mark(goalDot, "target");
        var dots = agents.Select(agent => crowd.Add(agent.C, rows - 1 - agent.R, agent.Name)).ToList();
        cost.Mark(goal.R, goal.C, "target");

        t.Note("One breadth-first search, outwards from the goal, gives every cell its distance to the goal");
        int[,] dist = Distances(cells, goal, cost);
        int searched = 0;
        foreach (int d in dist)
        {
            if (d >= 0)
            {
                searched++;
            }
        }
        crowd.SetField(Sharp * cols, Sharp * rows,
            (x, y) => dist[rows - 1 - Math.Min(rows - 1, (int)(y + 0.5)), Math.Min(cols - 1, (int)(x + 0.5))]);
        t.Note("Each cell points to its nearest neighbour: the flow field");
        int[,] arrow = Flow(dist, cost);

        t.Note("Every agent follows the arrow under it, all at once");
        var where = agents.Select(agent => (agent.R, agent.C)).ToList();
        var route = new List<(int R, int C)> { where[0] };
        bool moving = true;
        int tick = 0;
        while (moving)
        {
            moving = false;
            tick++;
            for (int k = 0; k < agents.Count; k++)
            {
                var (r, c) = where[k];
                if (dist[r, c] > 0)
                {
                    var (dr, dc) = Steps[arrow[r, c]];
                    where[k] = (r + dr, c + dc);
                    crowd.Move(dots[k], c + dc, rows - 1 - (r + dr));
                    moving = true;
                    if (k == 0)
                    {
                        route.Add(where[k]);
                    }
                }
            }
            t.Set("tick", tick);
        }

        TracedPlot chart = t.Plot("cells searched", ["A* for each agent"], "agents", "cells", steps: ["A* for each agent"]);
        chart.Reference("one flow field", searched);
        int total = 0;
        chart.Add("A* for each agent", 0, 0);
        for (int k = 0; k < agents.Count; k++)
        {
            total += AStar(cells, (agents[k].R, agents[k].C), goal);
            chart.Add("A* for each agent", k + 1, total);
        }
        t.Set("flow field cells", searched);
        t.Set("A* cells", total);

        string first = agents[0].Name;
        t.Note($"Agent {first} walked {route.Count - 1} steps along cell centres; pull that path tight");
        crowd.Path("cells walked", route.Select(cell => ((double)cell.C, (double)(rows - 1 - cell.R))).ToList(), state: "visited");
        List<(double X, double Y)> corners = Funnel(Portals(route, rows), crowd);
        int bends = corners.Count - 2;
        t.Note($"Taut path: {bends} {(bends == 1 ? "corner" : "corners")}, {OneDecimal(Length(corners))} long instead of {route.Count - 1}");
    }
}
