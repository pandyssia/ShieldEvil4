// gx_hash.h and dsp_mix.h as the devices compile them (32-bit ARM with NEON, run under qemu in CI), against
// plain loops.
#include <cstdio>
#include <random>
#include <set>
#include <vector>

#include "dsp_mix.h"
#include "gx_hash.h"
#include "ring_copy.h"
#include "skin_loop.h"

#include <cmath>
#include <cstring>

namespace {

int failed;
void check(bool ok, const char* what, int run)
{
    if (!ok && failed++ < 10) {
        std::printf("differs: %s, run %d\n", what, run);
    }
}

int16_t oldScale(int16_t s, uint16_t v)
{
    const int32_t x = (int32_t) s * (int32_t) v >> 15;
    return (int16_t) (x < -32768 ? -32768 : x > 32767 ? 32767 : x);
}

// The skinning vertex as patch 0021 had it.
void oldSkin(void* dst, const void* src, unsigned i, const float* m, float ld, float st, int bytes)
{
    float v[3], r[3];
    for (int k = 0; k < 3; k++) {
        v[k] = (float) (bytes ? ((const int8_t*) src)[i * 4 + k] : ((const int16_t*) src)[i * 4 + k]) * ld;
    }
    for (int k = 0; k < 3; k++) {
        r[k] = fmaf(m[6 + k], v[2], fmaf(m[3 + k], v[1], fmaf(m[k], v[0], m[9 + k])));
    }
    for (int k = 0; k < 3; k++) {
        if (bytes) {
            ((int8_t*) dst)[i * 3 + k] = (int8_t) re4_quantize(r[k] * st, -128.0f, 127.0f);
        } else {
            ((int16_t*) dst)[i * 3 + k] = (int16_t) re4_quantize(r[k] * st, -32768.0f, 32767.0f);
        }
    }
}

float value(std::mt19937& random)
{
    static const float edges[] = {0.0f,    -0.0f,  1.0f,     -1.0f,    1e-45f,    -1e-39f, 1e-37f,
                                  1e30f,   -1e38f, INFINITY, -INFINITY, NAN,      32767.0f, -32768.5f};
    const unsigned pick = random() % 8;
    if (pick == 0) {
        return edges[random() % 14];
    }
    if (pick == 1) {  // any bit pattern
        const uint32_t bits = random();
        float f;
        memcpy(&f, &bits, 4);
        return f;
    }
    return ((int) (random() % 2000001) - 1000000) / (pick < 5 ? 1000000.0f : 1000.0f);
}

void skin(std::mt19937& random)
{
#ifndef RE4_SKIN_NEON
    check(false, "built without the NEON skinning", 0);
#endif
    for (int run = 0; run < 400000; run++) {
        const int bytes = run % 2;
        float m[12];
        for (float& f : m) {
            f = value(random);
        }
        int16_t in[8];
        for (int16_t& x : in) {
            x = (int16_t) random();
        }
        const float ld = ldexpf(1.0f, -(int) (random() % 16)), st = ldexpf(1.0f, (int) (random() % 16));
        int16_t a[8], b[8];
        memset(a, 0x55, sizeof a);
        memset(b, 0x55, sizeof b);
        re4_skin_vertex(a, in, 1, m, ld, st, bytes);
        oldSkin(b, in, 1, m, ld, st, bytes);
        check(memcmp(a, b, sizeof a) == 0, bytes ? "skinned bytes" : "skinned shorts", run);
    }
}

}  // namespace

// the vertex ring's copy: every way writes the source's bytes and nothing beside them
static void ringCopy(std::mt19937& random)
{
    std::vector<uint8_t> from(3000000), to(3000200);
    for (uint8_t& b : from) {
        b = (uint8_t) random();
    }
    re4gx::RingCopier copier;
    for (int i = 0; i < 200; i++) {
        const size_t n = i < 100 ? random() % 300 : random() % 2900000;
        const size_t a = random() % 64, b = random() % 64 + 16;
        std::fill(to.begin(), to.end(), 0xA5);
        copier.Run(to.data() + b, from.data() + a, n, (unsigned) i & 3);
        check(std::memcmp(to.data() + b, from.data() + a, n) == 0, "ring copy", i);
        check(to[b - 1] == 0xA5 && to[b + n] == 0xA5, "ring copy beside", i);
    }
}

int main()
{
#ifndef __ARM_NEON
    std::printf("built without NEON\n");
    return 1;
#endif
    std::mt19937 random(4);
    // every corner value as often as random ones
    const int16_t edges[] = {-32768, -32767, -1, 0, 1, 32767};
    const uint16_t volumes[] = {0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF};
    for (int run = 0; run < 200000; run++) {
        int16_t in[32], a[32], b[32];
        int32_t busA[32], busB[32];
        for (int i = 0; i < 32; i++) {
            in[i] = random() % 2 ? edges[random() % 6] : (int16_t) random();
            a[i] = b[i] = in[i];
            busA[i] = busB[i] = (int32_t) (random() % 2000000) - 1000000;
        }
        const uint16_t volume = run % 2 ? volumes[random() % 6] : (uint16_t) random();
        const uint16_t delta = run % 3 == 0 ? 0 : (uint16_t) random();

        uint16_t v = volume;
        for (int i = 0; i < 32; i++) {
            b[i] = oldScale(b[i], v);
            v = (uint16_t) (v + delta);
        }
        check(dspmix::envelope(a, 32, volume, delta) == v, "envelope volume", run);
        for (int i = 0; i < 32; i++) {
            check(a[i] == b[i], "envelope sample", run);
        }

        uint16_t vb = volume, va = volume;
        int16_t last = 0;
        for (int i = 0; i < 32; i++) {
            last = oldScale(in[i], vb);
            busB[i] += last;
            vb = (uint16_t) (vb + delta);
        }
        check(dspmix::mix(busA, in, 32, va, delta) == last && va == vb, "mix state", run);
        for (int i = 0; i < 32; i++) {
            check(busA[i] == busB[i], "mix bus", run);
        }
    }

    // the hash: the same at any address, different for any flipped bit and any length
    std::set<uint64_t> seen;
    size_t hashes = 0;
    for (size_t n = 0; n <= 200; n++) {
        std::vector<uint8_t> data(n + 3), moved(n + 3);
        for (size_t i = 0; i < n; i++) {
            data[i] = (uint8_t) random();
            moved[i + 3] = data[i];
        }
        const uint64_t h = re4gx::contentHash(data.data(), n, 7);
        check(h == re4gx::contentHash(moved.data() + 3, n, 7), "unaligned hash", (int) n);
        seen.insert(h);
        hashes++;
        for (size_t bit = 0; bit < n * 8; bit++) {
            data[bit / 8] ^= (uint8_t) (1 << bit % 8);
            seen.insert(re4gx::contentHash(data.data(), n, 7));
            data[bit / 8] ^= (uint8_t) (1 << bit % 8);
            hashes++;
        }
    }
    check(seen.size() == hashes, "hash collision", (int) (hashes - seen.size()));
    skin(random);
    ringCopy(random);
    std::printf("neon test: %zu hashes, %d differ\n", hashes, failed);
    return failed ? 1 : 0;
}
