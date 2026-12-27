/***************************************************************************
 *   This library is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU Lesser General Public License version   *
 *   2.1 as published by the Free Software Foundation.                     *
 *                                                                         *
 *   This library is distributed in the hope that it will be useful, but   *
 *   WITHOUT ANY WARRANTY; without even the implied warranty of            *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU     *
 *   Lesser General Public License for more details.                       *
 *                                                                         *
 *   You should have received a copy of the GNU Lesser General Public      *
 *   License along with this library; if not, write to the Free Software   *
 *   Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA         *
 *   02110-1301  USA                                                       *
 *                                                                         *
 *   Alternatively, this file is available under the Mozilla Public        *
 *   License Version 1.1.  You may obtain a copy of the License at         *
 *   http://www.mozilla.org/MPL/                                           *
 ***************************************************************************/

// Internal ID3v2 parsing limits; not part of the public API.
#ifndef TAGLIB_ID3V2FRAMEUTILS_H
#define TAGLIB_ID3V2FRAMEUTILS_H

#include <algorithm>
#include <cstdint>

#ifndef DO_NOT_DOCUMENT  // tell Doxygen not to document this header

namespace TagLib::ID3v2 {

  // Share limits across a tag and all nested frames. Independent parses on
  // the same thread start with a fresh budget, including after exceptions.
  class FrameParseScope
  {
  public:
    explicit FrameParseScope(unsigned int inputSize)
    {
      if(depth++ == 0) {
        framesRemaining = 50000;
        bytesRemaining = static_cast<unsigned int>(std::min<uint64_t>(
          64U * 1024U * 1024U,
          std::max<uint64_t>(64U * 1024U, static_cast<uint64_t>(inputSize) * 64)));
      }
    }

    ~FrameParseScope() { --depth; }

    FrameParseScope(const FrameParseScope &) = delete;
    FrameParseScope &operator=(const FrameParseScope &) = delete;

    static bool consumeFrame()
    {
      if(framesRemaining == 0)
        return false;
      --framesRemaining;
      return true;
    }

    static bool consumeDecompressedBytes(unsigned int size)
    {
      // Standalone frame constructors still enforce the per-frame limits.
      if(depth == 0)
        return true;
      if(size > bytesRemaining)
        return false;
      bytesRemaining -= size;
      return true;
    }

  private:
    inline static thread_local unsigned int depth = 0;
    inline static thread_local unsigned int framesRemaining = 0;
    inline static thread_local unsigned int bytesRemaining = 0;
  };
}

#endif

#endif
