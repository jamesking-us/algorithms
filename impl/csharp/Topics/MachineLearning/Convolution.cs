// Convolution: slide a small grid of weights over an image and, at every stop, add up weight times pixel.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Convolution
{
    /// <summary>Whether the window whose top left corner is (top, left) covers cell (r, c).</summary>
    private static bool Covers(int top, int left, int size, int r, int c) =>
        top <= r && r < top + size && left <= c && c < left + size;

    private static bool OnImage(TracedGrid image, int r, int c) => 0 <= r && r < image.Rows && 0 <= c && c < image.Cols;

    /// <summary>Show where the window is now: clear the cells it has left and mark the cells it has reached.</summary>
    private static void MoveWindow(TracedGrid image, int size, int oldTop, int oldLeft, int top, int left)
    {
        for (int r = oldTop; r < oldTop + size; r++)
        {
            for (int c = oldLeft; c < oldLeft + size; c++)
            {
                if (OnImage(image, r, c) && !Covers(top, left, size, r, c))
                {
                    image.Mark(r, c, "idle");
                }
            }
        }
        for (int r = top; r < top + size; r++)
        {
            for (int c = left; c < left + size; c++)
            {
                if (OnImage(image, r, c) && !Covers(oldTop, oldLeft, size, r, c))
                {
                    image.Mark(r, c, "active");
                }
            }
        }
    }

    /// <summary>The sum of kernel weight times image value over the window at (top, left). Outside the image counts as zero.</summary>
    public static int WeightedSum(TracedGrid image, TracedGrid kernel, Tracer t, int top, int left)
    {
        int total = 0;
        for (int u = 0; u < kernel.Rows; u++)
        {
            for (int v = 0; v < kernel.Cols; v++)
            {
                int r = top + u;
                int c = left + v;
                if (OnImage(image, r, c))
                {
                    int pixel = image.Get(r, c);
                    int weight = kernel.Get(u, v);
                    total += pixel * weight;
                    t.Set("sum", total);
                }
            }
        }
        return total;
    }

    /// <summary>
    /// Fill <paramref name="output"/>: cell (i, j) is the weighted sum for the window <paramref name="stride"/> times (i, j)
    /// cells from the corner. <paramref name="padding"/> is how far the first window hangs over the top and left edges.
    /// The first <paramref name="shown"/> windows are recorded product by product; after that only each window's sum is.
    /// </summary>
    public static void Convolve(TracedGrid image, TracedGrid kernel, TracedGrid output, Tracer t, int stride, int padding, int shown)
    {
        int size = kernel.Rows;
        int oldTop = -padding - size; // before its first stop the window is off the image, above it
        int oldLeft = -padding;
        for (int i = 0; i < output.Rows; i++)
        {
            for (int j = 0; j < output.Cols; j++)
            {
                int top = i * stride - padding;
                int left = j * stride - padding;
                MoveWindow(image, size, oldTop, oldLeft, top, left);
                oldTop = top;
                oldLeft = left;
                int window = i * output.Cols + j;
                if (window == shown)
                {
                    t.Note("The remaining windows work the same way: only their sums are shown");
                }
                if (window >= shown)
                {
                    t.Pause();
                }
                int total = WeightedSum(image, kernel, t, top, left);
                if (window >= shown)
                {
                    t.Resume();
                    t.Set("sum", total);
                }
                output.Set(i, j, total);
            }
        }
        MoveWindow(image, size, oldTop, oldLeft, image.Rows, oldLeft);
    }

    private static List<string> Numbers(int count) => Enumerable.Range(0, count).Select(k => k.ToString()).ToList();

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid image = t.Grid("image", input.GetProperty("image"));
        TracedGrid kernel = t.Grid("kernel", input.GetProperty("kernel"));
        int stride = input.GetProperty("stride").GetInt32();
        int padding = input.GetProperty("padding").GetInt32();
        int rows = (image.Rows + 2 * padding - kernel.Rows) / stride + 1;
        int cols = (image.Cols + 2 * padding - kernel.Cols) / stride + 1;
        TracedGrid output = t.Table("output", Numbers(rows), Numbers(cols));
        t.Set("stride", stride);
        t.Set("padding", padding);
        Convolve(image, kernel, output, t, stride, padding, input.GetProperty("shown").GetInt32());
    }
}
