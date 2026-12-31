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

#ifndef TAGLIB_MATROSKASEGMENT_H
#define TAGLIB_MATROSKASEGMENT_H
#ifndef DO_NOT_DOCUMENT

#include "matroskaelement.h"

namespace TagLib::Matroska {
  class Segment : public Element
  {
  public:
    Segment(offset_t sizeLength, offset_t dataSize, offset_t lengthOffset);
    ~Segment() override;
    bool render() override;
    bool sizeChanged(Element &caller, offset_t delta) override;
    void setHasUnknownSize(bool unknown);
    offset_t dataOffset() const;
    offset_t endOffset() const;

  private:
    ByteVector renderInternal() override;

    offset_t sizeLength;
    offset_t dataSize;
    bool hasUnknownSize { false };
  };
}

#endif
#endif
