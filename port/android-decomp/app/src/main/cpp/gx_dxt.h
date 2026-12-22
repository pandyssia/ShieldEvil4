// RGBA8 to DXT1 (BC1), opaque textures only: the GameCube's CMPR textures stay as small on the GPU as on the disc.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace re4gx {

inline bool Opaque(const std::uint8_t *rgba, std::size_t texels) {
  for (std::size_t i = 0; i < texels; i++)
    if (rgba[i * 4 + 3] != 255)
      return false;
  return true;
}

// One block: the ends of its colours along their longest direction, each texel the nearest of the four steps.
inline void EncodeDxt1Block(const std::uint8_t px[16][3], std::uint8_t *out) {
  float mean[3] = {};
  for (int i = 0; i < 16; i++)
    for (int c = 0; c < 3; c++)
      mean[c] += px[i][c] / 16.0f;
  float cov[3][3] = {};
  for (int i = 0; i < 16; i++)
    for (int a = 0; a < 3; a++)
      for (int b = 0; b < 3; b++)
        cov[a][b] += (px[i][a] - mean[a]) * (px[i][b] - mean[b]);
  float axis[3] = {cov[0][0] + cov[0][1] + cov[0][2], cov[1][0] + cov[1][1] + cov[1][2],
                   cov[2][0] + cov[2][1] + cov[2][2]};
  if (std::fabs(axis[0]) + std::fabs(axis[1]) + std::fabs(axis[2]) < 1e-3f)
    axis[0] = 0.3f, axis[1] = 0.6f, axis[2] = 0.1f;
  for (int n = 0; n < 3; n++) {
    float next[3], big = 1e-6f;
    for (int a = 0; a < 3; a++) {
      next[a] = cov[a][0] * axis[0] + cov[a][1] * axis[1] + cov[a][2] * axis[2];
      big = std::max(big, std::fabs(next[a]));
    }
    if (big <= 1e-5f)
      break;
    for (int a = 0; a < 3; a++)
      axis[a] = next[a] / big;
  }
  int lo = 0, hi = 0;
  float least = 1e30f, most = -1e30f;
  for (int i = 0; i < 16; i++) {
    const float at = px[i][0] * axis[0] + px[i][1] * axis[1] + px[i][2] * axis[2];
    if (at < least)
      least = at, lo = i;
    if (at > most)
      most = at, hi = i;
  }
  const auto pack = [](const std::uint8_t *p) {
    return static_cast<unsigned>((p[0] * 31 + 127) / 255 << 11 | (p[1] * 63 + 127) / 255 << 5 | (p[2] * 31 + 127) / 255);
  };
  unsigned c0 = pack(px[hi]), c1 = pack(px[lo]);
  if (c0 < c1)
    std::swap(c0, c1);
  std::uint32_t bits = 0;
  if (c0 != c1) {
    int pal[4][3];
    const auto open = [](unsigned c, int *p) {
      const int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
      p[0] = r << 3 | r >> 2, p[1] = g << 2 | g >> 4, p[2] = b << 3 | b >> 2;
    };
    open(c0, pal[0]);
    open(c1, pal[1]);
    for (int c = 0; c < 3; c++) {
      pal[2][c] = (2 * pal[0][c] + pal[1][c]) / 3;
      pal[3][c] = (pal[0][c] + 2 * pal[1][c]) / 3;
    }
    for (int i = 0; i < 16; i++) {
      int best = 0, dist = 1 << 30;
      for (int k = 0; k < 4; k++) {
        int d = 0;
        for (int c = 0; c < 3; c++)
          d += (px[i][c] - pal[k][c]) * (px[i][c] - pal[k][c]);
        if (d < dist)
          dist = d, best = k;
      }
      bits |= static_cast<std::uint32_t>(best) << (2 * i);
    }
  }
  const std::uint8_t bytes[8] = {static_cast<std::uint8_t>(c0), static_cast<std::uint8_t>(c0 >> 8),
                                 static_cast<std::uint8_t>(c1), static_cast<std::uint8_t>(c1 >> 8),
                                 static_cast<std::uint8_t>(bits), static_cast<std::uint8_t>(bits >> 8),
                                 static_cast<std::uint8_t>(bits >> 16), static_cast<std::uint8_t>(bits >> 24)};
  std::copy(bytes, bytes + 8, out);
}

inline std::vector<std::uint8_t> EncodeDxt1(const std::uint8_t *rgba, unsigned w, unsigned h) {
  const unsigned bw = (w + 3) / 4, bh = (h + 3) / 4;
  std::vector<std::uint8_t> out(static_cast<std::size_t>(bw) * bh * 8);
  for (unsigned by = 0; by < bh; by++)
    for (unsigned bx = 0; bx < bw; bx++) {
      std::uint8_t px[16][3];
      for (unsigned i = 0; i < 16; i++) {
        const unsigned x = std::min(w - 1, bx * 4 + (i & 3)), y = std::min(h - 1, by * 4 + (i >> 2));
        const std::uint8_t *p = rgba + (static_cast<std::size_t>(y) * w + x) * 4;
        std::copy(p, p + 3, px[i]);
      }
      EncodeDxt1Block(px, out.data() + (static_cast<std::size_t>(by) * bw + bx) * 8);
    }
  return out;
}

}  // namespace re4gx
