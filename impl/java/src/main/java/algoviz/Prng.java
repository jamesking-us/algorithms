package algoviz;

import java.util.List;

/** SplitMix64, as specified in spec/trace-v1.md. */
public final class Prng {
    private long state;

    public Prng(long seed) {
        this.state = seed;
    }

    /** The next 64 bits. Java has no unsigned long, so read the result as a bit pattern. */
    public long nextU64() {
        state += 0x9E3779B97F4A7C15L;
        long z = state;
        z = (z ^ (z >>> 30)) * 0xBF58476D1CE4E5B9L;
        z = (z ^ (z >>> 27)) * 0x94D049BB133111EBL;
        return z ^ (z >>> 31);
    }

    /** Uniform-enough integer in [0, bound). */
    public int nextInt(int bound) {
        return (int) Long.remainderUnsigned(nextU64(), bound);
    }

    /** Double in [0, 1). */
    public double nextDouble() {
        return (nextU64() >>> 11) * (1.0 / 9007199254740992.0);
    }

    /** Approximately standard normal: the sum of twelve uniform numbers, minus six. */
    public double nextGaussian() {
        double total = 0.0;
        for (int k = 0; k < 12; k++) {
            total += nextDouble();
        }
        return total - 6.0;
    }

    public <T> void shuffle(List<T> items) {
        for (int i = items.size() - 1; i > 0; i--) {
            int j = nextInt(i + 1);
            T held = items.get(i);
            items.set(i, items.get(j));
            items.set(j, held);
        }
    }
}
