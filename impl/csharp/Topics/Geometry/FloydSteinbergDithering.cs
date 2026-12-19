// Dithering: show a grey image with black and white pixels only, so that from a distance the greys survive.
//
// Thresholding turns each pixel white if it is at least half grey and black if not, which wipes out every
// shade in between and draws bands. Ordered dithering compares each pixel with its own threshold from a
// repeating 4x4 Bayer matrix, so a grey becomes a fixed pattern with the right share of white. Floyd-Steinberg
// error diffusion goes through the pixels in reading order, rounds each one to black or white, and hands the
// rounding error on to the four neighbours not yet visited: 7/16 to the right, 3/16 below left, 5/16 below and
// 1/16 below right. What one pixel gets wrong, the next ones make up for.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class FloydSteinbergDithering
{
    private static readonly int[][] Bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
    private static readonly (int Down, int Right, int Share)[] Shares = [(0, 1, 7), (1, -1, 3), (1, 0, 5), (1, 1, 1)];
    private const int DetailedRows = 2; // rows shown pixel by pixel; the rest are shown a row at a time
    private const double Gap = -0.5; // the shade of the border between the four pictures
    private const int Sharp = 3; // field samples along each side of a pixel, so that pixels show as blocks

    /// <summary>White where the grey is at least one half, black elsewhere.</summary>
    public static double[][] Threshold(double[][] grey) =>
        grey.Select(row => row.Select(v => v >= 0.5 ? 1.0 : 0.0).ToArray()).ToArray();

    /// <summary>White where the grey is above the pixel's own threshold from the tiled Bayer matrix.</summary>
    public static double[][] Ordered(double[][] grey) =>
        grey.Select((row, r) => row.Select((v, c) => v > (Bayer[r % 4][c % 4] + 0.5) / 16.0 ? 1.0 : 0.0).ToArray()).ToArray();

    /// <summary>Floyd-Steinberg error diffusion in place on the buffer, which starts as the grey image.</summary>
    public static double[][] Diffuse(TracedGrid buffer, Tracer t, int h, int w, double[][] shown, Action update)
    {
        double[][] work = Enumerable.Range(0, h).Select(r => Enumerable.Range(0, w).Select(c => buffer.RealValue(r, c)).ToArray()).ToArray();
        double[][] output = Enumerable.Range(0, h).Select(_ => new double[w]).ToArray();
        for (int r = 0; r < h; r++)
        {
            bool detailed = r < DetailedRows;
            if (r == DetailedRows)
            {
                t.Note("The other rows go the same way; each is shown when it is done");
            }
            if (!detailed)
            {
                t.Pause();
            }
            for (int c = 0; c < w; c++)
            {
                double old = work[r][c];
                double now = old >= 0.5 ? 1.0 : 0.0;
                double error = old - now;
                output[r][c] = now;
                buffer.SetReal(r, c, now);
                buffer.Mark(r, c, now == 1.0 ? "visited" : "done");
                foreach (var (down, right, share) in Shares)
                {
                    int nr = r + down, nc = c + right;
                    if (nr < h && 0 <= nc && nc < w)
                    {
                        work[nr][nc] += error * share / 16.0;
                        buffer.SetReal(nr, nc, work[nr][nc]);
                    }
                }
            }
            if (!detailed)
            {
                t.Resume();
                for (int c = 0; c < w; c++)
                {
                    buffer.SetReal(r, c, output[r][c]);
                    buffer.Mark(r, c, output[r][c] == 1.0 ? "visited" : "done");
                }
            }
            for (int c = 0; c < w; c++)
            {
                shown[r][c] = output[r][c];
            }
            update();
        }
        return output;
    }

    /// <summary>The share of white pixels, in percent, rounded down.</summary>
    public static int WhiteShare(double[][] picture)
    {
        int white = 0;
        foreach (double[] row in picture)
        {
            foreach (double v in row)
            {
                if (v == 1.0)
                {
                    white++;
                }
            }
        }
        return white * 100 / (picture.Length * picture[0].Length);
    }

    /// <summary>The average grey, in percent of white, rounded down.</summary>
    public static int WhiteShareOfGrey(double[][] grey)
    {
        double total = 0.0;
        foreach (double[] row in grey)
        {
            foreach (double v in row)
            {
                total += v;
            }
        }
        return (int)(total * 100.0 / (grey.Length * grey[0].Length));
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "White");
        t.Legend("done", "Black");
        int levels = input.GetProperty("levels").GetInt32();
        double[][] grey = input.GetProperty("image").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(x => (double)x.GetInt32() / levels).ToArray()).ToArray();
        int h = grey.Length, w = grey[0].Length;
        // Four pictures in a square: grey and thresholded on top, ordered and diffused below, with a border
        // between them and a row above each pair for its name.
        double[][] Blank() => Enumerable.Range(0, h).Select(_ => Enumerable.Repeat(Gap, w).ToArray()).ToArray();
        double[][][] quadrants = [grey, Blank(), Blank(), Blank()];
        TracedPlane mosaic = t.Plane("pictures",
            JsonSerializer.SerializeToElement(new { x_min = -0.5, x_max = 2 * w + 0.5, y_min = -0.5, y_max = 2 * h + 1.5 }));

        double Shade(double x, double y)
        {
            int c = Math.Min(2 * w, (int)(x + 0.5)), row = Math.Min(2 * h + 1, (int)(y + 0.5));
            if (c == w || row == h || row == 2 * h + 1)
            {
                return Gap;
            }
            double[][] picture = quadrants[(row > h ? 0 : 2) + (c > w ? 1 : 0)];
            double value = picture[row > h ? 2 * h - row : h - 1 - row][c > w ? c - w - 1 : c];
            return value > 0.0 ? (int)(value * 100.0 + 0.5) / 100.0 : value; // to two places, for display
        }

        void Update() => mosaic.SetField(Sharp * (2 * w + 1), Sharp * (2 * h + 2), Shade, lo: Gap, hi: 1.0);

        string[] names = ["grey", "threshold", "Bayer 4x4", "error diffusion"];
        for (int k = 0; k < names.Length; k++)
        {
            mosaic.Add((w + 1) * (k % 2) + (w - 1) / 2.0, k < 2 ? 2 * h + 1 : h, names[k], "diamond");
        }
        Update();
        t.Set("grey", WhiteShareOfGrey(grey));

        quadrants[1] = Threshold(grey);
        Update();
        t.Set("threshold", WhiteShare(quadrants[1]));
        t.Note("Threshold at one half: every shade becomes black or white, and the steps between them are lost");

        quadrants[2] = Ordered(grey);
        Update();
        t.Set("Bayer", WhiteShare(quadrants[2]));
        t.Note("Ordered dithering: each pixel has its own threshold from the 4x4 Bayer matrix");

        t.Note("Error diffusion: round each pixel and pass the error on, 7/16 right, 3/16, 5/16 and 1/16 below");
        TracedGrid buffer = t.Grid("buffer", JsonSerializer.SerializeToElement(new
        {
            values = grey,
            row_labels = Enumerable.Range(0, h).Select(r => r.ToString()).ToArray(),
            col_labels = Enumerable.Range(0, w).Select(c => c.ToString()).ToArray(),
        }));
        double[][] output = Diffuse(buffer, t, h, w, quadrants[3], Update);
        t.Set("diffusion", WhiteShare(output));
    }
}
