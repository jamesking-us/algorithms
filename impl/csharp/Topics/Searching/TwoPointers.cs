// Two pointers: find two values in a sorted array that add up to a target.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class TwoPointers
{
    /// <summary>
    /// Return indices (left, right), left &lt; right, with a[left] + a[right] == target.
    /// The array must be sorted. Returns (-1, -1) if no such pair exists.
    /// </summary>
    public static (int Left, int Right) PairWithSum(TracedArray a, Tracer t, int target)
    {
        t.Set("target", target);
        int left = 0;
        int right = a.Length - 1;
        a.Pointer("left", left);
        a.Pointer("right", right);
        while (left < right)
        {
            int total = a.Get(left);
            total += a.Get(right);
            t.Set("sum", total);
            if (total == target)
            {
                a.Mark(left, "path");
                a.Mark(right, "path");
                return (left, right);
            }
            if (total < target)
            {
                a.Mark(left, "rejected");  // too small even with the largest value left
                left++;
                a.Pointer("left", left);
            }
            else
            {
                a.Mark(right, "rejected");  // too large even with the smallest value left
                right--;
                a.Pointer("right", right);
            }
        }
        t.Note("The pointers met: no two values add up to the target");
        return (-1, -1);
    }

    public static void Run(JsonElement input, Tracer t) =>
        PairWithSum(t.Array("a", input.GetProperty("values")), t, input.GetProperty("target").GetInt32());
}
