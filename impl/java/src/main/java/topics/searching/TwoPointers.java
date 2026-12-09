// Two pointers: find two values in a sorted array that add up to a target.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class TwoPointers {
    private TwoPointers() {}

    /**
     * Return indices {left, right}, left &lt; right, with a[left] + a[right] == target.
     * The array must be sorted. Returns {-1, -1} if no such pair exists.
     */
    public static int[] pairWithSum(TracedArray a, Tracer t, int target) {
        t.set("target", target);
        int left = 0;
        int right = a.size() - 1;
        a.pointer("left", left);
        a.pointer("right", right);
        while (left < right) {
            int total = a.get(left);
            total += a.get(right);
            t.set("sum", total);
            if (total == target) {
                a.mark(left, "path");
                a.mark(right, "path");
                return new int[] {left, right};
            }
            if (total < target) {
                a.mark(left, "rejected");  // too small even with the largest value left
                left++;
                a.pointer("left", left);
            } else {
                a.mark(right, "rejected");  // too large even with the smallest value left
                right--;
                a.pointer("right", right);
            }
        }
        t.note("The pointers met: no two values add up to the target");
        return new int[] {-1, -1};
    }

    public static void run(Json input, Tracer t) {
        pairWithSum(t.array("a", input.get("values")), t, input.get("target").asInt());
    }
}
