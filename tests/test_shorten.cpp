/***************************************************************************
    copyright           : (C) 2020-2024 Stephen F. Booth
    email               : me@sbooth.org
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
 *   License along with this library; if not, see                          *
 *   <https://www.gnu.org/licenses/>.                                      *
 *                                                                         *
 *   Alternatively, this file is available under the Mozilla Public        *
 *   License Version 1.1.  You may obtain a copy of the License at         *
 *   http://www.mozilla.org/MPL/                                           *
 ***************************************************************************/

#include <string>
#include <cstdio>

#include "tbytevectorlist.h"
#include "tbytevectorstream.h"
#include "tpropertymap.h"
#include "tag.h"
#include "shortenfile.h"
#include "plainfile.h"
#include <cppunit/extensions/HelperMacros.h>
#include "utils.h"

using namespace std;
using namespace TagLib;

class TestShorten : public CppUnit::TestFixture
{
  CPPUNIT_TEST_SUITE(TestShorten);
  CPPUNIT_TEST(testBasic);
  CPPUNIT_TEST(testOutOfRangeSampleRate);
  CPPUNIT_TEST(testTags);
  CPPUNIT_TEST_SUITE_END();

public:

  void testBasic()
  {
    Shorten::File f(TEST_FILE_PATH_C("2sec-silence.shn"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(2000, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(1411, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->shortenVersion());
    CPPUNIT_ASSERT_EQUAL(5, f.audioProperties()->fileType());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned long>(88200), f.audioProperties()->sampleFrames());
  }

  // A minimal Shorten file whose verbatim header is \a header, encoded
  // with the Rice-Golomb coding the format uses for its header fields.
  static ByteVector shortenFile(const ByteVector &header)
  {
    string bits;
    const auto rice = [&bits](unsigned int value, int k) {
      bits.append(value >> k, '0');
      bits.push_back('1');
      for(int i = k - 1; i >= 0; --i)
        bits.push_back((value >> i) & 1 ? '1' : '0');
    };
    const auto uInt = [&rice](unsigned int value, int k) {
      rice(static_cast<unsigned int>(k), 2);
      rice(value, k);
    };
    uInt(5, 2);    // file type
    uInt(2, 1);    // channel count
    uInt(256, 8);  // block size
    uInt(0, 2);    // maxnlpc
    uInt(0, 0);    // nmean
    uInt(0, 1);    // skip count
    rice(9, 2);    // verbatim function
    rice(header.size(), 5);
    for(const char byte : header)
      rice(static_cast<unsigned char>(byte), 8);

    ByteVector data("ajkg\x02", 5);
    for(string::size_type i = 0; i < bits.size(); i += 8) {
      unsigned char byte = 0;
      for(int j = 0; j < 8; ++j) {
        byte = static_cast<unsigned char>(byte << 1);
        if(i + j < bits.size() && bits[i + j] == '1')
          byte |= 1;
      }
      data.append(static_cast<char>(byte));
    }
    return data + ByteVector(16, '\0');
  }

  void testOutOfRangeSampleRate()
  {
    // A WAVE header in the verbatim section whose 'fmt ' sample rate is
    // above INT_MAX must not wrap to a negative int sample rate.
    const ByteVector waveHeader =
      ByteVector("RIFF", 4) + ByteVector::fromUInt(36, false) +
      ByteVector("WAVEfmt ", 8) + ByteVector::fromUInt(16, false) +
      ByteVector::fromUShort(1, false) + ByteVector::fromUShort(2, false) +
      ByteVector::fromUInt(0xffffffffU, false) +
      ByteVector::fromUInt(176400, false) +
      ByteVector::fromUShort(4, false) + ByteVector::fromUShort(16, false) +
      ByteVector("data", 4) + ByteVector::fromUInt(352800, false);
    ByteVectorStream waveStream(shortenFile(waveHeader));
    Shorten::File waveFile(&waveStream);
    CPPUNIT_ASSERT(waveFile.audioProperties());
    CPPUNIT_ASSERT_EQUAL(0, waveFile.audioProperties()->sampleRate());

    // The same for an AIFF header whose 80-bit float sample rate in the
    // 'COMM' chunk is above INT_MAX (exponent 16446, fraction all ones).
    const ByteVector aiffHeader =
      ByteVector("FORM", 4) + ByteVector::fromUInt(38) +
      ByteVector("AIFFCOMM", 8) + ByteVector::fromUInt(18) +
      ByteVector::fromUShort(2) + ByteVector::fromUInt(88200) +
      ByteVector::fromUShort(16) + ByteVector::fromUShort(16446) +
      ByteVector(8, static_cast<char>(0xff)) +
      ByteVector("free", 4) + ByteVector::fromUInt(0);
    ByteVectorStream aiffStream(shortenFile(aiffHeader));
    Shorten::File aiffFile(&aiffStream);
    CPPUNIT_ASSERT(aiffFile.audioProperties());
    CPPUNIT_ASSERT_EQUAL(0, aiffFile.audioProperties()->sampleRate());
  }

  void testTags()
  {
  }
};

CPPUNIT_TEST_SUITE_REGISTRATION(TestShorten);
