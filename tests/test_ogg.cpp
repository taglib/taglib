/***************************************************************************
    copyright           : (C) 2009 by Lukas Lalinsky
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
#include <fstream>
#include <iterator>
#include <utility>
#include <vector>

#include "tag.h"
#include "tstringlist.h"
#include "tpropertymap.h"
#include "oggfile.h"
#include "vorbisfile.h"
#include "oggpage.h"
#include "oggpageheader.h"
#include "plainfile.h"
#include <cppunit/extensions/HelperMacros.h>
#include "utils.h"

using namespace std;
using namespace TagLib;

class TestOGG : public CppUnit::TestFixture
{
  CPPUNIT_TEST_SUITE(TestOGG);
  CPPUNIT_TEST(testSimple);
  CPPUNIT_TEST(testSplitPackets1);
  CPPUNIT_TEST(testSplitPackets2);
  CPPUNIT_TEST(testDictInterface1);
  CPPUNIT_TEST(testDictInterface2);
  CPPUNIT_TEST(testAudioProperties);
  CPPUNIT_TEST(testOutOfRangeSampleRate);
  CPPUNIT_TEST(testMultiplexed);
  CPPUNIT_TEST(testMultiplexedSplitPackets);
  CPPUNIT_TEST(testMultiplexedInterleavedHeaders);
  CPPUNIT_TEST(testPageChecksum);
  CPPUNIT_TEST(testPageGranulePosition);
  CPPUNIT_TEST_SUITE_END();

public:

  void testSimple()
  {
    ScopedFileCopy copy("empty", ".ogg");
    string newname = copy.fileName();

    {
      Vorbis::File f(newname.c_str());
      f.tag()->setArtist("The Artist");
      f.save();
    }
    {
      Vorbis::File f(newname.c_str());
      CPPUNIT_ASSERT_EQUAL(String("The Artist"), f.tag()->artist());
    }
  }

  void testSplitPackets1()
  {
    ScopedFileCopy copy("empty", ".ogg");
    string newname = copy.fileName();

    const String text = longText(128 * 1024, true);

    {
      Vorbis::File f(newname.c_str());
      f.tag()->setTitle(text);
      f.save();
    }
    {
      Vorbis::File f(newname.c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(136383), f.length());
      CPPUNIT_ASSERT_EQUAL(19, f.lastPageHeader()->pageSequenceNumber());
      CPPUNIT_ASSERT_EQUAL(30U, f.packet(0).size());
      CPPUNIT_ASSERT_EQUAL(131127U, f.packet(1).size());
      CPPUNIT_ASSERT_EQUAL(3832U, f.packet(2).size());
      CPPUNIT_ASSERT_EQUAL(text, f.tag()->title());

      CPPUNIT_ASSERT(f.audioProperties());
      CPPUNIT_ASSERT_EQUAL(3685, f.audioProperties()->lengthInMilliseconds());

      f.tag()->setTitle("ABCDE");
      f.save();
    }
    {
      Vorbis::File f(newname.c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(4370), f.length());
      CPPUNIT_ASSERT_EQUAL(3, f.lastPageHeader()->pageSequenceNumber());
      CPPUNIT_ASSERT_EQUAL(30U, f.packet(0).size());
      CPPUNIT_ASSERT_EQUAL(60U, f.packet(1).size());
      CPPUNIT_ASSERT_EQUAL(3832U, f.packet(2).size());
      CPPUNIT_ASSERT_EQUAL(String("ABCDE"), f.tag()->title());

      CPPUNIT_ASSERT(f.audioProperties());
      CPPUNIT_ASSERT_EQUAL(3685, f.audioProperties()->lengthInMilliseconds());
    }
  }

  void testSplitPackets2()
  {
    ScopedFileCopy copy("empty", ".ogg");
    string newname = copy.fileName();

    const String text = longText(60890, true);

    {
      Vorbis::File f(newname.c_str());
      f.tag()->setTitle(text);
      f.save();
    }
    {
      Vorbis::File f(newname.c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(text, f.tag()->title());

      f.tag()->setTitle("ABCDE");
      f.save();
    }
    {
      Vorbis::File f(newname.c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(String("ABCDE"), f.tag()->title());
    }
  }

  void testDictInterface1()
  {
    ScopedFileCopy copy("empty", ".ogg");
    string newname = copy.fileName();

    Vorbis::File f(newname.c_str());

    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(0), f.tag()->properties().size());

    PropertyMap newTags;
    StringList values("value 1");
    values.append("value 2");
    newTags["ARTIST"] = values;
    f.tag()->setProperties(newTags);

    PropertyMap map = f.tag()->properties();
    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(1), map.size());
    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(2), map["ARTIST"].size());
    CPPUNIT_ASSERT_EQUAL(String("value 1"), map["ARTIST"][0]);
  }

  void testDictInterface2()
  {
    ScopedFileCopy copy("test", ".ogg");
    string newname = copy.fileName();

    Vorbis::File f(newname.c_str());
    PropertyMap tags = f.tag()->properties();

    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(2), tags["UNUSUALTAG"].size());
    CPPUNIT_ASSERT_EQUAL(String("usual value"), tags["UNUSUALTAG"][0]);
    CPPUNIT_ASSERT_EQUAL(String("another value"), tags["UNUSUALTAG"][1]);
    CPPUNIT_ASSERT_EQUAL(
      String("\xC3\xB6\xC3\xA4\xC3\xBC\x6F\xCE\xA3\xC3\xB8", String::UTF8),
      tags["UNICODETAG"][0]);

    tags["UNICODETAG"][0] = String(
      "\xCE\xBD\xCE\xB5\xCF\x89\x20\xCE\xBD\xCE\xB1\xCE\xBB\xCF\x85\xCE\xB5", String::UTF8);
    tags.erase("UNUSUALTAG");
    f.tag()->setProperties(tags);
    CPPUNIT_ASSERT_EQUAL(
      String("\xCE\xBD\xCE\xB5\xCF\x89\x20\xCE\xBD\xCE\xB1\xCE\xBB\xCF\x85\xCE\xB5", String::UTF8),
      f.tag()->properties()["UNICODETAG"][0]);
    CPPUNIT_ASSERT_EQUAL(false, f.tag()->properties().contains("UNUSUALTAG"));
  }

  void testAudioProperties()
  {
    Ogg::Vorbis::File f(TEST_FILE_PATH_C("empty.ogg"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3685, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->vorbisVersion());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->bitrateMaximum());
    CPPUNIT_ASSERT_EQUAL(112000, f.audioProperties()->bitrateNominal());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->bitrateMinimum());
  }

  void testOutOfRangeSampleRate()
  {
    // A sample rate above INT_MAX in the identification header must not wrap
    // to a negative int sample rate.
    ScopedFileCopy copy("empty", ".ogg");
    {
      std::fstream file(copy.fileName().c_str(),
                        std::ios::in | std::ios::out | std::ios::binary);
      CPPUNIT_ASSERT(file.is_open());
      string contents((std::istreambuf_iterator<char>(file)),
                      std::istreambuf_iterator<char>());
      const string::size_type pos = contents.find("\x01vorbis");
      CPPUNIT_ASSERT(pos != string::npos);
      file.clear();
      // Identification header ID (7 bytes), version (4 bytes) and channels
      // (1 byte) precede the sample rate.
      file.seekp(static_cast<std::streamoff>(pos + 12));
      const char sampleRate[] = "\xff\xff\xff\xff";
      file.write(sampleRate, sizeof(sampleRate) - 1);
    }
    Ogg::Vorbis::File f(copy.fileName().c_str());
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->sampleRate());
  }

  void testMultiplexed()
  {
    // A multiplexed Ogg stream where the Vorbis logical bitstream is not the
    // first one (it is preceded by a Theora video stream). The Vorbis comment
    // and audio properties must still be read from the Vorbis stream.
    ScopedFileCopy copy("multiplex", ".ogg");
    string filename = copy.fileName();
    {
      Vorbis::File f(filename.c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(f.tag());
      CPPUNIT_ASSERT_EQUAL(String("Paper Lights"), f.tag()->title());
      CPPUNIT_ASSERT(f.audioProperties());
      CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
      CPPUNIT_ASSERT_EQUAL(48000, f.audioProperties()->sampleRate());

      f.tag()->setTitle("Changed Title");
      CPPUNIT_ASSERT(f.save());
    }
    {
      Vorbis::File f(filename.c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(String("Changed Title"), f.tag()->title());

      f.tag()->setTitle("Paper Lights");
      CPPUNIT_ASSERT(f.save());
    }
    {
      Vorbis::File f(filename.c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(String("Paper Lights"), f.tag()->title());
    }

    // Check if the modified file is byte for byte equal to the original file
    const ByteVector origData = PlainFile(TEST_FILE_PATH_C("multiplex.ogg")).readAll();
    const ByteVector fileData = PlainFile(filename.c_str()).readAll();
    CPPUNIT_ASSERT(origData == fileData);
  }

  // Returns the pages of the Vorbis and the Theora stream of multiplex.ogg,
  // which starts with a Theora page.
  static pair<vector<ByteVector>, vector<ByteVector>> readStreams(const string &filename)
  {
    vector<ByteVector> vorbis;
    vector<ByteVector> theora;
    Vorbis::File f(filename.c_str());
    const unsigned int theoraSerial = Ogg::PageHeader(&f, 0).streamSerialNumber();
    for(offset_t offset = 0; offset < f.length();) {
      const Ogg::Page page(&f, offset);
      CPPUNIT_ASSERT(page.header()->isValid());
      f.seek(offset);
      const ByteVector data = f.readBlock(page.size());
      // The checksum is calculated when the page is rendered.
      CPPUNIT_ASSERT(data == page.render());
      (page.header()->streamSerialNumber() == theoraSerial ? theora : vorbis).push_back(data);
      offset += page.size();
    }
    return { vorbis, theora };
  }

  static void assertConsecutivePages(const vector<ByteVector> &pages)
  {
    for(unsigned int i = 0; i < pages.size(); ++i)
      CPPUNIT_ASSERT_EQUAL(i, pages[i].toUInt(18, false));
  }

  void testMultiplexedSplitPackets()
  {
    // The number of Vorbis pages changes when a long comment is written. The
    // pages of both streams must still be numbered consecutively, and the
    // Theora stream must not be modified.
    ScopedFileCopy copy("multiplex", ".ogg");
    const string filename = copy.fileName();
    const auto [origVorbis, origTheora] = readStreams(filename);
    const String title = longText(128 * 1024, true);
    {
      Vorbis::File f(filename.c_str());
      f.tag()->setTitle(title);
      CPPUNIT_ASSERT(f.save());
    }
    {
      const auto [vorbis, theora] = readStreams(filename);
      CPPUNIT_ASSERT(vorbis.size() > origVorbis.size());
      assertConsecutivePages(vorbis);
      CPPUNIT_ASSERT(origTheora == theora);
    }
    {
      Vorbis::File f(filename.c_str());
      CPPUNIT_ASSERT_EQUAL(title, f.tag()->title());
      f.tag()->setTitle("Paper Lights");
      CPPUNIT_ASSERT(f.save());
    }
    {
      const auto [vorbis, theora] = readStreams(filename);
      assertConsecutivePages(vorbis);
      CPPUNIT_ASSERT(origVorbis.back().mid(26) == vorbis.back().mid(26));
      CPPUNIT_ASSERT(origTheora == theora);
    }
  }

  void testMultiplexedInterleavedHeaders()
  {
    // A Theora page located between the pages of the Vorbis comment must not
    // be lost when these pages are replaced.
    ScopedFileCopy copy("multiplex", ".ogg");
    const string filename = copy.fileName();
    const auto [origVorbis, origTheora] = readStreams(filename);
    const String title = longText(128 * 1024, true);
    {
      Vorbis::File f(filename.c_str());
      f.tag()->setTitle(title);
      CPPUNIT_ASSERT(f.save());
    }
    {
      // Move the second Theora page behind the second Vorbis page.
      const auto [vorbis, theora] = readStreams(filename);
      PlainFile f(filename.c_str());
      const unsigned int offset = theora[0].size() + vorbis[0].size();
      const unsigned int length = theora[1].size() + vorbis[1].size();
      f.seek(offset);
      CPPUNIT_ASSERT(theora[1] + vorbis[1] == f.readBlock(length));
      f.insert(vorbis[1] + theora[1], offset, length);
    }
    {
      Vorbis::File f(filename.c_str());
      CPPUNIT_ASSERT_EQUAL(title, f.tag()->title());
      f.tag()->setTitle("Paper Lights");
      CPPUNIT_ASSERT(f.save());
    }
    {
      const auto [vorbis, theora] = readStreams(filename);
      assertConsecutivePages(vorbis);
      CPPUNIT_ASSERT(origVorbis.back().mid(26) == vorbis.back().mid(26));
      CPPUNIT_ASSERT(origTheora == theora);
    }
  }

  void testPageChecksum()
  {
    ScopedFileCopy copy("empty", ".ogg");

    {
      Vorbis::File f(copy.fileName().c_str());
      f.tag()->setArtist("The Artist");
      f.save();

      f.seek(0x50);
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(0x3d3bd92d), f.readBlock(4).toUInt(0, true));
    }
    {
      Vorbis::File f(copy.fileName().c_str());
      f.tag()->setArtist("The Artist 2");
      f.save();

      f.seek(0x50);
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(0xd985291c), f.readBlock(4).toUInt(0, true));
    }

  }

  void testPageGranulePosition()
  {
    ScopedFileCopy copy("empty", ".ogg");
    {
      Vorbis::File f(copy.fileName().c_str());
      // Force the Vorbis comment packet to span more than one page and
      // check if the granule position is -1 indicating that no packets
      // finish on this page.
      f.tag()->setComment(String(ByteVector(70000, 'A')));
      f.save();

      f.seek(0x3a);
      CPPUNIT_ASSERT_EQUAL(ByteVector("OggS\0\0", 6), f.readBlock(6));
      CPPUNIT_ASSERT_EQUAL(static_cast<long long>(-1), f.readBlock(8).toLongLong());
    }
    {
      Vorbis::File f(copy.fileName().c_str());
      // Use a small Vorbis comment package which ends on the seconds page and
      // check if the granule position is zero.
      f.tag()->setComment("A small comment");
      f.save();

      f.seek(0x3a);
      CPPUNIT_ASSERT_EQUAL(ByteVector("OggS\0\0", 6), f.readBlock(6));
      CPPUNIT_ASSERT_EQUAL(static_cast<long long>(0), f.readBlock(8).toLongLong());
    }
  }
};

CPPUNIT_TEST_SUITE_REGISTRATION(TestOGG);
