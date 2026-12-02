// SPDX-License-Identifier: GPL-3.0-only
// Frame property names, shared by both hosts.
#pragma once

#include <string>

namespace bd {

// Plane letter: y/u/v/a, or r/g/b/a for RGB.
inline char planeLetter(int plane, bool rgb) { return (rgb ? "rgba" : "yuva")[plane]; }

inline std::string propName(const char* stem, int plane, bool rgb, char dir = 0) {
  std::string s = std::string(stem) + '_' + planeLetter(plane, rgb);
  if (dir) s += std::string("_") + dir;
  return s;
}

}  // namespace bd
