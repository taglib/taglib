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

#include "matroskacues.h"
#include "ebmlelement.h"
#include "ebmlmkcues.h"
#include "ebmlmasterelement.h"
#include "ebmluintelement.h"
#include "tlist.h"
#include "tdebug.h"
#include "tfile.h"

using namespace TagLib;

Matroska::Cues::Cues(offset_t segmentDataOffset) :
  Element(static_cast<ID>(EBML::Element::Id::MkCues)),
  segmentDataOffset(segmentDataOffset)
{
  setNeedsRender(false);
}

Matroska::Cues::~Cues() = default;

ByteVector Matroska::Cues::renderInternal()
{
  const auto beforeSize = sizeRenderedOrWritten();
  EBML::MkCues cues;
  cues.setMinRenderSize(beforeSize);
  for(const auto &cuePoint : cuePoints) {
    auto cuePointElement = EBML::make_unique_element<EBML::Element::Id::MkCuePoint>();
    auto timestamp = EBML::make_unique_element<EBML::Element::Id::MkCueTime>();
    timestamp->setValue(cuePoint->getTime());
    cuePointElement->appendElement(std::move(timestamp));

    const auto &trackList = cuePoint->cueTrackList();
    for(const auto &cueTrack : trackList) {
      auto cueTrackElement = EBML::make_unique_element<EBML::Element::Id::MkCueTrackPositions>();

      // Track number
      auto trackNumber = EBML::make_unique_element<EBML::Element::Id::MkCueTrack>();
      trackNumber->setValue(cueTrack->getTrackNumber());
      cueTrackElement->appendElement(std::move(trackNumber));

      // Cluster position
      auto clusterPosition = EBML::make_unique_element<EBML::Element::Id::MkCueClusterPosition>();
      clusterPosition->setValue(cueTrack->getClusterPosition());
      cueTrackElement->appendElement(std::move(clusterPosition));

      // Relative position, optional
      if(cueTrack->getRelativePosition().has_value()) {
        auto relativePosition = EBML::make_unique_element<EBML::Element::Id::MkCueRelativePosition>();
        // operator*() used instead of value() to support restricted compilers
        relativePosition->setValue(*cueTrack->getRelativePosition());
        cueTrackElement->appendElement(std::move(relativePosition));
      }

      // Duration, optional
      if(cueTrack->getDuration().has_value()) {
        auto duration = EBML::make_unique_element<EBML::Element::Id::MkCueDuration>();
        // operator*() used instead of value() to support restricted compilers
        duration->setValue(*cueTrack->getDuration());
        cueTrackElement->appendElement(std::move(duration));
      }

      // Block number, optional
      if(cueTrack->getBlockNumber().has_value()) {
        auto blockNumber = EBML::make_unique_element<EBML::Element::Id::MkCueBlockNumber>();
        // operator*() used instead of value() to support restricted compilers
        blockNumber->setValue(*cueTrack->getBlockNumber());
        cueTrackElement->appendElement(std::move(blockNumber));
      }

      // Codec state, not in version 1
      if(cueTrack->getCodecState().has_value()) {
        auto codecState = EBML::make_unique_element<EBML::Element::Id::MkCueCodecState>();
        // operator*() used instead of value() to support restricted compilers
        codecState->setValue(*cueTrack->getCodecState());
        cueTrackElement->appendElement(std::move(codecState));
      }

      // Reference times
      if(auto referenceTimes = cueTrack->referenceTimes(); !referenceTimes.isEmpty()) {
        auto cueReference = EBML::make_unique_element<EBML::Element::Id::MkCueReference>();
        for(const auto reference : referenceTimes) {
          auto refTime = EBML::make_unique_element<EBML::Element::Id::MkCueRefTime>();
          refTime->setValue(reference);
          cueReference->appendElement(std::move(refTime));
        }
        cueTrackElement->appendElement(std::move(cueReference));
      }
      cuePointElement->appendElement(std::move(cueTrackElement));
    }
    cues.appendElement(std::move(cuePointElement));
  }
  return cues.render();
}

void Matroska::Cues::write(TagLib::File &file)
{
  if(!data().isEmpty())
    Element::write(file);
}

bool Matroska::Cues::sizeChanged(Element &caller, offset_t delta)
{
  // Adjust own offset
  if(!Element::sizeChanged(caller, delta))
    return false;

  // The positions are relative to the segment data, they do not change with
  // the length of the segment size.
  if(caller.id() == static_cast<ID>(EBML::Element::Id::MkSegment)) {
    segmentDataOffset += delta;
    return true;
  }

  const offset_t offset = caller.offset() - segmentDataOffset;
  for(const auto &cuePoint : cuePoints) {
    if(cuePoint->adjustOffset(offset, delta)) {
      setNeedsRender(true);
    }
  }
  return true;
}

bool Matroska::Cues::isValid(TagLib::File &file) const
{
  for(const auto &cuePoint : cuePoints) {
    if(!cuePoint->isValid(file, segmentDataOffset))
      return false;
  }
  return true;
}

void Matroska::Cues::addCuePoint(std::unique_ptr<CuePoint> &&cuePoint)
{
  cuePoints.push_back(std::move(cuePoint));
}

const Matroska::Cues::CuePointList &Matroska::Cues::cuePointList()
{
  return cuePoints;
}

Matroska::CuePoint::CuePoint() = default;

Matroska::CuePoint::~CuePoint() = default;

bool Matroska::CuePoint::isValid(TagLib::File &file, offset_t segmentDataOffset) const
{
  for(const auto &track : cueTracks) {
    if(!track->isValid(file, segmentDataOffset))
      return false;
  }
  return true;
}

void Matroska::CuePoint::addCueTrack(std::unique_ptr<CueTrack> &&cueTrack)
{
  cueTracks.push_back(std::move(cueTrack));
}

const Matroska::CuePoint::CueTrackList &Matroska::CuePoint::cueTrackList() const
{
  return cueTracks;
}

void Matroska::CuePoint::setTime(Time timestamp)
{
  time = timestamp;
}

Matroska::CuePoint::Time Matroska::CuePoint::getTime() const
{
  return time;
}

bool Matroska::CuePoint::adjustOffset(offset_t offset, offset_t delta)
{
  bool ret = false;
  for(const auto &cueTrack : cueTracks)
    ret |= cueTrack->adjustOffset(offset, delta);

  return ret;
}

Matroska::CueTrack::CueTrack() = default;

Matroska::CueTrack::~CueTrack() = default;

bool Matroska::CueTrack::isValid(TagLib::File &file, offset_t segmentDataOffset) const
{
  if(!trackNumber) {
    debug("Cue track number not set");
    return false;
  }
  if(!clusterPosition) {
    debug("Cue track cluster position not set");
    return false;
  }
  file.seek(segmentDataOffset + clusterPosition);
  if(EBML::Element::readId(file) != static_cast<unsigned int>(EBML::Element::Id::MkCluster)) {
    debug("No cluster found at position");
    return false;
  }
  if(codecState.has_value() && *codecState != 0) {
    // operator*() used instead of value() to support restricted compilers
    file.seek(segmentDataOffset + *codecState);
    if(EBML::Element::readId(file) != static_cast<unsigned int>(EBML::Element::Id::MkCodecState)) {
      debug("No codec state found at position");
      return false;
    }
  }
  return true;
}

void Matroska::CueTrack::setTrackNumber(unsigned long long trackNr)
{
  trackNumber = trackNr;
}

unsigned long long Matroska::CueTrack::getTrackNumber() const
{
  return trackNumber;
}

void Matroska::CueTrack::setClusterPosition(offset_t clusterPos)
{
  clusterPosition = clusterPos;
}

offset_t Matroska::CueTrack::getClusterPosition() const
{
  return clusterPosition;
}

void Matroska::CueTrack::setRelativePosition(std::optional<offset_t> relativePos)
{
  relativePosition = relativePos;
}

std::optional<offset_t> Matroska::CueTrack::getRelativePosition() const
{
  return relativePosition;
}

void Matroska::CueTrack::setCodecState(std::optional<offset_t> codecStatePos)
{
  codecState = codecStatePos;
}

std::optional<offset_t> Matroska::CueTrack::getCodecState() const
{
  return codecState;
}

void Matroska::CueTrack::setBlockNumber(std::optional<unsigned long long> blockNr)
{
  blockNumber = blockNr;
}

std::optional<unsigned long long> Matroska::CueTrack::getBlockNumber() const
{
  return blockNumber;
}

void Matroska::CueTrack::setDuration(std::optional<unsigned long long> segmentTicks)
{
  duration = segmentTicks;
}

std::optional<unsigned long long> Matroska::CueTrack::getDuration() const
{
  return duration;
}

void Matroska::CueTrack::addReferenceTime(unsigned long long refTime)
{
  refTimes.append(refTime);
}

const Matroska::CueTrack::ReferenceTimeList &Matroska::CueTrack::referenceTimes() const
{
  return refTimes;
}

bool Matroska::CueTrack::adjustOffset(offset_t offset, offset_t delta)
{
  bool ret = false;
  if(clusterPosition > offset) {
    clusterPosition += delta;
    ret = true;
  }
  // operator*() used instead of value() to support restricted compilers
  if(offset_t codecStateValue;
     codecState.has_value() && (codecStateValue = *codecState) != 0 &&
     codecStateValue > offset) {
    codecState = codecStateValue + delta;
    ret = true;
  }
  return ret;
}
