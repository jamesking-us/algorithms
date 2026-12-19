// Edge detection (Canny) and the Hough transform on a small grey image.
//
// Canny: blur the image a little, so that single noisy pixels do not look like edges; measure the gradient
// at every pixel with the Sobel filters; keep only pixels whose gradient is at least as strong as both
// neighbours across the edge (non-maximum suppression), which thins every edge to one pixel; then call a
// pixel strong above the high threshold and weak above the low one, and keep a weak pixel only if a chain of
// weak pixels joins it to a strong one (hysteresis). Hough: every edge pixel votes for each line through it,
// written as x cos(theta) + y sin(theta) = rho; lines that many pixels lie on collect many votes.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class EdgeDetection
{
    private static readonly int[][] Gauss = [[1, 2, 1], [2, 4, 2], [1, 2, 1]]; // weights out of 16
    private static readonly int[][] SobelX = [[-1, 0, 1], [-2, 0, 2], [-1, 0, 1]];
    private static readonly int[][] SobelY = [[-1, -2, -1], [0, 0, 0], [1, 2, 1]];
    private const double Tan22_5 = 0.41421356237309503; // tan(22.5 degrees): below this slope the gradient counts as horizontal
    private const double Tan67_5 = 2.414213562373095; // tan(67.5 degrees): above this it counts as vertical
    private const int Angles = 12; // theta = 0, 15, ..., 165 degrees
    private const int Step = 15;
    private const int Sharp = 3; // field samples along each side of a pixel, so that pixels show as blocks
    private static readonly double[] Cos = Enumerable.Range(0, Angles).Select(k => Fmath.Cos(k * Fmath.Pi / Angles)).ToArray();
    private static readonly double[] Sin = Enumerable.Range(0, Angles).Select(k => Fmath.Sin(k * Fmath.Pi / Angles)).ToArray();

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

    /// <summary>A value that is never negative, rounded to one decimal place for display.</summary>
    private static double Tenths(double value) => (int)(value * 10.0 + 0.5) / 10.0;

    /// <summary>The image filtered with a 3x3 kernel, divided by scale. The outermost pixels are copied (blur) or 0.</summary>
    public static double[][] Filtered(double[][] image, int[][] kernel, double scale)
    {
        int h = image.Length, w = image[0].Length;
        double[][] output = image.Select(row => row.Select(x => scale > 1.0 ? x : 0.0).ToArray()).ToArray();
        for (int r = 1; r < h - 1; r++)
        {
            for (int c = 1; c < w - 1; c++)
            {
                double total = 0.0;
                for (int i = 0; i < 3; i++)
                {
                    for (int j = 0; j < 3; j++)
                    {
                        total += kernel[i][j] * image[r - 1 + i][c - 1 + j];
                    }
                }
                output[r][c] = total / scale;
            }
        }
        return output;
    }

    /// <summary>The step (dr, dc) to the neighbour across the edge, along the gradient, rounded to one of four directions.</summary>
    private static (int Dr, int Dc) Across(double gx, double gy)
    {
        double ax = Math.Abs(gx), ay = Math.Abs(gy);
        if (ay <= Tan22_5 * ax)
        {
            return (0, 1); // the gradient runs left to right: the edge is vertical
        }
        if (ay >= Tan67_5 * ax)
        {
            return (1, 0); // the gradient runs up and down: the edge is horizontal
        }
        return gx * gy > 0.0 ? (1, 1) : (1, -1);
    }

    /// <summary>
    /// Non-maximum suppression: keep a pixel only where its gradient is at least as strong as both neighbours
    /// across the edge (strictly stronger than the one before, so that a two-pixel ridge keeps one pixel).
    /// </summary>
    public static double[][] Thin(double[][] magnitude, double[][] gx, double[][] gy)
    {
        int h = magnitude.Length, w = magnitude[0].Length;
        double[][] output = Enumerable.Range(0, h).Select(_ => new double[w]).ToArray();
        for (int r = 1; r < h - 1; r++)
        {
            for (int c = 1; c < w - 1; c++)
            {
                var (dr, dc) = Across(gx[r][c], gy[r][c]);
                double m = magnitude[r][c];
                if (m > magnitude[r - dr][c - dc] && m >= magnitude[r + dr][c + dc])
                {
                    output[r][c] = m;
                }
            }
        }
        return output;
    }

    /// <summary>Find strong and weak pixels and keep the weak ones joined to a strong one. Returns the edge pixels.</summary>
    public static List<(int R, int C)> Hysteresis(TracedPlane picture, double[][] thinned, double low, double high, Tracer t)
    {
        int h = thinned.Length, w = thinned[0].Length;
        var point = new int[h, w];
        var strong = new List<int>();
        var weak = new List<int>();
        for (int r = 0; r < h; r++)
        {
            for (int c = 0; c < w; c++)
            {
                point[r, c] = -1;
                if (thinned[r][c] >= low)
                {
                    point[r, c] = picture.Add(c, h - 1 - r);
                    (thinned[r][c] >= high ? strong : weak).Add(point[r, c]);
                }
            }
        }
        picture.MarkAll(strong, "done");
        picture.MarkAll(weak, "frontier");
        t.Set("strong", strong.Count);
        t.Set("weak", weak.Count);
        t.Note("Keep each weak pixel that a chain of weak pixels joins to a strong one");
        var kept = new bool[h, w];
        var queue = new Queue<(int, int)>();
        for (int r = 0; r < h; r++)
        {
            for (int c = 0; c < w; c++)
            {
                kept[r, c] = thinned[r][c] >= high;
                if (kept[r, c])
                {
                    queue.Enqueue((r, c));
                }
            }
        }
        while (queue.Count > 0)
        {
            var (r, c) = queue.Dequeue();
            for (int dr = -1; dr <= 1; dr++)
            {
                for (int dc = -1; dc <= 1; dc++)
                {
                    int nr = r + dr, nc = c + dc;
                    if (0 <= nr && nr < h && 0 <= nc && nc < w && point[nr, nc] >= 0 && !kept[nr, nc])
                    {
                        kept[nr, nc] = true;
                        picture.Mark(point[nr, nc], "done");
                        queue.Enqueue((nr, nc));
                    }
                }
            }
        }
        var lonely = new List<int>();
        var edges = new List<(int, int)>();
        for (int r = 0; r < h; r++)
        {
            for (int c = 0; c < w; c++)
            {
                if (point[r, c] < 0)
                {
                    continue;
                }
                if (kept[r, c])
                {
                    edges.Add((r, c));
                }
                else
                {
                    lonely.Add(point[r, c]);
                }
            }
        }
        if (lonely.Count > 0)
        {
            picture.MarkAll(lonely, "rejected");
            picture.RemoveAll(lonely);
        }
        t.Set("edge pixels", strong.Count + weak.Count - lonely.Count);
        return edges;
    }

    /// <summary>The smallest whole number at least as large as the image's diagonal: no rho is larger.</summary>
    private static int Reach(int h, int w)
    {
        int d = 0;
        while (d * d < (w - 1) * (w - 1) + (h - 1) * (h - 1))
        {
            d++;
        }
        return d;
    }

    /// <summary>Every edge pixel votes once for each angle. Returns the accumulator, indexed [angle][rho + w - 1].</summary>
    public static int[][] Hough(TracedPlane votes, List<(int R, int C)> edges, int h, int w, Tracer t)
    {
        int lowest = 1 - w; // x cos(theta) + y sin(theta) is never below -(w - 1), since sin(theta) >= 0
        int bins = Reach(h, w) - lowest + 1;
        int[][] acc = Enumerable.Range(0, Angles).Select(_ => new int[bins]).ToArray();
        for (int n = 0; n < edges.Count; n++)
        {
            var (r, c) = edges[n];
            double x = c, y = h - 1 - r;
            for (int k = 0; k < Angles; k++)
            {
                double rho = x * Cos[k] + y * Sin[k];
                acc[k][(int)Math.Floor(rho + 0.5) - lowest] += 1;
            }
            if (n + 1 == edges.Count || edges[n + 1].R != r) // show the votes after each row of the image
            {
                votes.SetField(Angles, bins, (a, p) => acc[(int)(a + 0.5) / Step][(int)(p - lowest + 0.5)], lo: 0, hi: h);
                t.Set("votes cast", (n + 1) * Angles);
            }
        }
        return acc;
    }

    /// <summary>
    /// Up to `count` (angle, rho bin) cells with the most votes, at least `least`, none next to one already
    /// taken (the angle wraps round). Ties go to the smaller angle, then the smaller rho.
    /// </summary>
    public static List<(int K, int B)> Strongest(int[][] acc, int count, int least)
    {
        var taken = new List<(int K, int B)>();
        for (int n = 0; n < count; n++)
        {
            (int K, int B)? pick = null;
            int most = least - 1;
            for (int k = 0; k < Angles; k++)
            {
                for (int b = 0; b < acc[k].Length; b++)
                {
                    bool near = false;
                    foreach (var (tk, tb) in taken)
                    {
                        int dk = (k - tk + Angles) % Angles;
                        if ((dk <= 1 || dk == Angles - 1) && Math.Abs(b - tb) <= 1)
                        {
                            near = true;
                        }
                    }
                    if (acc[k][b] > most && !near)
                    {
                        pick = (k, b);
                        most = acc[k][b];
                    }
                }
            }
            if (pick is null)
            {
                break;
            }
            taken.Add(pick.Value);
        }
        return taken;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Edge");
        t.Legend("frontier", "Weak, not yet joined");
        t.Legend("rejected", "Weak, alone");
        t.Legend("target", "Line found");
        double[][] image = input.GetProperty("image").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(x => x.GetDouble()).ToArray()).ToArray();
        int h = image.Length, w = image[0].Length;
        if (input.TryGetProperty("noise", out JsonElement noise) && noise.GetInt32() > 0)
        {
            var prng = new Prng(input.GetProperty("seed").GetUInt64());
            int spread = noise.GetInt32();
            for (int r = 0; r < h; r++)
            {
                for (int c = 0; c < w; c++)
                {
                    double shaken = image[r][c] + prng.NextInt(2 * spread + 1) - spread;
                    image[r][c] = Math.Min(9, Math.Max(0, (int)shaken));
                }
            }
        }
        TracedPlane picture = t.Plane("picture",
            JsonSerializer.SerializeToElement(new { x_min = -0.5, x_max = w - 0.5, y_min = -0.5, y_max = h - 0.5 }));
        TracedPlane votes = t.Plane("votes", JsonSerializer.SerializeToElement(new
        {
            x_min = 0, x_max = (Angles - 1) * Step, y_min = 1 - w, y_max = Reach(h, w),
            x_label = "theta (degrees)", y_label = "rho",
        }));

        // Colour the picture with a, row 0 along the top, each pixel a square block, to one decimal place.
        void Show(double[][] a, double hi) =>
            picture.SetField(Sharp * w, Sharp * h,
                (x, y) => Tenths(a[h - 1 - Math.Min(h - 1, (int)(y + 0.5))][Math.Min(w - 1, (int)(x + 0.5))]), lo: 0, hi: hi);

        Show(image, 9);
        t.Note("Blur with weights 1 2 1 / 2 4 2 / 1 2 1, out of 16, so that single noisy pixels count for less");
        double[][] blurred = Filtered(image, Gauss, 16.0);
        Show(blurred, 9);
        double[][] gx = Filtered(blurred, SobelX, 1.0);
        double[][] gy = Filtered(blurred, SobelY, 1.0);
        double[][] magnitude = Enumerable.Range(0, h)
            .Select(r => Enumerable.Range(0, w).Select(c => SquareRoot(gx[r][c] * gx[r][c] + gy[r][c] * gy[r][c])).ToArray())
            .ToArray();
        t.Note("Sobel: the gradient's strength at each pixel");
        Show(magnitude, 36);
        t.Note("Keep only pixels at least as strong as both neighbours across the edge");
        double[][] thinned = Thin(magnitude, gx, gy);
        Show(thinned, 36);
        int low = input.GetProperty("low").GetInt32(), high = input.GetProperty("high").GetInt32();
        t.Set("low", low);
        t.Set("high", high);
        List<(int R, int C)> edges = Hysteresis(picture, thinned, low, high, t);
        Show(image, 9);

        t.Note("Hough: each edge pixel votes for every line through it, one per angle");
        int[][] acc = Hough(votes, edges, h, w, t);
        foreach (var (k, b) in Strongest(acc, input.GetProperty("lines").GetInt32(), input.GetProperty("votes").GetInt32()))
        {
            int rho = b + 1 - w;
            int found = votes.Add(k * Step, rho, $"{acc[k][b]} votes", "diamond");
            votes.Mark(found, "target");
            (double, double)[] ends;
            if (Math.Abs(Sin[k]) >= Math.Abs(Cos[k])) // closer to horizontal: run across from left to right
            {
                ends = [(-0.5, (rho + 0.5 * Cos[k]) / Sin[k]), (w - 0.5, (rho - (w - 0.5) * Cos[k]) / Sin[k])];
            }
            else
            {
                ends = [((rho + 0.5 * Sin[k]) / Cos[k], -0.5), ((rho - (h - 0.5) * Sin[k]) / Cos[k], h - 0.5)];
            }
            picture.Path($"theta {k * Step}, rho {rho}", ends, state: "target");
        }
    }
}
