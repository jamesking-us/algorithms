// Arithmetic coding: narrow an interval once per symbol, in proportion to its probability; the bits name a point inside it.
//
// This is the integer coder of Witten, Neal and Cleary with 8-bit code values. Whenever the
// interval lies in one half of the code values, the leading bit of every number in it is
// known: that bit is sent and the interval is doubled, so it never gets too narrow to split.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class ArithmeticCoding
{
    public const int Bits = 8;
    public const int Whole = 1 << Bits; // code values run from 0 to 255
    public const int Half = Whole / 2;
    public const int Quarter = Whole / 4;
    private const int From = 0, To = 1; // the rows of the model: each symbol owns the counts from..to-1 of the total
    private const double LineY = 3.0, SplitY = 2.0, LabelsY = 1.3; // heights in the picture of the number line

    /// <summary>A table of where each symbol's share of the counts starts and ends.</summary>
    public static TracedGrid BuildModel(string symbols, IReadOnlyList<int> counts, Tracer t)
    {
        TracedGrid model = t.Table("model", ["from", "to"], symbols.Select(ch => ch.ToString()).ToList());
        int below = 0;
        for (int column = 0; column < symbols.Length; column++)
        {
            model.Set(From, column, below);
            below += counts[column];
            model.Set(To, column, below);
        }
        return model;
    }

    /// <summary>The interval of code values Low..High that every number still possible lies in, drawn on a number line.</summary>
    public sealed class Interval
    {
        public readonly string Symbols;
        public readonly TracedGrid Model;
        public readonly int Total;
        public readonly TracedPlane Line;
        private readonly Tracer _t;
        public int Low;
        public int High;

        public Interval(string symbols, TracedGrid model, Tracer t)
        {
            Symbols = symbols;
            Model = model;
            Total = model.Value(To, symbols.Length - 1);
            _t = t;
            Line = t.Plane("number line",
                JsonSerializer.SerializeToElement(new { x_min = 0, x_max = Whole, y_min = 0, y_max = 4, x_label = "code value" }));
            foreach ((string name, int x) in new[] { ("quarter", Quarter), ("half", Half), ("three quarters", Half + Quarter) })
            {
                Line.Path(name, [(x, 0.0), (x, 4.0)], state: "rejected");
                Line.Add(x, 0.4, x.ToString());
            }
            Reset();
        }

        /// <summary>Start again from the whole range of code values.</summary>
        public void Reset()
        {
            Low = 0;
            High = Whole - 1;
            Show();
        }

        /// <summary>Draw the interval as a bar from Low to High + 1, and show its ends.</summary>
        public void Show()
        {
            Line.Path("interval",
                [(Low, LineY - 0.2), (High + 1, LineY - 0.2),
                 (High + 1, LineY + 0.2), (Low, LineY + 0.2)],
                closed: true, state: "active");
            _t.Set("interval", $"{Low}..{High}");
        }

        /// <summary>Where the given number of counts ends within the interval, rounded down.</summary>
        public int Boundary(int count) => Low + (High - Low + 1) * count / Total;

        /// <summary>Keep the part of the interval that belongs to the symbol in the given column of the model.</summary>
        public void Narrow(int column)
        {
            // Show how the interval divides among the symbols, each in proportion to its count.
            var comb = new List<(double X, double Y)> { (Low, SplitY + 0.4) };
            var labels = new List<int>();
            for (int k = 0; k < Symbols.Length; k++)
            {
                int left = Boundary(Model.Value(From, k));
                int right = Boundary(Model.Value(To, k));
                comb.AddRange([(left, SplitY), (right, SplitY), (right, SplitY + 0.4), (right, SplitY)]);
                labels.Add(Line.Add((left + right) / 2.0, LabelsY, Symbols[k].ToString()));
            }
            Line.Path("split", comb);
            Line.Mark(labels[column], "path");
            int start = Model.Get(From, column);
            int end = Model.Get(To, column);
            int high = Boundary(end) - 1;
            Low = Boundary(start);
            High = high;
            Show();
            Line.Path("split", []);
            Line.RemoveAll(labels);
        }
    }

    /// <summary>Narrow the interval for each symbol of the message; send a bit each time it falls in one half.</summary>
    public static string Encode(TracedText message, Interval interval, TracedText bits, Tracer t)
    {
        int pending = 0; // bits whose value is not known yet: each will be the opposite of the next bit sent

        void Send(int bit)
        {
            bits.Append(bit.ToString() + new string((char)('0' + 1 - bit), pending));
            if (pending > 0)
            {
                pending = 0;
                t.Set("pending", pending);
            }
        }

        for (int i = 0; i < message.Length; i++)
        {
            char ch = message.Get(i);
            interval.Narrow(interval.Symbols.IndexOf(ch));
            message.Mark(i, "done");
            while (true)
            {
                if (interval.High < Half)
                {
                    Send(0); // every number in the interval starts with 0
                }
                else if (interval.Low >= Half)
                {
                    Send(1); // every number in the interval starts with 1
                    interval.Low -= Half;
                    interval.High -= Half;
                }
                else if (interval.Low >= Quarter && interval.High < Half + Quarter)
                {
                    // Astride the middle, and narrow: the first bit is not known yet, but the
                    // second will be its opposite. Zoom in on the middle half and remember that.
                    pending++;
                    t.Set("pending", pending);
                    interval.Low -= Quarter;
                    interval.High -= Quarter;
                }
                else
                {
                    break;
                }
                interval.Low = 2 * interval.Low;
                interval.High = 2 * interval.High + 1;
                interval.Show();
            }
        }
        // Two more bits pick a quarter that lies inside the interval, whatever bits come after them.
        pending++;
        Send(interval.Low < Quarter ? 0 : 1);
        return bits.ToString();
    }

    /// <summary>Follow the encoder's intervals, choosing at each step the symbol whose part contains the received value.</summary>
    public static string Decode(TracedText bits, Interval interval, TracedText decoded, Tracer t)
    {
        int position = 0; // the next bit to read; past the end, the bits are taken to be 0

        int NextBit()
        {
            int bit = 0;
            if (position < bits.Length) bit = bits.Get(position) - '0';
            position++;
            return bit;
        }

        int value = 0;
        for (int k = 0; k < Bits; k++) value = 2 * value + NextBit();
        int point = interval.Line.Add(value, LineY, "value", "diamond");
        char end = interval.Symbols[^1];
        while (true)
        {
            // Which share of the counts does the value fall in? The same rounding as the encoder's.
            int scaled = ((value - interval.Low + 1) * interval.Total - 1) / (interval.High - interval.Low + 1);
            t.Set("scaled", scaled);
            int column = 0;
            while (interval.Model.Get(To, column) <= scaled) column++;
            interval.Narrow(column);
            decoded.Append(interval.Symbols[column].ToString());
            if (interval.Symbols[column] == end) break;
            while (true)
            {
                if (interval.High < Half)
                {
                    // the lower half: nothing to take away before doubling
                }
                else if (interval.Low >= Half)
                {
                    interval.Low -= Half;
                    interval.High -= Half;
                    value -= Half;
                }
                else if (interval.Low >= Quarter && interval.High < Half + Quarter)
                {
                    interval.Low -= Quarter;
                    interval.High -= Quarter;
                    value -= Quarter;
                }
                else
                {
                    break;
                }
                interval.Low = 2 * interval.Low;
                interval.High = 2 * interval.High + 1;
                value = 2 * value + NextBit();
                interval.Show();
                interval.Line.Move(point, value, LineY);
            }
        }
        t.Set("scaled", null);
        t.Note($"{end} marks the end of the message: the decoder stops");
        return decoded.ToString();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string symbols = input.GetProperty("symbols").GetString()!; // the last one marks the end of the message
        t.Legend("done", "Encoded");
        t.Legend("path", "Chosen symbol");
        var counts = input.GetProperty("counts").EnumerateArray().Select(c => c.GetInt32()).ToList();
        TracedGrid model = BuildModel(symbols, counts, t);
        TracedText message = t.Text("message", input.GetProperty("message").GetString()!);
        TracedText bits = t.Text("bits", "");
        var interval = new Interval(symbols, model, t);
        Encode(message, interval, bits, t);
        t.Note($"{message.Length} symbols became {bits.Length} bits");
        interval.Reset();
        TracedText decoded = t.Text("decoded", "");
        Decode(bits, interval, decoded, t);
    }
}
