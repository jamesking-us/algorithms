// Convolution: slide a small grid of weights over an image and, at every stop, add up weight times pixel.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Convolution {
    private Convolution() {}

    /** Whether the window whose top left corner is (top, left) covers cell (r, c). */
    private static boolean covers(int top, int left, int size, int r, int c) {
        return top <= r && r < top + size && left <= c && c < left + size;
    }

    private static boolean onImage(TracedGrid image, int r, int c) {
        return 0 <= r && r < image.rows() && 0 <= c && c < image.cols();
    }

    /** Show where the window is now: clear the cells it has left and mark the cells it has reached. */
    private static void moveWindow(TracedGrid image, int size, int oldTop, int oldLeft, int top, int left) {
        for (int r = oldTop; r < oldTop + size; r++) {
            for (int c = oldLeft; c < oldLeft + size; c++) {
                if (onImage(image, r, c) && !covers(top, left, size, r, c)) {
                    image.mark(r, c, "idle");
                }
            }
        }
        for (int r = top; r < top + size; r++) {
            for (int c = left; c < left + size; c++) {
                if (onImage(image, r, c) && !covers(oldTop, oldLeft, size, r, c)) {
                    image.mark(r, c, "active");
                }
            }
        }
    }

    /** The sum of kernel weight times image value over the window at (top, left). Outside the image counts as zero. */
    public static int weightedSum(TracedGrid image, TracedGrid kernel, Tracer t, int top, int left) {
        int total = 0;
        for (int u = 0; u < kernel.rows(); u++) {
            for (int v = 0; v < kernel.cols(); v++) {
                int r = top + u;
                int c = left + v;
                if (onImage(image, r, c)) {
                    int pixel = image.get(r, c);
                    int weight = kernel.get(u, v);
                    total += pixel * weight;
                    t.set("sum", total);
                }
            }
        }
        return total;
    }

    /**
     * Fill {@code output}: cell (i, j) is the weighted sum for the window {@code stride} times (i, j) cells from the corner.
     *
     * <p>{@code padding} is how far the first window hangs over the top and left edges. The first {@code shown}
     * windows are recorded product by product; after that only each window's sum is.
     */
    public static void convolve(TracedGrid image, TracedGrid kernel, TracedGrid output, Tracer t, int stride, int padding, int shown) {
        int size = kernel.rows();
        int oldTop = -padding - size; // before its first stop the window is off the image, above it
        int oldLeft = -padding;
        for (int i = 0; i < output.rows(); i++) {
            for (int j = 0; j < output.cols(); j++) {
                int top = i * stride - padding;
                int left = j * stride - padding;
                moveWindow(image, size, oldTop, oldLeft, top, left);
                oldTop = top;
                oldLeft = left;
                int window = i * output.cols() + j;
                if (window == shown) {
                    t.note("The remaining windows work the same way: only their sums are shown");
                }
                if (window >= shown) {
                    t.pause();
                }
                int total = weightedSum(image, kernel, t, top, left);
                if (window >= shown) {
                    t.resume();
                    t.set("sum", total);
                }
                output.set(i, j, total);
            }
        }
        moveWindow(image, size, oldTop, oldLeft, image.rows(), oldLeft);
    }

    private static List<String> numbers(int count) {
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            labels.add(Integer.toString(k));
        }
        return labels;
    }

    public static void run(Json input, Tracer t) {
        TracedGrid image = t.grid("image", input.get("image"));
        TracedGrid kernel = t.grid("kernel", input.get("kernel"));
        int stride = input.get("stride").asInt();
        int padding = input.get("padding").asInt();
        int rows = (image.rows() + 2 * padding - kernel.rows()) / stride + 1;
        int cols = (image.cols() + 2 * padding - kernel.cols()) / stride + 1;
        TracedGrid output = t.table("output", numbers(rows), numbers(cols));
        t.set("stride", stride);
        t.set("padding", padding);
        convolve(image, kernel, output, t, stride, padding, input.get("shown").asInt());
    }
}
