// Big integer arithmetic: add and multiply numbers of any length, one decimal digit at a time, carrying as on paper.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class BigIntegerArithmetic
{
    private const int Carry = 0, AddendX = 1, AddendY = 2, Sum = 3; // the rows of the addition table
    private const int FactorX = 0, FactorY = 1, Product = 2; // the rows of the multiplication table

    /// <summary>
    /// A table with a column for each decimal place, the units on the right. The column headed k is worth 10^k.
    /// numbers[r] fills row r, written from the right; the other rows start blank.
    /// </summary>
    public static TracedGrid DigitTable(IReadOnlyList<string> rows, IReadOnlyList<string> numbers, int width, Tracer t)
    {
        var values = new List<int?[]>();
        for (int r = 0; r < rows.Count; r++)
        {
            string number = r < numbers.Count ? numbers[r] : "";
            int blank = width - number.Length;
            values.Add(Enumerable.Range(0, width).Select(c => c < blank ? (int?)null : number[c - blank] - '0').ToArray());
        }
        List<string> places = Enumerable.Range(0, width).Reverse().Select(k => k.ToString()).ToList();
        return t.Grid("digits", JsonSerializer.SerializeToElement(new { values, row_labels = rows, col_labels = places }));
    }

    /// <summary>The number in a row of the table, without leading zeros or blanks.</summary>
    public static string ReadRow(TracedGrid digits, int row)
    {
        var text = new StringBuilder();
        for (int c = 0; c < digits.Cols; c++)
        {
            if (text.Length > 0 || digits.Value(row, c) != 0)
            {
                text.Append((char)('0' + digits.Value(row, c)));
            }
        }
        return text.Length > 0 ? text.ToString() : "0";
    }

    /// <summary>Return x + y. Both are strings of decimal digits.</summary>
    public static string Add(string x, string y, Tracer t)
    {
        int width = Math.Max(x.Length, y.Length) + 1; // one more place for a final carry
        TracedGrid digits = DigitTable(["carry", "x", "y", "x + y"], ["", x, y], width, t);
        int carry = 0;
        for (int k = 0; k < width - 1; k++) // place k, from the units up; its column is width - 1 - k
        {
            int column = width - 1 - k;
            int total = carry;
            if (k < x.Length)
            {
                total += digits.Get(AddendX, column);
            }
            if (k < y.Length)
            {
                total += digits.Get(AddendY, column);
            }
            digits.Set(Sum, column, total % 10);
            carry = total / 10; // at most 9 + 9 + 1 = 19, so the carry is 0 or 1
            if (carry > 0)
            {
                digits.Set(Carry, column - 1, carry); // written above the next place, as on paper
            }
        }
        if (carry > 0)
        {
            digits.Set(Sum, 0, carry);
        }
        return ReadRow(digits, Sum);
    }

    /// <summary>Return x × y by long multiplication: each digit of y times all of x, added into the product at its place.</summary>
    public static string Multiply(string x, string y, Tracer t)
    {
        int m = x.Length, n = y.Length;
        int width = m + n; // a product of an m-digit and an n-digit number has at most m + n digits
        TracedGrid digits = DigitTable(["x", "y", "x × y"], [x, y], width, t);
        for (int j = 0; j < n; j++) // digit j of y, from the units up
        {
            digits.Mark(FactorY, width - 1 - j, "active");
            int multiplier = digits.Get(FactorY, width - 1 - j);
            int carry = 0;
            for (int i = 0; i < m; i++) // digit i of x times digit j of y belongs at place i + j
            {
                int column = width - 1 - (i + j);
                int digit = digits.Get(FactorX, width - 1 - i);
                int current = digits.Get(Product, column);
                int total = current + digit * multiplier + carry; // at most 9 + 81 + 9 = 99
                digits.Set(Product, column, total % 10);
                carry = total / 10;
                t.Set("carry", carry);
            }
            digits.Set(Product, width - 1 - (j + m), carry); // place j + m has not been written yet: no addition needed
            digits.Mark(FactorY, width - 1 - j, "idle");
        }
        t.Set("carry", null);
        return ReadRow(digits, Product);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string x = input.GetProperty("x").GetString()!;
        string y = input.GetProperty("y").GetString()!;
        if (input.GetProperty("operation").GetString() == "add")
        {
            string result = Add(x, y, t);
            t.Note($"{x} + {y} = {result}");
        }
        else
        {
            string result = Multiply(x, y, t);
            t.Note($"{x} × {y} = {result}");
        }
    }
}
