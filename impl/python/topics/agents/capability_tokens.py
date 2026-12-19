"""Capability tokens with caveats, in the style of macaroons. A token is an identifier, a list of
caveats and one signature. The service signs the identifier with a root key only it knows, and each
caveat added after that is signed with the previous signature as the key. Anyone holding a token can
add a caveat (attenuate it), since that needs only the current signature, but cannot remove one: that
would need the signature from before it, which the token no longer carries. To check a request the
service recomputes the chain from its root key, compares the result with the token's signature, and
then requires every caveat to hold.

The signature here is a stand-in for HMAC built from the 32-bit FNV-1a hash, which is not a secure
message authentication code: the chaining is the real mechanism, the hash is not."""

from algoviz import TracedGrid, Tracer

CHAIN, SERVICE, CHECK = 0, 1, 2  # the columns of the token table


def fnv1a(text: str) -> int:
    h = 2166136261
    for ch in text:
        h ^= ord(ch)
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def mac(key: int, message: str) -> int:
    """The stand-in for HMAC(key, message)."""
    return fnv1a(f"{key:08x}:{message}")


def short(signature: int) -> str:
    """A signature folded to four hex digits for display."""
    return f"{(signature >> 16) ^ (signature & 0xFFFF):04x}"


def holds(caveat: str, op: str, path: str, time: int) -> bool:
    """Does the request satisfy the caveat? A caveat the service does not understand fails."""
    kind, _, value = caveat.partition(" ")
    if kind == "path":
        return path.startswith(value)
    if kind == "op":
        return op == value
    if kind == "expires":
        return time < int(value)
    return False


class Token:
    def __init__(self, table: TracedGrid, root_key: int, identifier: str, t: Tracer) -> None:
        """The service mints a token: the identifier, signed with the root key. Row 0 of the table is
        the identifier and row k + 1 caveat k."""
        self.table = table
        self.identifier = identifier
        self.caveats: list[str] = []
        self.signature = mac(root_key, identifier)
        row = table.add_row(f"id {identifier}")
        table.set_text(row, CHAIN, short(self.signature))
        t.note(f"The service signs the identifier {identifier} with its root key")

    def attenuate(self, caveat: str) -> None:
        """Add a caveat, signed with the current signature as the key. No root key is needed."""
        self.signature = mac(self.signature, caveat)
        self.caveats.append(caveat)
        row = self.table.add_row(caveat)
        self.table.set_text(row, CHAIN, short(self.signature))


def verify(token: Token, root_key: int, dropped: int, op: str, path: str, time: int, t: Tracer) -> bool:
    """The service recomputes the chain over the caveats presented (all but `dropped`, -1 for none)
    and compares it with the signature, then checks each caveat against the request."""
    table = token.table
    expected = mac(root_key, token.identifier)
    table.set_text(0, SERVICE, short(expected))
    last = 0
    for k, caveat in enumerate(token.caveats):
        if k == dropped:
            table.clear(k + 1, SERVICE)
            table.set_text(k + 1, CHECK, "removed")
            table.mark(k + 1, CHECK, "rejected")
            continue
        expected = mac(expected, caveat)
        table.set_text(k + 1, SERVICE, short(expected))
        last = k + 1
    if expected != token.signature:
        table.mark(last, SERVICE, "rejected")
        for k in range(len(token.caveats)):
            if k != dropped:  # no caveat is looked at
                table.clear(k + 1, CHECK)
                table.mark(k + 1, CHECK, "idle")
        t.note(f"The service's chain ends in {short(expected)} but the token carries {short(token.signature)}: "
               "the caveats have been altered, so the request is denied")
        return False
    table.mark(last, SERVICE, "done")
    failed = []
    for k, caveat in enumerate(token.caveats):
        if holds(caveat, op, path, time):
            table.set_text(k + 1, CHECK, "holds")
            table.mark(k + 1, CHECK, "done")
        else:
            table.set_text(k + 1, CHECK, "fails")
            table.mark(k + 1, CHECK, "rejected")
            failed.append(f"'{caveat}'")
    if not failed:
        t.note("The signature matches and every caveat holds: allowed")
    else:
        t.note(f"The signature matches, but {' and '.join(failed)} {'fails' if len(failed) == 1 else 'fail'}: denied")
    return not failed


def capability(root_key: int, identifier: str, caveats: list[str], added_by: list[str], requests: list[dict],
               t: Tracer) -> list[bool]:
    """Mint a token, attenuate it with the caveats in order, and check each request. A request may
    present the token with one caveat removed ("drop", its index). Return whether each was allowed."""
    table = t.table("token", [], ["chain", "service", "check"])
    token = Token(table, root_key, identifier, t)
    holder = "service"
    for k, caveat in enumerate(caveats):
        if added_by[k] != holder:
            holder = added_by[k]
            t.note(f"The token passes to the {holder}, which can add caveats with the signature alone")
        token.attenuate(caveat)
    t.set("signature", short(token.signature))
    results = []
    for request in requests:
        t.set("request", f'{request["op"]} {request["path"]} at {request["time"]}')
        dropped = request.get("drop", -1)
        if dropped >= 0:
            t.note(f"The holder deletes the caveat '{caveats[dropped]}' and presents the rest with the same "
                   "signature")
        results.append(verify(token, root_key, dropped, request["op"], request["path"], request["time"], t))
    return results


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Holds")
    t.legend("rejected", "Fails")
    caveats = [c["caveat"] for c in input["caveats"]]
    added_by = [c["by"] for c in input["caveats"]]
    capability(input["root_key"], input["id"], caveats, added_by, input["requests"], t)
