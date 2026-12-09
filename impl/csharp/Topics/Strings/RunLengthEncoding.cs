// Run-length encoding: write each run of a repeated character as its length followed by the character.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class RunLengthEncoding
{
    /// <summary>
    /// Replace every run of equal characters with its length in decimal and the character.
    /// The text must not contain digits, or the decoder could not tell a count from a character.
    /// </summary>
    public static string Encode(TracedText source, TracedText encoded)
    {
        int n = source.Length;
        int start = 0; // where the current run begins
        while (start < n)
        {
            char ch = source.Get(start);
            int length = 1;
            while (start + length < n && source.Equal(start + length, source, start)) length++;
            source.Range("run", start, start + length - 1);
            encoded.Append(length.ToString() + ch);
            for (int i = start; i < start + length; i++) source.Mark(i, "done");
            start += length;
        }
        if (n > 0) source.Range("run", 0, -1);
        return encoded.ToString();
    }

    /// <summary>Read a count, digit by digit, then the character it applies to, and write the run out again.</summary>
    public static string Decode(TracedText encoded, TracedText decoded, Tracer t)
    {
        int count = 0;
        int token = 0; // where the current count begins
        for (int k = 0; k < encoded.Length; k++)
        {
            char ch = encoded.Get(k);
            if (ch >= '0' && ch <= '9')
            {
                count = count * 10 + (ch - '0');
                t.Set("count", count);
            }
            else
            {
                encoded.Range("token", token, k);
                decoded.Append(new string(ch, count));
                count = 0;
                token = k + 1;
            }
        }
        if (encoded.Length > 0) encoded.Range("token", 0, -1);
        return decoded.ToString();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Encoded");
        TracedText source = t.Text("input", input.GetProperty("text").GetString()!);
        TracedText encoded = t.Text("encoded", "");
        Encode(source, encoded);
        TracedText decoded = t.Text("decoded", "");
        Decode(encoded, decoded, t);
        t.Set("count", null);
        t.Note($"{source.Length} characters became {encoded.Length}");
    }
}
