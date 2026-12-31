import java.io.*;
import java.nio.file.*;
import java.util.*;

// Source-truth oracle for Minecraft Java 26.4.1 Mth + RNG.
// Reads no MC jar at runtime; reimplements formulas from decompiled source for verification.
// For sin/cos table we match Mth static init exactly.
public class MathRngOracle {
    private static final float[] SIN = new float[65536];
    static {
        for (int i = 0; i < 65536; i++) {
            SIN[i] = (float)Math.sin((double)i * Math.PI * 2.0 / 65536.0);
        }
        SIN[0] = 0.0f;
        SIN[16384] = 1.0f;
        SIN[32768] = 0.0f;
        SIN[49152] = -1.0f;
    }

    // --- Mth source-truth ---
    static float mthSin(double i) {
        return i >= 0.0
            ? SIN[(int)((long)(i * 10430.378350470453 + 0.5) & 65535L)]
            : -SIN[(int)((long)(-i * 10430.378350470453 + 0.5) & 65535L)];
    }
    static float mthCos(double i) {
        return i >= 0.0
            ? SIN[(int)((long)(i * 10430.378350470453 + 16384.0 + 0.5) & 65535L)]
            : SIN[(int)((long)(-i * 10430.378350470453 + 16384.0 + 0.5) & 65535L)];
    }
    static int mthFloor(double v) { return (int)Math.floor(v); }
    static int mthFloor(float v) { return (int)Math.floor((double)v); }
    static long mthLfloor(double v) { return (long)Math.floor(v); }
    static float mthClamp(float v, float min, float max) { return Math.min(Math.max(v, min), max); }
    static double mthClamp(double v, double min, double max) { return Math.min(Math.max(v, min), max); }
    static int mthClamp(int v, int min, int max) { return Math.min(Math.max(v, min), max); }
    static long mthClamp(long v, long min, long max) { return Math.min(Math.max(v, min), max); }
    static float mthLerp(float alpha, float p0, float p1) { return p0 + alpha * (p1 - p0); }
    static double mthLerp(double alpha, double p0, double p1) { return p0 + alpha * (p1 - p0); }
    static double mthClampedLerp(double factor, double min, double max) {
        if (factor < 0.0) return min;
        if (factor > 1.0) return max;
        return mthLerp(factor, min, max);
    }
    static float mthClampedLerp(float factor, float min, float max) {
        if (factor < 0.0f) return min;
        if (factor > 1.0f) return max;
        return mthLerp(factor, min, max);
    }
    static float mthSqrt(float x) { return (float)Math.sqrt((double)x); }
    static double mthFastInvSqrt(double x) {
        double xhalf = 0.5 * x;
        long i = Double.doubleToRawLongBits(x);
        i = 6910469410427058090L - (i >> 1);
        x = Double.longBitsToDouble(i);
        return x * (1.5 - xhalf * x * x);
    }
    static int mthGetSeed(int x, int y, int z) {
        // returns int-like but Java returns long>>16; we'll emit as long
        long seed = (long)(x * 3129871) ^ (long)z * 116129781L ^ (long)y;
        seed = seed * seed * 42317861L + seed * 11L;
        return (int)(seed >> 16); // not used
    }
    static long mthGetSeedLong(int x, int y, int z) {
        long seed = (long)(x * 3129871) ^ (long)z * 116129781L ^ (long)y;
        seed = seed * seed * 42317861L + seed * 11L;
        return seed >> 16;
    }

    // --- LegacyRandomSource (BitRandomSource) source-truth ---
    static final class Legacy {
        long seed;
        // MarsagliaPolarGaussian state
        double nextNextGaussian;
        boolean haveNextNextGaussian;
        Legacy(long seed) { setSeed(seed); }
        void setSeed(long seed) { this.seed = (seed ^ 25214903917L) & 281474976710655L; this.haveNextNextGaussian = false; }
        int next(int bits) {
            long l = this.seed;
            long m = l * 25214903917L + 11L & 281474976710655L;
            this.seed = m;
            return (int)(m >> 48 - bits);
        }
        int nextInt() { return next(32); }
        int nextIntBound(int bound) {
            if (bound <= 0) throw new IllegalArgumentException("Bound must be positive");
            if ((bound & bound - 1) == 0) {
                return (int)((long)bound * (long)next(31) >> 31);
            } else {
                int sample; int modulo;
                do { sample = next(31); modulo = sample % bound; }
                while (sample - modulo + (bound - 1) < 0);
                return modulo;
            }
        }
        long nextLong() {
            int upper = next(32);
            int lower = next(32);
            long shifted = (long)upper << 32;
            return shifted + (long)lower;
        }
        boolean nextBoolean() { return next(1) != 0; }
        float nextFloat() { return (float)next(24) * 5.9604645E-8F; }
        double nextDouble() {
            int upper = next(26);
            int lower = next(27);
            long combined = ((long)upper << 27) + (long)lower;
            return (double)combined * 1.110223E-16F;
        }
        double nextGaussian() {
            if (this.haveNextNextGaussian) {
                this.haveNextNextGaussian = false;
                return this.nextNextGaussian;
            } else {
                double x; double y; double radiusSquared;
                do {
                    x = 2.0 * nextDouble() - 1.0;
                    y = 2.0 * nextDouble() - 1.0;
                    radiusSquared = mthSquare(x) + mthSquare(y);
                } while (radiusSquared >= 1.0 || radiusSquared == 0.0);
                double multiplier = Math.sqrt(-2.0 * Math.log(radiusSquared) / radiusSquared);
                this.nextNextGaussian = y * multiplier;
                this.haveNextNextGaussian = true;
                return x * multiplier;
            }
        }
    }

    // --- Xoroshiro128PlusPlus source-truth ---
    static final class Xoro128 {
        long seedLo; long seedHi;
        Xoro128(long lo, long hi) {
            this.seedLo = lo; this.seedHi = hi;
            if ((this.seedLo | this.seedHi) == 0L) {
                this.seedLo = -7046029254386353131L;
                this.seedHi = 7640891576956012809L;
            }
        }
        long nextLong() {
            long s0 = this.seedLo;
            long s1 = this.seedHi;
            long result = Long.rotateLeft(s0 + s1, 17) + s0;
            s1 ^= s0;
            this.seedLo = Long.rotateLeft(s0, 49) ^ s1 ^ (s1 << 21);
            this.seedHi = Long.rotateLeft(s1, 28);
            return result;
        }
    }

    // --- XoroshiroRandomSource source-truth ---
    static final class XoroRandom {
        Xoro128 rng;
        double nextNextGaussian;
        boolean haveNextNextGaussian;
        XoroRandom(long seedLo, long seedHi) { this.rng = new Xoro128(seedLo, seedHi); }
        XoroRandom(long seed) { this(upgradeSeedTo128bit(seed)); }
        XoroRandom(long[] seed128) { this(seed128[0], seed128[1]); }
        void setSeed(long seed) { long[] s = upgradeSeedTo128bit(seed); this.rng = new Xoro128(s[0], s[1]); this.haveNextNextGaussian = false; }
        long nextLong() { return rng.nextLong(); }
        int next() { return (int)nextLong(); }
        int nextBits(int bits) { return (int)(nextLong() >>> (64 - bits)); }
        int nextInt() { return (int)nextLong(); }
        int nextIntBound(int bound) {
            if (bound <= 0) throw new IllegalArgumentException("Bound must be positive");
            long l = Integer.toUnsignedLong(nextInt());
            long m = l * (long)bound;
            long lower = m & 0xFFFFFFFFL;
            if (lower < (long)bound) {
                int boundMinus = Integer.remainderUnsigned(~bound + 1, bound);
                while (lower < (long)boundMinus) {
                    l = Integer.toUnsignedLong(nextInt());
                    m = l * (long)bound;
                    lower = m & 0xFFFFFFFFL;
                }
            }
            return (int)(m >> 32);
        }

        boolean nextBoolean() { return (nextLong() & 1L) != 0L; }
        float nextFloat() { return (float)nextBits(24) * 5.9604645E-8F; }
        double nextDouble() { return (double)nextBits(53) * 1.110223E-16F; }
        double nextGaussian() {
            if (this.haveNextNextGaussian) {
                this.haveNextNextGaussian = false;
                return this.nextNextGaussian;
            } else {
                double x; double y; double radiusSquared;
                do {
                    x = 2.0 * nextDouble() - 1.0;
                    y = 2.0 * nextDouble() - 1.0;
                    radiusSquared = mthSquare(x) + mthSquare(y);
                } while (radiusSquared >= 1.0 || radiusSquared == 0.0);
                double multiplier = Math.sqrt(-2.0 * Math.log(radiusSquared) / radiusSquared);
                this.nextNextGaussian = y * multiplier;
                this.haveNextNextGaussian = true;
                return x * multiplier;
            }
        }
    }

    static double mthSquare(double x) { return x * x; }

    // RandomSupport
    static final long GOLDEN_RATIO_64 = -7046029254386353131L;
    static final long SILVER_RATIO_64 = 7640891576956012809L;
    static long mixStafford13(long z) {
        z = (z ^ (z >>> 30)) * -4658895280553007687L;
        z = (z ^ (z >>> 27)) * -7723592293110705685L;
        return z ^ (z >>> 31);
    }
    static long[] upgradeSeedTo128bitUnmixed(long legacySeed) {
        long lowBits = legacySeed ^ SILVER_RATIO_64;
        long highBits = lowBits + GOLDEN_RATIO_64;
        return new long[]{lowBits, highBits};
    }
    static long[] upgradeSeedTo128bit(long legacySeed) {
        long[] u = upgradeSeedTo128bitUnmixed(legacySeed);
        return new long[]{mixStafford13(u[0]), mixStafford13(u[1])};
    }

    // --- output helpers ---
    static String f32(float v) { return Integer.toHexString(Float.floatToRawIntBits(v)); }
    static String f64(double v) { return Long.toHexString(Double.doubleToRawLongBits(v)); }
    static void emit(PrintStream out, String s) { out.println(s); }

    static void genJMath(PrintStream out) {
        Random rnd = new Random(0xA11CE5EEDL);
        // sin/cos 10000 random
        for (int i = 0; i < 10000; i++) {
            double a = (rnd.nextDouble() * 20000.0) - 10000.0;
            emit(out, "sin\t" + f64(a) + "\t" + f32(mthSin(a)));
            emit(out, "cos\t" + f64(a) + "\t" + f32(mthCos(a)));
        }
        // edge cases
        double[] edges = {0.0, -0.0, Math.PI, -Math.PI, Math.PI/2, -Math.PI/2, 1.0, -1.0, 0.0001, -0.0001,
            100000.0, -100000.0, 10430.378350470453, -10430.378350470453, Double.MAX_VALUE/2, -Double.MAX_VALUE/2};
        for (double a : edges) { emit(out, "sin\t" + f64(a) + "\t" + f32(mthSin(a))); emit(out, "cos\t" + f64(a) + "\t" + f32(mthCos(a))); }

        // floor/lfloor
        for (int i = 0; i < 3000; i++) {
            double d = (rnd.nextDouble() * 200000.0) - 100000.0;
            float fv = (float)d;
            emit(out, "floor_f64\t" + f64(d) + "\t" + mthFloor(d));
            emit(out, "floor_f32\t" + f32(fv) + "\t" + mthFloor(fv));
            emit(out, "lfloor\t" + f64(d) + "\t" + mthLfloor(d));
        }
        double[] floorEdges = {0.0,-0.0,0.1,-0.1,0.999999,-0.999999,1.0,-1.0,1.5,-1.5,-2.3,2.3,2147483647.0,-2147483648.0};
        for (double d : floorEdges) { emit(out, "floor_f64\t" + f64(d) + "\t" + mthFloor(d)); emit(out, "lfloor\t" + f64(d) + "\t" + mthLfloor(d)); }

        // clamp
        for (int i = 0; i < 1000; i++) {
            double v = rnd.nextDouble()*200-100; double lo = -50; double hi = 50;
            emit(out, "clamp_f64\t" + f64(v) + "\t" + f64(lo) + "\t" + f64(hi) + "\t" + f64(mthClamp(v, lo, hi)));
            int iv = rnd.nextInt(200)-100;
            emit(out, "clamp_i32\t" + iv + "\t-50\t50\t" + mthClamp(iv, -50, 50));
        }

        // lerp/clamped_lerp
        for (int i = 0; i < 2000; i++) {
            double a = rnd.nextDouble()*4-1.5; double p0 = rnd.nextDouble()*1000-500; double p1 = rnd.nextDouble()*1000-500;
            emit(out, "lerp_f64\t" + f64(a) + "\t" + f64(p0) + "\t" + f64(p1) + "\t" + f64(mthLerp(a,p0,p1)));
            emit(out, "clamped_lerp_f64\t" + f64(a) + "\t" + f64(p0) + "\t" + f64(p1) + "\t" + f64(mthClampedLerp(a,p0,p1)));
            float af=(float)a,p0f=(float)p0,p1f=(float)p1;
            emit(out, "lerp_f32\t" + f32(af) + "\t" + f32(p0f) + "\t" + f32(p1f) + "\t" + f32(mthLerp(af,p0f,p1f)));
            emit(out, "clamped_lerp_f32\t" + f32(af) + "\t" + f32(p0f) + "\t" + f32(p1f) + "\t" + f32(mthClampedLerp(af,p0f,p1f)));
        }

        // sqrt / fastInvSqrt
        for (int i = 0; i < 2000; i++) {
            double v = rnd.nextDouble()*100000.0 + 0.000001;
            emit(out, "sqrt_f32\t" + f32((float)v) + "\t" + f32(mthSqrt((float)v)));
            emit(out, "fast_inv_sqrt\t" + f64(v) + "\t" + f64(mthFastInvSqrt(v)));
        }
        double[] sqrtEdges = {0.0, 1.0, 2.0, 4.0, 100.0, 0.25, 0.0001, 1e20};
        for (double v : sqrtEdges) { emit(out, "fast_inv_sqrt\t" + f64(v) + "\t" + f64(mthFastInvSqrt(v))); emit(out, "sqrt_f32\t" + f32((float)v) + "\t" + f32(mthSqrt((float)v))); }

        // getSeed
        for (int i = 0; i < 1000; i++) {
            int x = rnd.nextInt(2000000)-1000000;
            int y = rnd.nextInt(512)-256;
            int z = rnd.nextInt(2000000)-1000000;
            emit(out, "get_seed\t" + x + "\t" + y + "\t" + z + "\t" + mthGetSeedLong(x,y,z));
        }
        emit(out, "get_seed\t0\t0\t0\t" + mthGetSeedLong(0,0,0));
    }

    static void genRng(PrintStream out) {
        // LegacyRandomSource
        long[] legacySeeds = {0L, 1L, -1L, 123456789L, Long.MIN_VALUE, Long.MAX_VALUE, 42L};
        for (long seed : legacySeeds) {
            Legacy r = new Legacy(seed);
            for (int i = 0; i < 200; i++) emit(out, "legacy_nextInt\t" + seed + "\t" + i + "\t" + r.nextInt());
        }
        for (long seed : legacySeeds) {
            Legacy r = new Legacy(seed);
            for (int i = 0; i < 200; i++) emit(out, "legacy_nextLong\t" + seed + "\t" + i + "\t" + r.nextLong());
        }
        for (long seed : legacySeeds) {
            Legacy r = new Legacy(seed);
            for (int i = 0; i < 200; i++) emit(out, "legacy_nextFloat\t" + seed + "\t" + i + "\t" + f32(r.nextFloat()));
        }
        for (long seed : legacySeeds) {
            Legacy r = new Legacy(seed);
            for (int i = 0; i < 200; i++) emit(out, "legacy_nextDouble\t" + seed + "\t" + i + "\t" + f64(r.nextDouble()));
        }
        for (long seed : legacySeeds) {
            Legacy r = new Legacy(seed);
            for (int i = 0; i < 200; i++) emit(out, "legacy_nextGaussian\t" + seed + "\t" + i + "\t" + f64(r.nextGaussian()));
        }
        // bounded int
        int[] bounds = {1,2,3,7,16,100,1000,2147483647};
        for (long seed : legacySeeds) {
            for (int b : bounds) {
                Legacy r = new Legacy(seed);
                for (int i=0;i<20;i++) emit(out, "legacy_nextIntBound\t" + seed + "\t" + b + "\t" + i + "\t" + r.nextIntBound(b));
            }
        }

        // Xoroshiro128PlusPlus
        long[][] xoroSeeds = {
            {0L,0L}, {1L,0L}, {0L,1L}, {-1L,-1L}, {123L,456L},
            {-7046029254386353131L, 7640891576956012809L},
            {Long.MIN_VALUE, Long.MAX_VALUE}
        };
        for (long[] s : xoroSeeds) {
            Xoro128 r = new Xoro128(s[0], s[1]);
            for (int i = 0; i < 300; i++) emit(out, "xoro128_nextLong\t" + s[0] + "\t" + s[1] + "\t" + i + "\t" + r.nextLong());
        }

        // XoroshiroRandomSource
        for (long seed : legacySeeds) {
            XoroRandom r = new XoroRandom(seed);
            for (int i = 0; i < 200; i++) emit(out, "xoro_nextLong\t" + seed + "\t" + i + "\t" + r.nextLong());
        }
        for (long seed : legacySeeds) {
            XoroRandom r = new XoroRandom(seed);
            for (int i = 0; i < 200; i++) emit(out, "xoro_nextInt\t" + seed + "\t" + i + "\t" + r.nextInt());
        }
        for (long seed : legacySeeds) {
            XoroRandom r = new XoroRandom(seed);
            for (int i = 0; i < 200; i++) emit(out, "xoro_nextFloat\t" + seed + "\t" + i + "\t" + f32(r.nextFloat()));
        }
        for (long seed : legacySeeds) {
            XoroRandom r = new XoroRandom(seed);
            for (int i = 0; i < 200; i++) emit(out, "xoro_nextDouble\t" + seed + "\t" + i + "\t" + f64(r.nextDouble()));
        }
        for (long seed : legacySeeds) {
            XoroRandom r = new XoroRandom(seed);
            for (int i = 0; i < 200; i++) emit(out, "xoro_nextGaussian\t" + seed + "\t" + i + "\t" + f64(r.nextGaussian()));
        }
        // bounded
        for (long seed : legacySeeds) {
            for (int b : bounds) {
                XoroRandom r = new XoroRandom(seed);
                for (int i=0;i<20;i++) emit(out, "xoro_nextIntBound\t" + seed + "\t" + b + "\t" + i + "\t" + r.nextIntBound(b));
            }
        }

    }

    public static void main(String[] args) throws Exception {
        String mode = args.length > 0 ? args[0] : "all";
        PrintStream out = System.out;
        if (args.length > 1) {
            out = new PrintStream(new FileOutputStream(args[1]), false, "UTF-8");
        }
        if (mode.equals("all") || mode.equals("jmath")) genJMath(out);
        if (mode.equals("all") || mode.equals("rng")) genRng(out);
        out.flush();
        if (out != System.out) out.close();
    }
}
