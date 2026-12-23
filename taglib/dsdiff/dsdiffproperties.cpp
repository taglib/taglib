/***************************************************************************
    copyright            : (C) 2016 by Damien Plisson, Audirvana
    email                : damien78@audirvana.com
 ***************************************************************************/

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

#include "dsdiffproperties.h"

#include <limits>

#include "tstring.h"

using namespace TagLib;

class DSDIFF::Properties::PropertiesPrivate
{
public:
  int length { 0 };
  int bitrate { 0 };
  int sampleRate { 0 };
  int channels { 0 };
  int sampleWidth { 0 };
  unsigned long long sampleCount { 0 };
};

////////////////////////////////////////////////////////////////////////////////
// public members
////////////////////////////////////////////////////////////////////////////////

DSDIFF::Properties::Properties(unsigned int sampleRate,
                               unsigned short channels,
                               unsigned long long samplesCount,
                               int bitrate,
                               ReadStyle style) :
  AudioProperties(style),
  d(std::make_unique<PropertiesPrivate>())
{
  d->channels = channels;
  d->sampleCount = samplesCount;
  d->sampleWidth = 1;
  // The sample rate is read from the file as an unsigned int, so a value
  // above INT_MAX would wrap to a negative int sample rate.
  d->sampleRate = sampleRate <= static_cast<unsigned int>(std::numeric_limits<int>::max())
    ? static_cast<int>(sampleRate) : 0;
  d->bitrate = bitrate;
  // sampleCount is derived from a chunk size in the file and sampleRate is read from
  // it, so the millisecond count can land outside int, and converting a double the
  // destination type cannot represent is undefined. Report an unknown length instead,
  // which is what a zero sample rate already does.
  d->length = 0;
  if(d->sampleRate > 0 && d->sampleCount > 0) {
    const double milliseconds =
      static_cast<double>(d->sampleCount) * 1000.0 / d->sampleRate + 0.5;
    if(milliseconds < static_cast<double>(std::numeric_limits<int>::max()))
      d->length = static_cast<int>(milliseconds);
  }
}

DSDIFF::Properties::~Properties() = default;

int DSDIFF::Properties::lengthInSeconds() const
{
  return d->length / 1000;
}

int DSDIFF::Properties::lengthInMilliseconds() const
{
  return d->length;
}

int DSDIFF::Properties::bitrate() const
{
  return d->bitrate;
}

int DSDIFF::Properties::sampleRate() const
{
  return d->sampleRate;
}

int DSDIFF::Properties::channels() const
{
  return d->channels;
}

int DSDIFF::Properties::bitsPerSample() const
{
  return d->sampleWidth;
}

long long DSDIFF::Properties::sampleCount() const
{
  return d->sampleCount;
}
