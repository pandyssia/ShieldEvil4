// Where a draw's vertices and indices are: in its chunk, or in the scenery the core keeps (RE4_GX_KEPT).
#ifndef GX_KEPT_H
#define GX_KEPT_H

#include "re4_gx_frame.h"

#include <cstdint>

inline const std::uint8_t *GxVertices(const Re4GxDraw &d, const Re4GxChunk &c) {
  return d.vertexOffset & RE4_GX_KEPT ? c.kept + (d.vertexOffset & ~RE4_GX_KEPT) : c.vertices + d.vertexOffset;
}
inline const std::uint16_t *GxIndices(const Re4GxDraw &d, const Re4GxChunk &c) {
  return d.indexOffset & RE4_GX_KEPT ? reinterpret_cast<const std::uint16_t *>(c.kept) + (d.indexOffset & ~RE4_GX_KEPT)
                                     : c.indices + d.indexOffset;
}
// All of them are there (a draw that says otherwise is left out).
inline bool GxDrawInside(const Re4GxDraw &d, const Re4GxChunk &c) {
  const bool kept = (d.vertexOffset & RE4_GX_KEPT) != 0;
  if (kept != ((d.indexOffset & RE4_GX_KEPT) != 0) || (kept && !c.kept))
    return false;
  const std::uint64_t vertices = (d.vertexOffset & ~RE4_GX_KEPT) + static_cast<std::uint64_t>(d.vertexCount) * d.stride;
  const std::uint64_t indices = (d.indexOffset & ~RE4_GX_KEPT) + static_cast<std::uint64_t>(d.indexCount);
  return kept ? vertices <= c.keptBytes && indices * 2 <= c.keptBytes
              : vertices <= c.vertexBytes && indices <= c.indexCount;
}

#endif
