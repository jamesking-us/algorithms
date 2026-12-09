// Meet in the middle: subset sum by listing the sums of each half and matching them up.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class MeetInTheMiddle
{
    /// <summary>Fill sums with the sum of every subset of values[lo .. hi - 1], in no particular order.</summary>
    /// <remarks>Entry mask is the subset that holds values[lo + k] exactly when bit k of mask is set.</remarks>
    public static void SubsetSums(TracedArray values, int lo, int hi, TracedArray sums)
    {
        sums.Set(0, 0);
        int size = 1;
        for (int k = 0; k < hi - lo; k++)
        {
            values.Pointer("item", lo + k);
            int value = values.Get(lo + k);
            for (int mask = 0; mask < size; mask++) // every subset so far, now with the item added
            {
                int total = sums.Get(mask);
                sums.Set(size + mask, total + value);
            }
            size *= 2;
        }
        values.Pointer("item", -1);
    }

    /// <summary>Fill sums with the sum of every subset of values[lo .. hi - 1], in increasing order.</summary>
    /// <remarks>masks[j] becomes the subset whose sum ends up at j: bit k is set when it holds values[lo + k].</remarks>
    public static void SortedSubsetSums(TracedArray values, int lo, int hi, TracedArray sums, int[] masks)
    {
        sums.Set(0, 0);
        masks[0] = 0;
        int size = 1;
        for (int k = 0; k < hi - lo; k++)
        {
            values.Pointer("item", lo + k);
            int value = values.Get(lo + k);
            // The old sums, and the old sums plus the item, are two sorted lists. Merge them from
            // the back, so that no old sum is overwritten before it is read.
            int i = size - 1;
            int j = size - 1;
            for (int output = 2 * size - 1; output >= 0; output--)
            {
                if (j < 0)
                {
                    break; // the old sums that are left are already in place
                }
                int withItem = sums.Get(j) + value;
                if (i >= 0)
                {
                    int without = sums.Get(i);
                    if (without > withItem)
                    {
                        sums.Set(output, without);
                        masks[output] = masks[i];
                        i--;
                        continue;
                    }
                }
                sums.Set(output, withItem);
                masks[output] = masks[j] | (1 << k);
                j--;
            }
            size *= 2;
        }
        values.Pointer("item", -1);
    }

    /// <summary>Binary search the sorted sums for need; return its index or -1.</summary>
    private static int Find(TracedArray sums, int need)
    {
        int lo = 0;
        int hi = sums.Length - 1;
        while (lo <= hi)
        {
            int mid = lo + (hi - lo) / 2;
            sums.Pointer("mid", mid);
            int value = sums.Get(mid);
            if (value == need)
            {
                return mid;
            }
            if (value < need)
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid - 1;
            }
        }
        sums.Pointer("mid", -1);
        return -1;
    }

    /// <summary>The indices that a subset mask of the half starting at lo picks.</summary>
    private static List<int> Chosen(int lo, int mask)
    {
        var picked = new List<int>();
        for (int k = 0; mask > 0; k++)
        {
            if (mask % 2 == 1)
            {
                picked.Add(lo + k);
            }
            mask /= 2;
        }
        return picked;
    }

    /// <summary>Is there a subset of values that adds up to target?</summary>
    public static bool SubsetSum(TracedArray values, Tracer t, int target)
    {
        t.Set("target", target);
        int n = values.Length;
        int half = n / 2;
        values.Range("left half", 0, half - 1);
        values.Range("right half", half, n - 1);
        t.Set("brute force sums", 1 << n);
        t.Set("sums listed", (1 << half) + (1 << (n - half)));

        TracedArray left = t.Array("left sums", new int[1 << half]);
        SubsetSums(values, 0, half, left);
        TracedArray right = t.Array("right sums", new int[1 << (n - half)]);
        int[] rightSubsets = new int[right.Length];
        SortedSubsetSums(values, half, n, right, rightSubsets);

        // For each left sum, the right half must supply exactly what is missing.
        for (int i = 0; i < left.Length; i++)
        {
            left.Pointer("i", i);
            int need = target - left.Get(i);
            t.Set("need", need);
            int j = Find(right, need);
            if (j >= 0)
            {
                left.Mark(i, "path");
                right.Mark(j, "path");
                List<int> picked = [.. Chosen(0, i), .. Chosen(half, rightSubsets[j])];
                foreach (int index in picked)
                {
                    values.Mark(index, "path");
                }
                t.Set("subset", picked.Count > 0 ? string.Join(" + ", picked.Select(values.Peek)) : "empty");
                return true;
            }
            left.Mark(i, "rejected");
        }
        left.Pointer("i", -1);
        t.Note("No left sum has its partner on the right: no subset adds up to the target");
        return false;
    }

    public static void Run(JsonElement input, Tracer t) =>
        SubsetSum(t.Array("values", input.GetProperty("values")), t, input.GetProperty("target").GetInt32());
}
