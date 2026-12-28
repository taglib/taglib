/***************************************************************************
    copyright           : (C) 2013-2023 Stephen F. Booth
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
#include "dsffile.h"
#include "plainfile.h"
#include <cppunit/extensions/HelperMacros.h>
#include "utils.h"

using namespace std;
using namespace TagLib;

class TestDSF : public CppUnit::TestFixture
{
  CPPUNIT_TEST_SUITE(TestDSF);
  CPPUNIT_TEST(testBasic);
  CPPUNIT_TEST(testTags);
  CPPUNIT_TEST(testNegativeLength);
  CPPUNIT_TEST_SUITE_END();

public:

  void testBasic()
  {
    DSF::File f(TEST_FILE_PATH_C("empty10ms.dsf"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(10, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(5645, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(2822400, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->formatVersion());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->formatID());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channelType());
    CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(static_cast<long long>(28224), f.audioProperties()->sampleCount());
    CPPUNIT_ASSERT_EQUAL(4096, f.audioProperties()->blockSizePerChannel());
  }

  void testTags()
  {
    ScopedFileCopy copy("empty10ms", ".dsf");
    string newname = copy.fileName();

    {
      DSF::File f(newname.c_str());
      CPPUNIT_ASSERT(f.properties().isEmpty());
      CPPUNIT_ASSERT_EQUAL(String(""), f.tag()->artist());
      f.tag()->setArtist("The Artist");
      PropertyMap properties = f.properties();
      properties["ALBUMARTIST"] = StringList("Album Artist");
      f.setProperties(properties);
      f.save();
    }

    {
      DSF::File f(newname.c_str());
      CPPUNIT_ASSERT_EQUAL(String("The Artist"), f.tag()->artist());
      CPPUNIT_ASSERT_EQUAL(String("The Artist"), f.properties()["ARTIST"].front());
      CPPUNIT_ASSERT_EQUAL(String("Album Artist"), f.properties()["ALBUMARTIST"].front());
      f.setProperties(PropertyMap());
      f.save();
    }

    // Check if file without tags is same as original empty file
    const ByteVector dsfData = PlainFile(TEST_FILE_PATH_C("empty10ms.dsf")).readAll();
    const ByteVector fileData = PlainFile(newname.c_str()).readAll();
    CPPUNIT_ASSERT(dsfData == fileData);
  }

  void testNegativeLength()
  {
    // 3,000,000 samples per unit of sampling frequency is 3e9 milliseconds:
    // inside unsigned int, but outside the int lengthInMilliseconds()
    // returns, so it used to be reported as a negative length. The bitrate
    // factors are likewise large enough for their product to wrap unsigned
    // int. Both must be reported as unknown instead.
    ByteVector data = ByteVector::fromCString("DSD ");
    data.append(ByteVector::fromULongLong(28, false));
    data.append(ByteVector::fromULongLong(92, false)); // file size
    data.append(ByteVector::fromULongLong(0, false));  // metadata offset
    data.append(ByteVector::fromCString("fmt "));
    data.append(ByteVector::fromULongLong(52, false));
    // Format chunk data, read as the properties block.
    data.append(ByteVector::fromUInt(1, false));          // formatVersion
    data.append(ByteVector::fromUInt(0, false));          // formatID
    data.append(ByteVector::fromUInt(0, false));          // channelType
    data.append(ByteVector::fromUInt(0xffffffffU, false)); // channelNum
    data.append(ByteVector::fromUInt(0xffffffffU, false)); // samplingFrequency
    data.append(ByteVector::fromUInt(0xffffffffU, false)); // bitsPerSample
    data.append(ByteVector::fromLongLong(12884901885000000LL, false)); // sampleCount
    data.append(ByteVector::fromUInt(4096, false));       // blockSizePerChannel
    data.resize(80);
    data.append(ByteVector::fromCString("data"));
    data.append(ByteVector::fromULongLong(12, false));

    ByteVectorStream stream(data);
    DSF::File f(&stream);
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->bitrate());
    // The channel count, sampling frequency and bit depth are likewise
    // outside int and must not be reported as negative values.
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->bitsPerSample());
  }

};

CPPUNIT_TEST_SUITE_REGISTRATION(TestDSF);
