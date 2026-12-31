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

#ifndef TAGLIB_EBMLUTILS_H
#define TAGLIB_EBMLUTILS_H
#ifndef DO_NOT_DOCUMENT

#include <utility>
#include "taglib.h"
#include "ebmlelement.h"

namespace TagLib {
  class File;
  class ByteVector;

  namespace EBML {
    /*!
     * Find element with \a id in \a file starting at current file offset.
     * The end of the element must be before \a maxOffset.
     * The begin of the element must not be after \a maxScanOffset
     * (\a maxOffset if not given).
     */
    std::unique_ptr<Element> findElement(
      File &file, Element::Id id, offset_t maxOffset, offset_t maxScanOffset = -1);
    /*!
     * Find element in \a file at current file offset.
     * The end of the element must be before \a maxOffset.
     * The begin of the element must not be after \a maxScanOffset
     * (\a maxOffset if not given).
     */
    std::unique_ptr<Element> findNextElement(
      File &file, offset_t maxOffset, offset_t maxScanOffset = -1);

    template <int maxSizeLength>
    unsigned int VINTSizeLength(uint8_t firstByte);

    std::pair<unsigned int, uint64_t> readVINT(File &file);

    std::pair<unsigned int, uint64_t> parseVINT(const ByteVector &buffer);

    ByteVector renderVINT(uint64_t number, int minSizeLength);

    unsigned long long randomUID();

    // A size with all value bits set is reserved for "unknown size" (see
    // https://datatracker.ietf.org/doc/rfc8794/ section 6.2), so a size length
    // of n bytes can hold sizes up to 2^(7n) - 2.
    constexpr int minSize(uint64_t data)
    {
      if(data < 0x7Fu)
        return 1;
      if(data < 0x3FFFu)
        return 2;
      if(data < 0x1FFFFFu)
        return 3;
      if(data < 0xFFFFFFFu)
        return 4;
      if(data < 0x7FFFFFFFFu)
        return 5;
      if(data < 0x3FFFFFFFFFFu)
        return 6;
      if(data < 0x1FFFFFFFFFFFFu)
        return 7;
      if(data < 0xFFFFFFFFFFFFFFu)
        return 8;
      return 0;
    }

    constexpr int idSize(Element::Id id)
    {
      const auto uintId = static_cast<unsigned int>(id);
      if(uintId <= 0xFF)
        return 1;
      if(uintId <= 0xFFFF)
        return 2;
      if(uintId <= 0xFFFFFF)
        return 3;
      return 4;
    }

    // See https://datatracker.ietf.org/doc/rfc9559/ section 4.5
    constexpr bool isTopLevelElement(Element::Id id)
    {
      return id == Element::Id::MkSeekHead ||
             id == Element::Id::MkInfo ||
             id == Element::Id::MkTracks ||
             id == Element::Id::MkCluster ||
             id == Element::Id::MkCues ||
             id == Element::Id::MkAttachments ||
             id == Element::Id::MkChapters ||
             id == Element::Id::MkTags;
    }

    // See https://datatracker.ietf.org/doc/rfc8794/ section 6.2
    constexpr bool isUnknownSize(unsigned int sizeLength, uint64_t dataSize)
    {
      if(sizeLength == 0 || sizeLength > 8) {
        return false;
      }

      const unsigned int numDataBits = sizeLength * 8 - sizeLength;
      const uint64_t mask = (1ULL << numDataBits) - 1;
      return (dataSize & mask) == mask;
    }
  }
}

#endif
#endif
