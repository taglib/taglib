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

#include "ebmlmksegment.h"

#include <algorithm>

#include "ebmlutils.h"
#include "matroskafile.h"
#include "matroskatag.h"
#include "matroskaattachments.h"
#include "matroskachapters.h"
#include "matroskacues.h"
#include "matroskaseekhead.h"
#include "matroskasegment.h"

using namespace TagLib;

namespace {

template <EBML::Element::Id Id, typename ElementType>
std::unique_ptr<ElementType> readElementAt(File &file,
                                           offset_t offset,
                                           offset_t maxOffset,
                                           unsigned int &elementCount)
{
  if(offset < 0 || offset >= maxOffset) {
    return nullptr;
  }

  file.seek(offset);
  auto element = EBML::Element::factory(file, maxOffset);
  if(!element || element->getId() != Id) {
    return nullptr;
  }

  auto typed = EBML::element_cast<Id>(std::move(element));
  if(!typed || !typed->read(file, elementCount)) {
    return nullptr;
  }
  return typed;
}

} // namespace

EBML::MkSegment::MkSegment(int sizeLength, offset_t dataSize, offset_t offset):
  MasterElement(Id::MkSegment, sizeLength, dataSize, offset)
{
}

EBML::MkSegment::MkSegment(Id, int sizeLength, offset_t dataSize, offset_t offset):
  MasterElement(Id::MkSegment, sizeLength, dataSize, offset)
{
}

EBML::MkSegment::~MkSegment() = default;

offset_t EBML::MkSegment::segmentDataOffset() const
{
  return offset + idSize(id) + sizeLength;
}

bool EBML::MkSegment::read(File &file)
{
  return readLimited(file, dataSize);
}

bool EBML::MkSegment::readLimited(File &file, offset_t scanLimit)
{
  const offset_t filePos = file.tell();
  const offset_t maxOffset = filePos + dataSize;
  const offset_t maxScanOffset = filePos + std::min(scanLimit, dataSize);
  // When scanLimit is less than dataSize, the caller has requested a
  // fast/limited scan (e.g. AudioProperties::Fast).  In that case and if the
  // file has been opened in read-only mode, we skip parsing the Cues element,
  // which can be tens of MB on large files, causing severe slowdowns over
  // network filesystems, and do not have to be updated in read-only mode.
  const bool skipCues = file.readOnly() && scanLimit < dataSize;
  MasterElement *pendingPaddingTarget = nullptr;
  offset_t accumulatedPadding = 0;
  unsigned int elementCount = 0;
  std::unique_ptr<Element> element;
  while((element = findNextElement(file, maxOffset, maxScanOffset))) {
    if(const Id id = element->getId(); id == Id::MkSeekHead) {
      seekHead = element_cast<Id::MkSeekHead>(std::move(element));
      if(!seekHead->read(file, elementCount))
        return false;
      // We have a seek head, let's use it for faster access to the other elements
      if(const auto elementAfterSeekHead = findNextElement(file, maxOffset, maxScanOffset);
         elementAfterSeekHead && elementAfterSeekHead->getId() == Id::VoidElement)
        seekHead->setPadding(elementAfterSeekHead->getSize());
      const offset_t segDataOffset = segmentDataOffset();
      const auto matroskaSeekHead = parseSeekHead();
      const auto accumulateVoidPadding = [&](MasterElement *target) {
        offset_t accPadding = 0;
        while(const auto next = findNextElement(file, maxOffset)) {
          if(next->getId() != Id::VoidElement)
            break;
          accPadding += next->getSize();
          next->skipData(file);
        }
        if(accPadding > 0)
          target->setPadding(accPadding);
      };

      // Build a work list of seek entries.  Some muxers (e.g. MakeMKV,
      // mkvmerge) write a small primary SeekHead at the start of the segment
      // that only references a secondary SeekHead at the end of the file,
      // which in turn lists Info / Tracks / Tags / Chapters / Attachments.
      // Follow such MkSeekHead -> MkSeekHead chains so the real entries are
      // not silently dropped.
      List<std::pair<unsigned int, offset_t>> entries =
        matroskaSeekHead ? matroskaSeekHead->entryList() : List<std::pair<unsigned int, offset_t>>();
      // Guard against pathological / circular chains.
      int chainedSeekHeadsFollowed = 0;
      constexpr int MAX_CHAINED_SEEKHEADS = 8;

      for(unsigned int i = 0; i < entries.size(); ++i) {
        const auto &[idValue, relativeOffset] = entries[i];
        const offset_t absoluteOffset = segDataOffset + relativeOffset;
        switch(static_cast<Id>(idValue)) {
        case Id::MkSeekHead: {
          if(chainedSeekHeadsFollowed++ >= MAX_CHAINED_SEEKHEADS)
            break;
          auto chained = readElementAt<Id::MkSeekHead, MkSeekHead>(
            file, absoluteOffset, maxOffset, elementCount);
          if(!chained)
            break;
          if(absoluteOffset == seekHead->getOffset() ||
             std::any_of(chainedSeekHeads.cbegin(), chainedSeekHeads.cend(),
               [absoluteOffset](const auto &other) {
                 return other->getOffset() == absoluteOffset;
               }))
            break;
          if(const auto parsed = chained->parse(segDataOffset)) {
            for(const auto &entry : parsed->entryList())
              entries.append(entry);
          }
          chainedSeekHeads.push_back(std::move(chained));
          break;
        }
        case Id::MkCues:
          if(!skipCues) {
            if(!((cues = readElementAt<Id::MkCues, MkCues>(
              file, absoluteOffset, maxOffset, elementCount))))
              return false;
          }
          break;
        case Id::MkInfo:
          if(!((info = readElementAt<Id::MkInfo, MkInfo>(
            file, absoluteOffset, maxOffset, elementCount))))
            return false;
          break;
        case Id::MkTracks:
          if(!((tracks = readElementAt<Id::MkTracks, MkTracks>(
            file, absoluteOffset, maxOffset, elementCount))))
            return false;
          break;
        case Id::MkTags:
          if(!((tags = readElementAt<Id::MkTags, MkTags>(
            file, absoluteOffset, maxOffset, elementCount))))
            return false;
          accumulateVoidPadding(tags.get());
          break;
        case Id::MkAttachments:
          if(!((attachments = readElementAt<Id::MkAttachments, MkAttachments>(
            file, absoluteOffset, maxOffset, elementCount))))
            return false;
          accumulateVoidPadding(attachments.get());
          break;
        case Id::MkChapters:
          if(!((chapters = readElementAt<Id::MkChapters, MkChapters>(
            file, absoluteOffset, maxOffset, elementCount))))
            return false;
          accumulateVoidPadding(chapters.get());
          break;
        default:
          break;
        }
      }
      return true;
    }
    else if(id == Id::VoidElement) {
      if(pendingPaddingTarget) {
        accumulatedPadding += element->getSize();
        pendingPaddingTarget->setPadding(accumulatedPadding);
      }
      element->skipData(file);
    }
    else if(id == Id::MkCues) {
      pendingPaddingTarget = nullptr;
      accumulatedPadding = 0;
      if(!skipCues) {
        cues = element_cast<Id::MkCues>(std::move(element));
        if(!cues->read(file, elementCount))
          return false;
      }
      else {
        element->skipData(file);
      }
    }
    else if(id == Id::MkInfo) {
      pendingPaddingTarget = nullptr;
      accumulatedPadding = 0;
      info = element_cast<Id::MkInfo>(std::move(element));
      if(!info->read(file, elementCount))
        return false;
    }
    else if(id == Id::MkTracks) {
      pendingPaddingTarget = nullptr;
      accumulatedPadding = 0;
      tracks = element_cast<Id::MkTracks>(std::move(element));
      if(!tracks->read(file, elementCount))
        return false;
    }
    else if(id == Id::MkTags) {
      pendingPaddingTarget = nullptr;
      accumulatedPadding = 0;
      tags = element_cast<Id::MkTags>(std::move(element));
      // Only the last tags element is kept, so do not count the elements of the
      // others. There can be many of them, because an earlier version added
      // one each time a file with clusters of unknown size was saved.
      unsigned int tagsElementCount = 0;
      if(!tags->read(file, tagsElementCount))
        return false;
      pendingPaddingTarget = tags.get();
    }
    else if(id == Id::MkAttachments) {
      pendingPaddingTarget = nullptr;
      accumulatedPadding = 0;
      attachments = element_cast<Id::MkAttachments>(std::move(element));
      if(!attachments->read(file, elementCount))
        return false;
      pendingPaddingTarget = attachments.get();
    }
    else if(id == Id::MkChapters) {
      pendingPaddingTarget = nullptr;
      accumulatedPadding = 0;
      chapters = element_cast<Id::MkChapters>(std::move(element));
      if(!chapters->read(file, elementCount))
        return false;
      pendingPaddingTarget = chapters.get();
    }
    else {
      pendingPaddingTarget = nullptr;
      accumulatedPadding = 0;
      element->skipData(file);
    }
  }
  return true;
}

std::unique_ptr<Matroska::Tag> EBML::MkSegment::parseTag() const
{
  return tags ? tags->parse() : nullptr;
}

std::unique_ptr<Matroska::Attachments> EBML::MkSegment::parseAttachments() const
{
  return attachments ? attachments->parse() : nullptr;
}

std::unique_ptr<Matroska::Chapters> EBML::MkSegment::parseChapters() const
{
  return chapters ? chapters->parse() : nullptr;
}

std::unique_ptr<Matroska::SeekHead> EBML::MkSegment::parseSeekHead() const
{
  return seekHead ? seekHead->parse(segmentDataOffset()) : nullptr;
}

std::list<std::unique_ptr<Matroska::SeekHead>> EBML::MkSegment::parseChainedSeekHeads() const
{
  std::list<std::unique_ptr<Matroska::SeekHead>> parsed;
  for(const auto &chained : chainedSeekHeads)
    parsed.push_back(chained->parse(segmentDataOffset()));
  return parsed;
}

std::unique_ptr<Matroska::Cues> EBML::MkSegment::parseCues() const
{
  return cues ? cues->parse(segmentDataOffset()) : nullptr;
}

std::unique_ptr<Matroska::Segment> EBML::MkSegment::parseSegment() const
{
  return std::make_unique<Matroska::Segment>(sizeLength, dataSize, offset + idSize(id));
}

void EBML::MkSegment::parseInfo(Matroska::Properties *properties) const
{
  if(info) {
    info->parse(properties);
  }
}

void EBML::MkSegment::parseTracks(Matroska::Properties *properties) const
{
  if(tracks) {
    tracks->parse(properties);
  }
}

String EBML::MkSegment::parseSegmentTitle() const
{
  return info ? info->parseTitle() : String();
}
