/***************************************************************************
    copyright           : (C) 2010 by Lukas Lalinsky
    email               : lukas@oxygene.sk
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

#include <string>
#include <cstdio>

#include "tbytevectorlist.h"
#include "tpropertymap.h"
#include "apetag.h"
#include "id3v1tag.h"
#include "wavpackfile.h"
#include "tbytevectorstream.h"
#include <cppunit/extensions/HelperMacros.h>
#include "utils.h"

using namespace std;
using namespace TagLib;

class TestWavPack : public CppUnit::TestFixture
{
  CPPUNIT_TEST_SUITE(TestWavPack);
  CPPUNIT_TEST(testNoLengthProperties);
  CPPUNIT_TEST(testMultiChannelProperties);
  CPPUNIT_TEST(testDsdStereoProperties);
  CPPUNIT_TEST(testNonStandardRateProperties);
  CPPUNIT_TEST(testTaggedProperties);
  CPPUNIT_TEST(testFuzzedFile);
  CPPUNIT_TEST(testStripAndProperties);
  CPPUNIT_TEST(testRepeatedSave);
  CPPUNIT_TEST(testOversizedAPETagSize);
  CPPUNIT_TEST(testDsdRateShiftWrap);
  CPPUNIT_TEST_SUITE_END();

public:

  void testNoLengthProperties()
  {
    WavPack::File f(TEST_FILE_PATH_C("no_length.wv"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3705, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(true, f.audioProperties()->isLossless());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(163392U, f.audioProperties()->sampleFrames());
    CPPUNIT_ASSERT_EQUAL(1031, f.audioProperties()->version());
  }

  void testMultiChannelProperties()
  {
    WavPack::File f(TEST_FILE_PATH_C("four_channels.wv"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3833, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(112, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(4, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isLossless());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(169031U, f.audioProperties()->sampleFrames());
    CPPUNIT_ASSERT_EQUAL(1031, f.audioProperties()->version());
  }

  void testDsdStereoProperties()
  {
    WavPack::File f(TEST_FILE_PATH_C("dsd_stereo.wv"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(200, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(2096, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(8, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(true, f.audioProperties()->isLossless());
    CPPUNIT_ASSERT_EQUAL(352800, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(70560U, f.audioProperties()->sampleFrames());
    CPPUNIT_ASSERT_EQUAL(1040, f.audioProperties()->version());
  }

  void testNonStandardRateProperties()
  {
    WavPack::File f(TEST_FILE_PATH_C("non_standard_rate.wv"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3675, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(true, f.audioProperties()->isLossless());
    CPPUNIT_ASSERT_EQUAL(1000, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(3675U, f.audioProperties()->sampleFrames());
    CPPUNIT_ASSERT_EQUAL(1040, f.audioProperties()->version());
  }

  void testTaggedProperties()
  {
    WavPack::File f(TEST_FILE_PATH_C("tagged.wv"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3550, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(172, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isLossless());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(156556U, f.audioProperties()->sampleFrames());
    CPPUNIT_ASSERT_EQUAL(1031, f.audioProperties()->version());
  }

  void testFuzzedFile()
  {
    WavPack::File f(TEST_FILE_PATH_C("infloop.wv"));
    CPPUNIT_ASSERT(f.isValid());
  }

  void testStripAndProperties()
  {
    ScopedFileCopy copy("click", ".wv");

    {
      WavPack::File f(copy.fileName().c_str());
      f.APETag(true)->setTitle("APE");
      f.ID3v1Tag(true)->setTitle("ID3v1");
      f.save();
    }
    {
      WavPack::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT_EQUAL(String("APE"), f.properties()["TITLE"].front());
      f.strip(WavPack::File::APE);
      CPPUNIT_ASSERT_EQUAL(String("ID3v1"), f.properties()["TITLE"].front());
      f.strip(WavPack::File::ID3v1);
      CPPUNIT_ASSERT(f.properties().isEmpty());
    }
  }

  void testRepeatedSave()
  {
    ScopedFileCopy copy("click", ".wv");

    {
      WavPack::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(!f.hasAPETag());
      CPPUNIT_ASSERT(!f.hasID3v1Tag());

      f.APETag(true)->setTitle("01234 56789 ABCDE FGHIJ");
      f.save();

      f.APETag()->setTitle("0");
      f.save();

      f.ID3v1Tag(true)->setTitle("01234 56789 ABCDE FGHIJ");
      f.APETag()->setTitle("01234 56789 ABCDE FGHIJ 01234 56789 ABCDE FGHIJ 01234 56789");
      f.save();
    }
    {
      WavPack::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(f.hasAPETag());
      CPPUNIT_ASSERT(f.hasID3v1Tag());
    }
  }

  void testOversizedAPETagSize()
  {
    // An APE footer whose tag size is larger than the file puts the APE tag
    // before the start of the file. The location/size must be treated as
    // absent, otherwise save() passes the oversized size to insert() as the
    // replace length and the new tag is silently not written (the same
    // guard MPC::File got in #1515; APE and MPEG::File have it too).
    ByteVector data("wvpk", 4);
    data.resize(64);
    data.append(ByteVector::fromCString("APETAGEX"));
    data.append(ByteVector::fromUInt(2000, false));
    data.append(ByteVector::fromUInt(100000, false)); // tagSize >> file size
    data.append(ByteVector::fromUInt(0, false));
    data.append(ByteVector::fromUInt(0, false));
    data.append(ByteVector(8, 0));

    ByteVectorStream stream(data);
    {
      WavPack::File f(&stream);
      CPPUNIT_ASSERT(!f.hasAPETag());
      f.APETag(true)->setTitle("Hello");
      CPPUNIT_ASSERT(f.save());
    }
    ByteVectorStream stream2(*stream.data());
    WavPack::File f2(&stream2);
    CPPUNIT_ASSERT(f2.hasAPETag());
    CPPUNIT_ASSERT_EQUAL(String("Hello"), f2.APETag()->title());
  }

  void testDsdRateShiftWrap()
  {
    // A DSD block whose rate shifter is 14 shifts the nominal 192000 Hz
    // sample rate to 3145728000, outside int. Shifting the 32 bit rate used
    // to wrap it to a negative sample rate; it must be reported as unknown.
    // The shift amount in the flags likewise exceeds the bits stored and
    // must not report a negative bit depth.
    ByteVector data = ByteVector::fromCString("wvpk");
    data.append(ByteVector::fromUInt(28, false));   // block size
    data.append(ByteVector::fromUShort(0x410, false)); // version
    data.append(ByteVector(2, 0));                  // track/index
    data.append(ByteVector::fromUInt(1000, false)); // total samples
    data.append(ByteVector::fromUInt(0, false));    // block index
    data.append(ByteVector::fromUInt(1000, false)); // block samples
    // INITIAL | FINAL | DSD | 192000 Hz | shift 31
    data.append(ByteVector::fromUInt(
      0x800U | 0x1000U | 0x80000000U | (14U << 23) | (31U << 13), false));
    data.append(ByteVector::fromUInt(0, false));    // CRC
    // DSD metadata block with a rate shifter of 14
    data.append(ByteVector("\x0e\x01\x0e\x00", 4));

    ByteVectorStream stream(data);
    WavPack::File f(&stream);
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->bitsPerSample());
  }
};

CPPUNIT_TEST_SUITE_REGISTRATION(TestWavPack);
