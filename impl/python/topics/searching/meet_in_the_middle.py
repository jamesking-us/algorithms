"""Meet in the middle: subset sum by listing the sums of each half and matching them up."""

from algoviz import TracedArray, Tracer


def subset_sums(values: TracedArray, lo: int, hi: int, sums: TracedArray) -> None:
    """Fill sums with the sum of every subset of values[lo .. hi - 1], in no particular order.

    Entry `mask` is the subset that holds values[lo + k] exactly when bit k of mask is set.
    """
    sums.set(0, 0)
    size = 1
    for k in range(hi - lo):
        values.pointer("item", lo + k)
        value = values.get(lo + k)
        for mask in range(size):  # every subset so far, now with the item added
            total = sums.get(mask)
            sums.set(size + mask, total + value)
        size *= 2
    values.pointer("item", -1)


def sorted_subset_sums(values: TracedArray, lo: int, hi: int, sums: TracedArray, masks: list[int]) -> None:
    """Fill sums with the sum of every subset of values[lo .. hi - 1], in increasing order.

    masks[j] becomes the subset whose sum ends up at j: bit k is set when it holds values[lo + k].
    """
    sums.set(0, 0)
    masks[0] = 0
    size = 1
    for k in range(hi - lo):
        values.pointer("item", lo + k)
        value = values.get(lo + k)
        # The old sums, and the old sums plus the item, are two sorted lists. Merge them from
        # the back, so that no old sum is overwritten before it is read.
        i = j = size - 1
        for out in range(2 * size - 1, -1, -1):
            if j < 0:
                break  # the old sums that are left are already in place
            with_item = sums.get(j) + value
            if i >= 0:
                without = sums.get(i)
                if without > with_item:
                    sums.set(out, without)
                    masks[out] = masks[i]
                    i -= 1
                    continue
            sums.set(out, with_item)
            masks[out] = masks[j] | (1 << k)
            j -= 1
        size *= 2
    values.pointer("item", -1)


def find(sums: TracedArray, need: int) -> int:
    """Binary search the sorted sums for need; return its index or -1."""
    lo, hi = 0, sums.size() - 1
    while lo <= hi:
        mid = lo + (hi - lo) // 2
        sums.pointer("mid", mid)
        value = sums.get(mid)
        if value == need:
            return mid
        if value < need:
            lo = mid + 1
        else:
            hi = mid - 1
    sums.pointer("mid", -1)
    return -1


def chosen(lo: int, mask: int) -> list[int]:
    """The indices that a subset mask of the half starting at lo picks."""
    picked = []
    k = 0
    while mask > 0:
        if mask % 2 == 1:
            picked.append(lo + k)
        mask //= 2
        k += 1
    return picked


def subset_sum(values: TracedArray, t: Tracer, target: int) -> bool:
    """Is there a subset of values that adds up to target?"""
    t.set("target", target)
    n = values.size()
    half = n // 2
    values.range("left half", 0, half - 1)
    values.range("right half", half, n - 1)
    t.set("brute force sums", 2**n)
    t.set("sums listed", 2**half + 2 ** (n - half))

    left = t.array("left sums", [0] * 2**half)
    subset_sums(values, 0, half, left)
    right = t.array("right sums", [0] * 2 ** (n - half))
    right_subsets = [0] * right.size()
    sorted_subset_sums(values, half, n, right, right_subsets)

    # For each left sum, the right half must supply exactly what is missing.
    for i in range(left.size()):
        left.pointer("i", i)
        need = target - left.get(i)
        t.set("need", need)
        j = find(right, need)
        if j >= 0:
            left.mark(i, "path")
            right.mark(j, "path")
            picked = chosen(0, i) + chosen(half, right_subsets[j])
            for index in picked:
                values.mark(index, "path")
            t.set("subset", " + ".join(str(values.peek(index)) for index in picked) if picked else "empty")
            return True
        left.mark(i, "rejected")
    left.pointer("i", -1)
    t.note("No left sum has its partner on the right: no subset adds up to the target")
    return False


def run(input: dict, t: Tracer) -> None:
    subset_sum(t.array("values", input["values"]), t, input["target"])
