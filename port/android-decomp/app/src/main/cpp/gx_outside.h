// Whether a 3D draw lies completely beside the picture (GxCore::Outside): no pixel of it could be drawn.
#ifndef GX_OUTSIDE_H
#define GX_OUTSIDE_H

#include <cstdint>
#include <cstring>

struct GxOutsideView {
  float scaleX, scaleY, centreX, centreY;  // the viewport in EFB pixels: x = centreX + scaleX * clip.x / w
  float proj[4];                           // clip.x = p0 x + p1 z, clip.y = p2 y + p3 z, w = -z
  float x0, y0, x1, y1;                    // the part of the EFB drawn into (scissor and margin)
};

// `rows`: the position matrices' rows (posTex); `matrixAt`: the byte of a vertex with its matrix, or below 0: all use
// `matrix`. The test is per side, before the division by w, so it also holds for draws that reach behind the camera:
// when every vertex is on the outer side of the same edge, every point between them is too. It stops at the first
// vertex that leaves no such side, for a visible draw mostly the first one.
inline bool GxDrawOutside(const GxOutsideView &v, const float (*rows)[4], const std::uint8_t *vertices,
                          std::uint32_t count, std::uint32_t stride, int matrixAt, unsigned matrix) {
  unsigned sides = 31;
  for (std::uint32_t i = 0; i < count; i++) {
    const std::uint8_t *at = vertices + static_cast<std::size_t>(i) * stride;
    float p[3];
    std::memcpy(p, at, 12);
    const unsigned row = matrixAt >= 0 ? at[matrixAt] & 63u : matrix & 63u;
    if (row > 61)
      return false;
    float e[3];
    for (int r = 0; r < 3; r++)
      e[r] = rows[row + r][0] * p[0] + rows[row + r][1] * p[1] + rows[row + r][2] * p[2] + rows[row + r][3];
    const float w = -e[2];
    const float x = v.centreX * w + v.scaleX * (v.proj[0] * e[0] + v.proj[1] * e[2]);
    const float y = v.centreY * w + v.scaleY * (v.proj[2] * e[1] + v.proj[3] * e[2]);
    // (a value that is not a number is on no side: such a draw is drawn)
    const unsigned out = (x < v.x0 * w ? 1u : 0u) | (x > v.x1 * w ? 2u : 0u) | (y < v.y0 * w ? 4u : 0u) |
                         (y > v.y1 * w ? 8u : 0u) | (w < 0.0f ? 16u : 0u);
    sides &= out;
    if (!sides)
      return false;
  }
  return count != 0;
}

#endif
