// Seam carving: make an image narrower by removing, one at a time, the connected top-to-bottom path of
// pixels that carries the least energy.
//
// The energy of a pixel is how much the image changes across it: the difference between its left and right
// neighbours plus the difference between the ones above and below. A vertical seam takes one pixel from each
// row, each within one column of the one above. cost[r][c], the least energy of a seam from the top row down
// to pixel (r, c), is its own energy plus the smallest of the three costs above it. The cheapest cell of the
// bottom row ends the best seam; following the choices back up gives the seam, and every row closes the gap.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class SeamCarving
{
    private const int Gone = 0; // the grey level shown where removed columns used to be
    private const int Sharp = 3; // field samples along each side of a pixel, so that pixels show as blocks

    /// <summary>How much the image changes across pixel (r, c); at an edge the pixel stands in for its missing neighbour.</summary>
    public static int Energy(List<List<int>> image, int r, int c)
    {
        int h = image.Count, w = image[0].Count;
        int left = image[r][Math.Max(c - 1, 0)], right = image[r][Math.Min(c + 1, w - 1)];
        int up = image[Math.Max(r - 1, 0)][c], down = image[Math.Min(r + 1, h - 1)][c];
        return Math.Abs(right - left) + Math.Abs(down - up);
    }

    /// <summary>The column, of c - 1, c and c + 1 in the row above, with the least cost. Ties go to c, then to the left.</summary>
    private static int Above(TracedGrid cost, int r, int c, int w)
    {
        int best = c;
        if (c > 0 && cost.Value(r - 1, c - 1) < cost.Value(r - 1, best))
        {
            best = c - 1;
        }
        if (c + 1 < w && cost.Value(r - 1, c + 1) < cost.Value(r - 1, best))
        {
            best = c + 1;
        }
        return best;
    }

    /// <summary>Fill the cost table for the current width and return the cheapest seam's column in every row.</summary>
    public static int[] FindSeam(List<List<int>> energies, TracedGrid cost)
    {
        int h = energies.Count, w = energies[0].Count;
        for (int c = 0; c < w; c++)
        {
            cost.Set(0, c, energies[0][c]);
        }
        for (int r = 1; r < h; r++)
        {
            for (int c = 0; c < w; c++)
            {
                cost.Set(r, c, energies[r][c] + cost.Value(r - 1, Above(cost, r, c, w)));
            }
        }
        int end = 0;
        for (int c = 1; c < w; c++)
        {
            if (cost.Value(h - 1, c) < cost.Value(h - 1, end))
            {
                end = c;
            }
        }
        var seam = new int[h];
        seam[h - 1] = end;
        for (int r = h - 1; r > 0; r--)
        {
            seam[r - 1] = Above(cost, r, seam[r], w);
        }
        return seam;
    }

    /// <summary>Colour the plane with the image, row 0 along the top, each pixel a square block; columns removed so far show as Gone.</summary>
    private static void Show(TracedPlane plane, List<List<int>> image, int width, int hi)
    {
        int h = image.Count, w = image[0].Count;
        plane.SetField(Sharp * width, Sharp * h, (x, y) =>
        {
            int r = h - 1 - Math.Min(h - 1, (int)(y + 0.5)), c = Math.Min(width - 1, (int)(x + 0.5));
            return c < w ? image[r][c] : Gone;
        }, lo: 0, hi: hi);
    }

    private static List<List<int>> Energies(List<List<int>> image)
    {
        var energies = new List<List<int>>();
        for (int r = 0; r < image.Count; r++)
        {
            var row = new List<int>();
            for (int c = 0; c < image[0].Count; c++)
            {
                row.Add(Energy(image, r, c));
            }
            energies.Add(row);
        }
        return energies;
    }

    /// <summary>Remove `seams` seams from the image, showing each. Returns, for every row, the original columns removed.</summary>
    public static List<List<int>> Carve(List<List<int>> image, int seams, TracedPlane picture, TracedPlane heat,
        TracedGrid cost, Tracer t)
    {
        int h = image.Count, width = image[0].Count;
        var original = Enumerable.Range(0, h).Select(_ => Enumerable.Range(0, width).ToList()).ToList(); // where each remaining pixel started
        var removed = Enumerable.Range(0, h).Select(_ => new List<int>()).ToList();
        int hottest = 0;
        for (int k = 1; k <= seams; k++)
        {
            int w = image[0].Count;
            List<List<int>> energies = Energies(image);
            if (k == 1)
            {
                hottest = energies.Max(row => row.Max());
            }
            Show(heat, energies, width, hottest);
            int[] seam = FindSeam(energies, cost);
            for (int r = 0; r < h; r++)
            {
                cost.Mark(r, seam[r], "path");
            }
            var line = Enumerable.Range(0, h).Select(r => ((double)seam[r], (double)(h - 1 - r))).ToList();
            heat.Path("seam", line, state: "path");
            picture.Path("seam", line, state: "path");
            int total = cost.Value(h - 1, seam[h - 1]);
            t.Set("seam energy", total);
            t.Note($"Seam {k} costs {total}: remove its pixel from every row");
            for (int r = 0; r < h; r++)
            {
                removed[r].Add(original[r][seam[r]]);
                image[r].RemoveAt(seam[r]);
                original[r].RemoveAt(seam[r]);
                cost.Mark(r, seam[r], "idle");
                cost.Clear(r, w - 1);
            }
            picture.Path("seam", []);
            heat.Path("seam", []);
            Show(picture, image, width, 9);
            picture.Path("removed", [(w - 1.5, -0.5), (width - 0.5, -0.5), (width - 0.5, h - 0.5), (w - 1.5, h - 0.5)],
                state: "rejected", fill: true);
        }
        return removed;
    }

    /// <summary>The `count` columns whose energies add up to least, ties to the left, in left-to-right order.</summary>
    public static List<int> CheapestColumns(List<List<int>> energies, int count)
    {
        int w = energies[0].Count;
        var totals = new int[w];
        for (int c = 0; c < w; c++)
        {
            foreach (var row in energies)
            {
                totals[c] += row[c];
            }
        }
        var chosen = new List<int>();
        for (int k = 0; k < count; k++)
        {
            int pick = -1;
            for (int c = 0; c < w; c++)
            {
                if (!chosen.Contains(c) && (pick < 0 || totals[c] < totals[pick]))
                {
                    pick = c;
                }
            }
            chosen.Add(pick);
        }
        chosen.Sort();
        return chosen;
    }

    /// <summary>The energy, in the original image, of the pixels removed.</summary>
    private static int Lost(List<List<int>> energies, List<List<int>> removed)
    {
        int total = 0;
        for (int r = 0; r < energies.Count; r++)
        {
            foreach (int c in removed[r])
            {
                total += energies[r][c];
            }
        }
        return total;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Seam");
        t.Legend("rejected", "Removed");
        var start = input.GetProperty("image").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(x => x.GetInt32()).ToList()).ToList();
        int h = start.Count, width = start[0].Count;
        int seams = input.GetProperty("seams").GetInt32();
        JsonElement spec = JsonSerializer.SerializeToElement(new { x_min = -0.5, x_max = width - 0.5, y_min = -0.5, y_max = h - 0.5 });
        TracedPlane picture = t.Plane("picture", spec);
        TracedPlane heat = t.Plane("energy", spec);
        TracedGrid cost = t.Table("cost", Enumerable.Range(0, h).Select(r => r.ToString()).ToList(),
            Enumerable.Range(0, width).Select(c => c.ToString()).ToList());
        Show(picture, start, width, 9);
        var image = start.Select(row => row.ToList()).ToList();
        List<List<int>> carved = Carve(image, seams, picture, heat, cost, t);

        // Compare with two ways that ignore the picture's content: crop the right edge, or drop whole columns.
        List<List<int>> energies = Energies(start);
        List<int> columns = CheapestColumns(energies, seams);
        var cropped = Enumerable.Range(0, h).Select(_ => Enumerable.Range(width - seams, seams).ToList()).ToList();
        var dropped = Enumerable.Range(0, h).Select(_ => columns.ToList()).ToList();
        t.Set("energy lost by cropping", Lost(energies, cropped));
        t.Set("energy lost by dropping columns", Lost(energies, dropped));
        t.Set("energy lost by seams", Lost(energies, carved));
        int narrow = width - seams;
        var kept = new[] { cropped, dropped, carved }
            .Select(gone => Enumerable.Range(0, h)
                .Select(r => Enumerable.Range(0, width).Where(c => !gone[r].Contains(c)).Select(c => start[r][c]).ToList())
                .ToList())
            .ToList();
        int across = 3 * narrow + 2; // three pictures with a column between each
        TracedPlane side = t.Plane("crop, columns, seams",
            JsonSerializer.SerializeToElement(new { x_min = -0.5, x_max = across - 0.5, y_min = -2.5, y_max = h - 0.5 }));
        side.SetField(Sharp * across, Sharp * (h + 2), (x, y) =>
        {
            int c = Math.Min(across - 1, (int)(x + 0.5)), row = Math.Min(h + 1, (int)(y + 2.5)); // rows 0 and 1 are blank, for the names
            if (row < 2 || c % (narrow + 1) == narrow)
            {
                return Gone;
            }
            return kept[c / (narrow + 1)][h + 1 - row][c % (narrow + 1)];
        }, lo: 0, hi: 9);
        string[] names = ["cropped", "columns", "seams"];
        for (int k = 0; k < names.Length; k++)
        {
            side.Add(k * (narrow + 1) + (narrow - 1) / 2.0, -1.0, names[k], "diamond");
        }
        t.Note($"Left to right: cropped, {seams} cheapest columns dropped, {seams} seams carved");
    }
}
