// Capability tokens with caveats, in the style of macaroons. A token is an identifier, a list of
// caveats and one signature. The service signs the identifier with a root key only it knows, and each
// caveat added after that is signed with the previous signature as the key. Anyone holding a token can
// add a caveat (attenuate it), since that needs only the current signature, but cannot remove one: that
// would need the signature from before it, which the token no longer carries. To check a request the
// service recomputes the chain from its root key, compares the result with the token's signature, and
// then requires every caveat to hold.
//
// The signature here is a stand-in for HMAC built from the 32-bit FNV-1a hash, which is not a secure
// message authentication code: the chaining is the real mechanism, the hash is not.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class CapabilityTokens
{
    private const int Chain = 0, Service = 1, Check = 2; // the columns of the token table

    /// <summary>A request; Drop is the caveat the holder removes before presenting the token, or -1.</summary>
    public sealed record Request(string Op, string Path, int Time, int Drop);

    public static uint Fnv1a(string text)
    {
        uint h = 2166136261;
        foreach (char ch in text)
        {
            h ^= ch;
            h = unchecked(h * 16777619);
        }
        return h;
    }

    /// <summary>The stand-in for HMAC(key, message).</summary>
    public static uint Mac(uint key, string message) => Fnv1a($"{key:x8}:{message}");

    /// <summary>A signature folded to four hex digits for display.</summary>
    public static string Short(uint signature) => ((signature >> 16) ^ (signature & 0xFFFF)).ToString("x4");

    /// <summary>Does the request satisfy the caveat? A caveat the service does not understand fails.</summary>
    public static bool Holds(string caveat, Request request)
    {
        int space = caveat.IndexOf(' ');
        string kind = space < 0 ? caveat : caveat[..space];
        string value = space < 0 ? "" : caveat[(space + 1)..];
        return kind switch
        {
            "path" => request.Path.StartsWith(value, StringComparison.Ordinal),
            "op" => request.Op == value,
            "expires" => request.Time < int.Parse(value),
            _ => false,
        };
    }

    public sealed class Token
    {
        public TracedGrid Table { get; }
        public string Identifier { get; }
        public List<string> Caveats { get; } = [];
        public uint Signature { get; private set; }

        /// <summary>The service mints a token: the identifier, signed with the root key. Row 0 of the table
        /// is the identifier and row k + 1 caveat k.</summary>
        public Token(TracedGrid table, uint rootKey, string identifier, Tracer t)
        {
            Table = table;
            Identifier = identifier;
            Signature = Mac(rootKey, identifier);
            int row = table.AddRow($"id {identifier}");
            table.SetText(row, Chain, Short(Signature));
            t.Note($"The service signs the identifier {identifier} with its root key");
        }

        /// <summary>Add a caveat, signed with the current signature as the key. No root key is needed.</summary>
        public void Attenuate(string caveat)
        {
            Signature = Mac(Signature, caveat);
            Caveats.Add(caveat);
            int row = Table.AddRow(caveat);
            Table.SetText(row, Chain, Short(Signature));
        }
    }

    /// <summary>The service recomputes the chain over the caveats presented (all but the dropped one) and
    /// compares it with the signature, then checks each caveat against the request.</summary>
    public static bool Verify(Token token, uint rootKey, Request request, Tracer t)
    {
        TracedGrid table = token.Table;
        uint expected = Mac(rootKey, token.Identifier);
        table.SetText(0, Service, Short(expected));
        int last = 0;
        for (int k = 0; k < token.Caveats.Count; k++)
        {
            if (k == request.Drop)
            {
                table.Clear(k + 1, Service);
                table.SetText(k + 1, Check, "removed");
                table.Mark(k + 1, Check, "rejected");
                continue;
            }
            expected = Mac(expected, token.Caveats[k]);
            table.SetText(k + 1, Service, Short(expected));
            last = k + 1;
        }
        if (expected != token.Signature)
        {
            table.Mark(last, Service, "rejected");
            for (int k = 0; k < token.Caveats.Count; k++)
            {
                if (k != request.Drop) // no caveat is looked at
                {
                    table.Clear(k + 1, Check);
                    table.Mark(k + 1, Check, "idle");
                }
            }
            t.Note($"The service's chain ends in {Short(expected)} but the token carries {Short(token.Signature)}: the caveats have been altered, so the request is denied");
            return false;
        }
        table.Mark(last, Service, "done");
        var failed = new List<string>();
        for (int k = 0; k < token.Caveats.Count; k++)
        {
            string caveat = token.Caveats[k];
            if (Holds(caveat, request))
            {
                table.SetText(k + 1, Check, "holds");
                table.Mark(k + 1, Check, "done");
            }
            else
            {
                table.SetText(k + 1, Check, "fails");
                table.Mark(k + 1, Check, "rejected");
                failed.Add($"'{caveat}'");
            }
        }
        if (failed.Count == 0)
        {
            t.Note("The signature matches and every caveat holds: allowed");
        }
        else
        {
            t.Note($"The signature matches, but {string.Join(" and ", failed)} {(failed.Count == 1 ? "fails" : "fail")}: denied");
        }
        return failed.Count == 0;
    }

    /// <summary>Mint a token, attenuate it with the caveats in order, and check each request. A request may
    /// present the token with one caveat removed. Return whether each was allowed.</summary>
    public static List<bool> Capability(uint rootKey, string identifier, List<string> caveats, List<string> addedBy,
        List<Request> requests, Tracer t)
    {
        TracedGrid table = t.Table("token", [], ["chain", "service", "check"]);
        var token = new Token(table, rootKey, identifier, t);
        string holder = "service";
        for (int k = 0; k < caveats.Count; k++)
        {
            if (addedBy[k] != holder)
            {
                holder = addedBy[k];
                t.Note($"The token passes to the {holder}, which can add caveats with the signature alone");
            }
            token.Attenuate(caveats[k]);
        }
        t.Set("signature", Short(token.Signature));
        var results = new List<bool>();
        foreach (Request request in requests)
        {
            t.Set("request", $"{request.Op} {request.Path} at {request.Time}");
            if (request.Drop >= 0)
            {
                t.Note($"The holder deletes the caveat '{caveats[request.Drop]}' and presents the rest with the same signature");
            }
            results.Add(Verify(token, rootKey, request, t));
        }
        return results;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Holds");
        t.Legend("rejected", "Fails");
        var caveats = new List<string>();
        var addedBy = new List<string>();
        foreach (JsonElement c in input.GetProperty("caveats").EnumerateArray())
        {
            caveats.Add(c.GetProperty("caveat").GetString()!);
            addedBy.Add(c.GetProperty("by").GetString()!);
        }
        List<Request> requests = input.GetProperty("requests").EnumerateArray()
            .Select(r => new Request(r.GetProperty("op").GetString()!, r.GetProperty("path").GetString()!, r.GetProperty("time").GetInt32(),
                r.TryGetProperty("drop", out JsonElement d) ? d.GetInt32() : -1))
            .ToList();
        Capability((uint)input.GetProperty("root_key").GetInt32(), input.GetProperty("id").GetString()!, caveats, addedBy, requests, t);
    }
}
