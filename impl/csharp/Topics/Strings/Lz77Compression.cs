// LZ77 compression: replace a stretch of text that occurred a little earlier with a reference back to it.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class Lz77Compression
{
    /// <summary>How far back a match may start; real compressors look back tens of thousands of characters.</summary>
    public const int Window = 8;

    /// <summary>
    /// A token says: copy Length characters starting Offset back from the end of what has
    /// been written so far, then write the character Literal.
    /// </summary>
    public readonly record struct Token(int Offset, int Length, char Literal)
    {
        /// <summary>The token as it is shown in the output.</summary>
        public string Written() => $"({Offset},{Length},{Literal})";
    }

    /// <summary>Turn the text into tokens, each a copy of something in the window followed by one new character.</summary>
    public static List<Token> Compress(TracedText source, TracedText output)
    {
        int n = source.Length;
        var tokens = new List<Token>();
        int position = 0; // everything before this is encoded
        while (position < n)
        {
            if (position > 0) source.Range("window", Math.Max(0, position - Window), position - 1);
            // Find the longest stretch starting in the window that repeats what starts at position.
            // It may run on past position, into the very text it is being compared with.
            int limit = n - 1 - position; // the last character is kept back to end the token
            int bestOffset = 0;
            int bestLength = 0;
            for (int offset = 1; offset <= Math.Min(Window, position); offset++) // nearest first, so that it wins a tie
            {
                int length = 0;
                while (length < limit && source.Equal(position - offset + length, source, position + length)) length++;
                if (length > bestLength)
                {
                    bestOffset = offset;
                    bestLength = length;
                }
            }
            if (bestLength > 0)
            {
                source.Range("match", position - bestOffset, position - bestOffset + bestLength - 1);
            }
            char literal = source.Get(position + bestLength);
            var token = new Token(bestOffset, bestLength, literal);
            tokens.Add(token);
            output.Append(token.Written());
            for (int i = position; i <= position + bestLength; i++) source.Mark(i, "done");
            if (bestLength > 0) source.Range("match", 0, -1);
            position += bestLength + 1;
        }
        if (n > 1) source.Range("window", 0, -1);
        return tokens;
    }

    /// <summary>Rebuild the text from the tokens.</summary>
    public static string Decompress(List<Token> tokens, TracedText output, TracedText decoded)
    {
        int at = 0; // where the current token starts in the output
        foreach (Token token in tokens)
        {
            int width = token.Written().Length;
            output.Range("token", at, at + width - 1);
            at += width;
            for (int k = 0; k < token.Length; k++)
            {
                // One character at a time: when length > offset this reads characters written a moment ago.
                char ch = decoded.Get(decoded.Length - token.Offset);
                decoded.Append(ch.ToString());
            }
            decoded.Append(token.Literal.ToString());
        }
        return decoded.ToString();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText source = t.Text("input", input.GetProperty("text").GetString()!);
        TracedText output = t.Text("output", "");
        List<Token> tokens = Compress(source, output);
        TracedText decoded = t.Text("decoded", "");
        Decompress(tokens, output, decoded);
    }
}
