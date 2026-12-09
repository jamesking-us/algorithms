"""Extendible hashing: a directory of 2^g pointers to pages. A full page splits in two, and
only when the page was the sole target of its pointers does the directory double."""

from algoviz import Tracer

MAX_DEPTH = 4  # the directory never grows past 2^4 = 16 slots
PAGE_NAMES = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"


def binary(value: int, width: int) -> str:
    """The value in base 2, padded with zeros to at least `width` digits."""
    digits = ""
    while value > 0 or len(digits) < width:
        digits = str(value % 2) + digits
        value //= 2
    return digits if digits != "" else "0"


class ExtendibleHashTable:
    """A set of non-negative integers kept in pages of `capacity` keys each.

    The directory has 2^depth slots. Slot s points to the page holding every key whose last
    `depth` bits are s. A page with local depth d is shared by the 2^(depth - d) slots that
    agree with it in their last d bits. The hash of a key is the key itself, so the bits that
    choose a slot are plain to see.
    """

    def __init__(self, t: Tracer, capacity: int, pages: int) -> None:
        self.t = t
        self.capacity = capacity
        self.depth = 1  # the global depth: the directory has 2^depth slots
        self.local = [1, 1] + [0] * (pages - 2)  # the local depth of every page
        self.used = 2  # pages A and B to start with; the rest are free
        self.directory = t.buckets("directory", 2)
        self.pages = t.buckets("pages", pages, [PAGE_NAMES[p] for p in range(pages)])
        for slot in range(2):
            self.directory.put(slot, slot, 1, label=PAGE_NAMES[slot])
        t.set("global depth", self.depth)

    def slot_of(self, key: int) -> int:
        """The directory slot of a key: its last `depth` bits."""
        return key % (1 << self.depth)

    def _locate(self, key: int) -> int:
        """Follow the key's directory slot to its page."""
        slot = self.slot_of(key)
        bits = "bit" if self.depth == 1 else "bits"
        self.t.set("hash", f"{key} = {binary(key, self.depth)}, last {self.depth} {bits} {binary(slot, self.depth)} -> slot {slot}")
        self.directory.probe(slot)
        page = self.directory.peek_key(slot, 0)
        self.pages.probe(page)
        return page

    def _find_in(self, page: int, key: int) -> bool:
        """Compare the key with every key in the page."""
        for i in range(self.pages.size(page)):
            if self.pages.key(page, i) == key:
                return True
        return False

    def contains(self, key: int) -> bool:
        return self._find_in(self._locate(key), key)

    def add(self, key: int) -> bool:
        """Add a key. Returns False if it was already there or there was no room to split."""
        while True:
            page = self._locate(key)
            if self._find_in(page, key):
                return False
            if self.pages.size(page) < self.capacity:
                self.pages.put(page, key)
                return True
            if not self._split(page):
                return False

    def _double(self) -> None:
        """Twice as many slots: slot s + 2^depth points where slot s does."""
        old = 1 << self.depth
        targets = [self.directory.peek_key(slot, 0) for slot in range(old)]
        self.depth += 1
        self.t.note(f"The page's local depth equals the global depth: double the directory to {2 * old} slots")
        self.directory.resize(2 * old)
        for slot in range(2 * old):
            page = targets[slot % old]
            self.directory.put(slot, page, self.local[page], label=PAGE_NAMES[page])
        self.t.set("global depth", self.depth)

    def _split(self, page: int) -> bool:
        """Split a full page in two by one more bit of its keys. Returns False if there is no room."""
        if self.local[page] == self.depth:
            if self.depth == MAX_DEPTH:
                self.t.note(f"Page {PAGE_NAMES[page]} is full and the directory may not grow past {1 << MAX_DEPTH} slots")
                return False
            self._double()
        else:
            self.t.note(
                f"Page {PAGE_NAMES[page]} has local depth {self.local[page]}, less than the global depth "
                f"{self.depth}: it splits without the directory growing"
            )
        if self.used == self.pages.count():
            self.t.note(f"Page {PAGE_NAMES[page]} is full and there is no free page to split it into")
            return False
        fresh = self.used
        self.used += 1
        bit = self.local[page]  # the bit that now tells the two pages apart
        self.local[page] = bit + 1
        self.local[fresh] = bit + 1
        self.t.note(
            f"Split page {PAGE_NAMES[page]}: keys with bit {bit} set move to page {PAGE_NAMES[fresh]}, "
            f"and both have local depth {bit + 1}"
        )
        i = 0
        while i < self.pages.size(page):
            moving = self.pages.key(page, i)
            if (moving >> bit) % 2 == 1:
                self.pages.remove(page, i)
                self.pages.put(fresh, moving)
            else:
                i += 1
        # Of the slots that pointed to the old page, those with the new bit set now point to the new one.
        for slot in range(1 << self.depth):
            if self.directory.peek_key(slot, 0) == page:
                if (slot >> bit) % 2 == 1:
                    self.directory.remove(slot, 0)
                    self.directory.put(slot, fresh, bit + 1, label=PAGE_NAMES[fresh])
                else:
                    self.directory.set_value(slot, 0, bit + 1)
        return True

    def to_list(self) -> list[int]:
        """Every key, page by page, untraced."""
        return [self.pages.peek_key(page, i) for page in range(self.used) for i in range(self.pages.size(page))]


def run(input: dict, t: Tracer) -> None:
    table = ExtendibleHashTable(t, input["capacity"], input["pages"])
    for name, key in input["operations"]:
        if name == "add":
            table.add(key)
        elif name == "contains":
            table.contains(key)
