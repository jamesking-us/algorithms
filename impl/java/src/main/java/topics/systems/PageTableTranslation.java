// Address translation with a two-level page table and a TLB. A virtual address splits into a
// directory index, a table index and an offset. The TLB, a small cache of recent translations, is
// checked first; on a miss the hardware walks the tables: the directory entry gives the frame that
// holds a page table, and that table's entry gives the frame that holds the page. An empty entry is a
// page fault: the operating system takes a free frame, fills the entry and the access is retried.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class PageTableTranslation {
    private static final int PAGE = 0; // columns of the TLB
    private static final int FRAME = 1;
    private static final int LAST_USE = 2;

    private final int tableBits;
    private final int offsetBits;
    private final Tracer t;
    private final TracedText virtualAddress;
    private final TracedGrid tlb;
    private final TracedGrid directory;
    private final TracedGrid tables;
    private final TracedGrid memory;
    private final TracedText physicalAddress;
    // What the tables hold, -1 for an empty entry or slot.
    private final int[] tlbPage;
    private final int[] tlbLast;
    private final int[] dirEntry;
    private final int[][] tableEntry;
    private final boolean[] used;
    private int hits;
    private int misses;
    private int faults;

    /** {@code value} written in binary with exactly {@code width} digits. */
    private static String bits(int value, int width) {
        StringBuilder text = new StringBuilder();
        for (int k = 0; k < width; k++) {
            text.append(((value >> (width - 1 - k)) & 1) == 1 ? '1' : '0');
        }
        return text.toString();
    }

    /** The number of bits needed to number {@code count} things. */
    private static int widthOf(int count) {
        int width = 0;
        while ((1 << width) < count) {
            width++;
        }
        return width;
    }

    private static List<String> numbered(int count, String prefix) {
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            labels.add(prefix + k);
        }
        return labels;
    }

    public PageTableTranslation(int dirBits, int tableBits, int offsetBits, int frames, int tlbSize, Tracer t) {
        this.tableBits = tableBits;
        this.offsetBits = offsetBits;
        int frameBits = widthOf(frames);
        this.t = t;
        int vaWidth = dirBits + tableBits + offsetBits;
        virtualAddress = t.text("virtual address", "0".repeat(vaWidth));
        virtualAddress.range("directory", 0, dirBits - 1);
        virtualAddress.range("table", dirBits, dirBits + tableBits - 1);
        virtualAddress.range("offset", dirBits + tableBits, vaWidth - 1);
        tlb = t.table("TLB", numbered(tlbSize, ""), List.of("page", "frame", "last use"));
        directory = t.table("directory", numbered(1 << dirBits, ""), List.of("table in frame"));
        tables = t.table("page tables", numbered(1 << dirBits, "dir "), numbered(1 << tableBits, ""));
        memory = t.table("frames", List.of("holds"), numbered(frames, ""));
        physicalAddress = t.text("physical address", "0".repeat(frameBits + offsetBits));
        physicalAddress.range("frame", 0, frameBits - 1);
        physicalAddress.range("offset", frameBits, frameBits + offsetBits - 1);
        tlbPage = new int[tlbSize];
        Arrays.fill(tlbPage, -1);
        tlbLast = new int[tlbSize];
        dirEntry = new int[1 << dirBits];
        Arrays.fill(dirEntry, -1);
        tableEntry = new int[1 << dirBits][1 << tableBits];
        for (int[] row : tableEntry) {
            Arrays.fill(row, -1);
        }
        used = new boolean[frames];
        used[0] = true; // frame 0 holds the directory
        memory.setText(0, 0, "dir");
    }

    /** The lowest free frame, now holding {@code holds}, or -1 if memory is full. */
    private int freeFrame(String holds) {
        for (int f = 0; f < used.length; f++) {
            if (!used[f]) {
                used[f] = true;
                memory.setText(0, f, holds);
                return f;
            }
        }
        return -1;
    }

    private void fault(String what) {
        faults++;
        t.set("page faults", faults);
        t.note(what);
    }

    /** The physical address of a virtual address, or -1 if memory has run out. */
    public int translate(int address, int now) {
        int offsetMask = (1 << offsetBits) - 1;
        int page = address >> offsetBits;
        int d = page >> tableBits;
        int e = page & ((1 << tableBits) - 1);
        t.set("virtual page", page);
        virtualAddress.splice(0, virtualAddress.size(), bits(address, virtualAddress.size()));

        int frame = -1;
        for (int r = 0; r < tlbPage.length; r++) { // the TLB compares every entry at once; here, one by one
            if (tlbPage[r] >= 0 && tlb.get(r, PAGE) == page) {
                frame = tlb.get(r, FRAME);
                tlbLast[r] = now;
                tlb.set(r, LAST_USE, now);
                hits++;
                t.set("TLB hits", hits);
                break;
            }
        }
        if (frame < 0) {
            misses++;
            t.set("TLB misses", misses);
            frame = walk(page, d, e);
            if (frame < 0) {
                t.note("No frame is free: the access fails");
                return -1;
            }
            remember(page, frame, now);
        }

        int physical = (frame << offsetBits) | (address & offsetMask);
        physicalAddress.splice(0, physicalAddress.size(), bits(physical, physicalAddress.size()));
        return physical;
    }

    /** Walk the two levels for a page, filling empty entries. Return its frame, or -1. */
    private int walk(int page, int d, int e) {
        if (dirEntry[d] < 0) {
            directory.get(d, 0);
            fault("Page fault: directory entry " + d + " is empty, so a frame is found for its page table");
            int tableFrame = freeFrame("T" + d);
            if (tableFrame < 0) {
                return -1;
            }
            dirEntry[d] = tableFrame;
            directory.set(d, 0, tableFrame);
        } else {
            directory.get(d, 0);
        }
        if (tableEntry[d][e] < 0) {
            tables.get(d, e);
            fault("Page fault: page " + page + " is not in memory, so a frame is found for it");
            int frame = freeFrame("p" + page);
            if (frame < 0) {
                return -1;
            }
            tableEntry[d][e] = frame;
            tables.set(d, e, frame);
            return frame;
        }
        return tables.get(d, e);
    }

    /** Put a translation in the TLB: in an empty entry, or over the least recently used one. */
    private void remember(int page, int frame, int now) {
        int slot = 0;
        for (int r = 0; r < tlbPage.length; r++) {
            if (tlbPage[r] < 0) {
                slot = r;
                break;
            }
            if (tlbLast[r] < tlbLast[slot]) {
                slot = r;
            }
        }
        tlbPage[slot] = page;
        tlbLast[slot] = now;
        tlb.set(slot, PAGE, page);
        tlb.set(slot, FRAME, frame);
        tlb.set(slot, LAST_USE, now);
    }

    public static void run(Json input, Tracer t) {
        PageTableTranslation mmu = new PageTableTranslation(input.get("dir_bits").asInt(), input.get("table_bits").asInt(),
                input.get("offset_bits").asInt(), input.get("frames").asInt(), input.get("tlb").asInt(), t);
        int now = 0;
        for (Json address : input.get("accesses").asList()) {
            now++;
            t.set("access", now);
            if (mmu.translate(address.asInt(), now) < 0) {
                break;
            }
        }
    }
}
