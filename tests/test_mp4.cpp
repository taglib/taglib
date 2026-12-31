/***************************************************************************
    copyright           : (C) 2008 by Lukas Lalinsky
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
#include "tbytevectorstream.h"
#include "tpropertymap.h"
#include "tag.h"
#include "mp4tag.h"
#include "mp4atom.h"
#include "mp4file.h"
#include "mp4itemfactory.h"
#include "mp4chapterholder.h"
#include "plainfile.h"
#include <cppunit/extensions/HelperMacros.h>
#include "utils.h"

using namespace std;
using namespace TagLib;

namespace
{

  class CustomItemFactory : public MP4::ItemFactory {
  public:
    CustomItemFactory(const CustomItemFactory &) = delete;
    CustomItemFactory &operator=(const CustomItemFactory &) = delete;
    static CustomItemFactory *instance() { return &factory; }
  protected:
    CustomItemFactory() = default;
    ~CustomItemFactory() = default;
    NameHandlerMap nameHandlerMap() const override
    {
      return MP4::ItemFactory::nameHandlerMap()
        .insert("tsti", ItemHandlerType::Int)
        .insert("tstt", ItemHandlerType::Text);
    }

    Map<ByteVector, String> namePropertyMap() const override
    {
      return MP4::ItemFactory::namePropertyMap()
        .insert("tsti", "TESTINTEGER");
    }
  private:
    static CustomItemFactory factory;
  };

  CustomItemFactory CustomItemFactory::factory;

  class MockChapterList : public MP4::ChapterHolder {
  public:
    static const MP4::ChapterList mockChapters;

    bool read(TagLib::File *)
    {
      chapterList = mockChapters;
      ++readCount;
      return true;
    }

    bool write(TagLib::File *)
    {
      ++writeCount;
      return true;
    }

    int readCount = 0;
    int writeCount = 0;
  };

  const MP4::ChapterList MockChapterList::mockChapters = {
    MP4::Chapter("Mock", 123)
  };

  class MockChapterFile : public PlainFile {
  public:
    explicit MockChapterFile(FileName name) : PlainFile(name)
    {
    }

    MP4::ChapterList chapters()
    {
      return getChaptersLazy(chapterList, this);
    }

    void setChapters(const MP4::ChapterList& chapters)
    {
      setChaptersLazy(chapterList, chapters);
    }

    bool save() override
    {
      return MP4::saveChaptersIfModified(chapterList, this);
    }

    std::unique_ptr<MockChapterList> chapterList;
  };

}  // namespace

class TestMP4 : public CppUnit::TestFixture
{
  CPPUNIT_TEST_SUITE(TestMP4);
  CPPUNIT_TEST(testPropertiesAAC);
  CPPUNIT_TEST(testOutOfRangeSampleRate);
  CPPUNIT_TEST(testPropertiesAACWithoutBitrate);
  CPPUNIT_TEST(testPropertiesALAC);
  CPPUNIT_TEST(testPropertiesALACWithoutBitrate);
  CPPUNIT_TEST(testPropertiesAACWithoutLength);
  CPPUNIT_TEST(testPropertiesAC3);
  CPPUNIT_TEST(testPropertiesEAC3);
  CPPUNIT_TEST(testPropertiesFLAC);
  CPPUNIT_TEST(testPropertiesFLACHighResolution);
  CPPUNIT_TEST(testPropertiesOpus);
  CPPUNIT_TEST(testPropertiesM4V);
  CPPUNIT_TEST(testFreeForm);
  CPPUNIT_TEST(testCheckValid);
  CPPUNIT_TEST(testChildAtomExceedingParent);
  CPPUNIT_TEST(testUserDataTerminator);
  CPPUNIT_TEST(testHasTag);
  CPPUNIT_TEST(testIsEmpty);
  CPPUNIT_TEST(testUpdateStco);
  CPPUNIT_TEST(testSaveExisingWhenIlstIsLast);
  CPPUNIT_TEST(test64BitAtom);
  CPPUNIT_TEST(testSaveNewWith64BitParents);
  CPPUNIT_TEST(testChapterListWriteWith64BitParents);
  CPPUNIT_TEST(testGnre);
  CPPUNIT_TEST(testCovrRead);
  CPPUNIT_TEST(testCovrWrite);
  CPPUNIT_TEST(testCovrRead2);
  CPPUNIT_TEST(testProperties);
  CPPUNIT_TEST(testPropertiesAllSupported);
  CPPUNIT_TEST(testPropertiesMovement);
  CPPUNIT_TEST(testFuzzedFile);
  CPPUNIT_TEST(testRepeatedSave);
  CPPUNIT_TEST(testWithZeroLengthAtom);
  CPPUNIT_TEST(testEmptyValuesRemoveItems);
  CPPUNIT_TEST(testRemoveMetadata);
  CPPUNIT_TEST(testNonFullMetaAtom);
  CPPUNIT_TEST(testKeyedMetadata);
  CPPUNIT_TEST(testKeyedMetadataSave);
  CPPUNIT_TEST(testKeyedMetadataAdd);
  CPPUNIT_TEST(testKeyedMetadataFields);
  CPPUNIT_TEST(testKeyedMetadataDate);
  CPPUNIT_TEST(testKeyedMetadataKeyNames);
  CPPUNIT_TEST(testKeyedMetadataAdvisory);
  CPPUNIT_TEST(testItemFactory);
  CPPUNIT_TEST(testNonPrintableAtom);
  CPPUNIT_TEST(testChapterListWrite);
  CPPUNIT_TEST(testChapterListRemove);
  CPPUNIT_TEST(testChapterListWithExistingTags);
  CPPUNIT_TEST(testChapterListReadEmpty);
  CPPUNIT_TEST(testQTChapterListWrite);
  CPPUNIT_TEST(testQTChapterListRemove);
  CPPUNIT_TEST(testQTChapterListWithExistingTags);
  CPPUNIT_TEST(testQTChapterListReadEmpty);
  CPPUNIT_TEST(testQTChapterListOverwrite);
  CPPUNIT_TEST(testQTChapterListTimestampPrecision);
  CPPUNIT_TEST(testQTChapterListNonZeroFirstChapter);
  CPPUNIT_TEST(testQTChapterListNonZeroFirstChapterEditList);
  CPPUNIT_TEST(testQTChapterListNoOrphanedMdat);
  CPPUNIT_TEST(testQTChapterListSharedTref);
  CPPUNIT_TEST(testQTChapterListSharedMdatPreservesAudio);
  CPPUNIT_TEST(testQTChapterListUnicodeTitles);
  CPPUNIT_TEST(testChapterListUnicodeTitles);
  CPPUNIT_TEST(testQTChapterListEmptyTitleStripped);
  CPPUNIT_TEST(testQTChapterListSingleEmptyTitleNotStripped);
  CPPUNIT_TEST(testNeroAndQTChaptersAreIndependent);
  CPPUNIT_TEST(testNeroChaptersAloneWhenNoQT);
  CPPUNIT_TEST(testLazyReadingAndWritingChapters);
  CPPUNIT_TEST(testReadingChaptersAfterSave);
  CPPUNIT_TEST(testFragmentedDuration);
  CPPUNIT_TEST(testUpdateAllFragments);
  CPPUNIT_TEST(testDurationMvhdVersion1);
  CPPUNIT_TEST_SUITE_END();

public:

  void testPropertiesAAC()
  {
    MP4::File f(TEST_FILE_PATH_C("has-tags.m4a"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3708, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::AAC, f.audioProperties()->codec());
  }

  // no-tags.m4a followed by three fragments, each with a track fragment header
  // stating the absolute offset of its moof as the base data offset.
  static ByteVector withFragments()
  {
    const auto atom = [](const char *name, const ByteVector &content) {
      return ByteVector::fromUInt(content.size() + 8) + ByteVector(name) + content;
    };
    ByteVector data = PlainFile(TEST_FILE_PATH_C("no-tags.m4a")).readAll();
    for(int i = 0; i < 3; ++i) {
      const ByteVector tfhd = atom("tfhd", ByteVector("\0\0\0\x01", 4) +
        ByteVector::fromUInt(1) + ByteVector::fromLongLong(data.size()));
      data.append(atom("moof", atom("traf", tfhd)));
      data.append(atom("mdat", ByteVector(16, static_cast<char>('a' + i))));
    }
    return data;
  }

  static void checkFragments(MP4::File &f, offset_t minShift)
  {
    const MP4::Atoms atoms(&f);
    int fragments = 0;
    for(const auto &moof : atoms.atoms()) {
      if(moof->name() != "moof")
        continue;
      ++fragments;
      CPPUNIT_ASSERT(moof->offset() >= 2898 + minShift);
      const MP4::AtomList tfhd = moof->findall("tfhd", true);
      CPPUNIT_ASSERT_EQUAL(1U, tfhd.size());
      f.seek(tfhd.front()->offset() + 16);
      CPPUNIT_ASSERT_EQUAL(static_cast<long long>(moof->offset()),
                           f.readBlock(8).toLongLong());
    }
    CPPUNIT_ASSERT_EQUAL(3, fragments);
  }

  // The offsets of all fragments have to be updated, not only those in the
  // first one.
  void testUpdateAllFragments()
  {
    {
      ByteVectorStream stream(withFragments());
      MP4::File f(&stream);
      CPPUNIT_ASSERT(f.isValid());
      checkFragments(f, 0);
      f.tag()->setTitle(String(std::string(2000, 'x')));
      CPPUNIT_ASSERT(f.save());
      checkFragments(f, 2000);
      f.tag()->setTitle("Title");
      CPPUNIT_ASSERT(f.save());
      checkFragments(f, 1);
    }
    {
      ByteVectorStream stream(withFragments());
      {
        MP4::File f(&stream);
        f.setQtChapters(MP4::ChapterList{
          MP4::Chapter("First", 0), MP4::Chapter("Second", 1000)
        });
        CPPUNIT_ASSERT(f.save());
        checkFragments(f, 1);
      }
      stream.seek(0);
      {
        MP4::File f(&stream);
        f.setQtChapters(MP4::ChapterList());
        CPPUNIT_ASSERT(f.save());
        checkFragments(f, 1);
      }
      stream.seek(0);
      {
        MP4::File f(&stream);
        f.setNeroChapters(MP4::ChapterList{
          MP4::Chapter("First", 0), MP4::Chapter("Second", 1000)
        });
        CPPUNIT_ASSERT(f.save());
        checkFragments(f, 1);
      }
      stream.seek(0);
      {
        MP4::File f(&stream);
        f.setNeroChapters(MP4::ChapterList());
        CPPUNIT_ASSERT(f.save());
        checkFragments(f, 1);
      }
    }
  }

  // Fragmented MP4 keeps the duration out of mvhd and mdhd, which stay at
  // zero, and stores it in mvex/mehd and the segment index instead.
  void testFragmentedDuration()
  {
    MP4::File f(TEST_FILE_PATH_C("fmp4.m4a"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(5000, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(48000, f.audioProperties()->sampleRate());
  }

  // A version 1 movie header (mvhd) has 64 bit creation and modification
  // times and duration, so its timescale and duration are at other offsets
  // than in version 0.
  void testDurationMvhdVersion1()
  {
    // Replace the 108 byte version 0 mvhd at mvhdOffset with version 1.
    const auto withMvhdVersion1 = [](const ByteVector &data,
                                     unsigned int moovOffset,
                                     unsigned int mvhdOffset) {
      const ByteVector mvhd = data.mid(mvhdOffset, 108);
      // 2026-12-14 in seconds since 1904
      const ByteVector time = ByteVector::fromLongLong(0xE744E200LL);
      ByteVector result = data.mid(0, moovOffset);
      result.append(ByteVector::fromUInt(data.toUInt(moovOffset) + 12));
      result.append(data.mid(moovOffset + 4, mvhdOffset - moovOffset - 4));
      result.append(ByteVector::fromUInt(120));
      result.append(ByteVector("mvhd\x01\x00\x00\x00", 8));
      result.append(time);
      result.append(time);
      result.append(mvhd.mid(20, 4));
      result.append(ByteVector::fromLongLong(mvhd.toUInt(24U)));
      result.append(mvhd.mid(28));
      result.append(data.mid(mvhdOffset + 108));
      return result;
    };

    // No duration in the media header (mdhd), it is taken from mvhd.
    ByteVector aacData = PlainFile(TEST_FILE_PATH_C("has-tags.m4a")).readAll();
    CPPUNIT_ASSERT_EQUAL(ByteVector("mvhd"), aacData.mid(1501, 4));
    CPPUNIT_ASSERT_EQUAL(ByteVector("mdhd"), aacData.mid(1741, 4));
    for(int offset = 1761; offset < 1765; ++offset) {
      aacData[offset] = 0;
    }
    ByteVectorStream aacStream(withMvhdVersion1(aacData, 1489, 1497));
    MP4::File aacFile(&aacStream);
    CPPUNIT_ASSERT(aacFile.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3707, aacFile.audioProperties()->lengthInMilliseconds());

    // Fragmented, mvhd has no duration either, it is taken from mvex/mehd.
    ByteVector fmp4Data = PlainFile(TEST_FILE_PATH_C("fmp4.m4a")).readAll();
    CPPUNIT_ASSERT_EQUAL(ByteVector("mvhd"), fmp4Data.mid(36, 4));
    ByteVectorStream fmp4Stream(withMvhdVersion1(fmp4Data, 24, 32));
    MP4::File fmp4File(&fmp4Stream);
    CPPUNIT_ASSERT(fmp4File.audioProperties());
    CPPUNIT_ASSERT_EQUAL(5000, fmp4File.audioProperties()->lengthInMilliseconds());
  }

  void testOutOfRangeSampleRate()
  {
    // A sample rate above INT_MAX in the sample entry must not wrap to a
    // negative int sample rate, for any of the codec layouts that read it.
    const struct {
      const char *fileName;
      const char *codecId;
      int codecIdOffset;
      int sampleRateOffset;
    } cases[] = {
      // AAC ('mp4a'), ALAC ('alac') and AC-3 ('ac-3') sample entries.
      {"has-tags.m4a", "mp4a", 1890, 1916},
      {"empty_alac.m4a", "alac", 410, 474},
      {"ac3.m4a", "ac-3", 16857, 16883}
    };
    for(const auto &testCase : cases) {
      ByteVector data = PlainFile(TEST_FILE_PATH_C(testCase.fileName)).readAll();
      CPPUNIT_ASSERT_EQUAL(ByteVector(testCase.codecId),
                           data.mid(testCase.codecIdOffset, 4));
      for(int offset = testCase.sampleRateOffset;
          offset < testCase.sampleRateOffset + 4; ++offset)
        data[offset] = static_cast<char>(0xff);
      ByteVectorStream stream(data);
      MP4::File f(&stream);
      CPPUNIT_ASSERT(f.audioProperties());
      CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->sampleRate());
    }
  }

  void testPropertiesAACWithoutBitrate()
  {
    ByteVector aacData = PlainFile(TEST_FILE_PATH_C("has-tags.m4a")).readAll();
    CPPUNIT_ASSERT_GREATER(1960U, aacData.size());
    CPPUNIT_ASSERT_EQUAL(ByteVector("mp4a"), aacData.mid(1890, 4));
    // Set the bitrate to zero
    for (int offset = 1956; offset < 1960; ++offset) {
      aacData[offset] = 0;
    }
    ByteVectorStream aacStream(aacData);
    MP4::File f(&aacStream);
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3708, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::AAC, f.audioProperties()->codec());
  }

  void testPropertiesALAC()
  {
    MP4::File f(TEST_FILE_PATH_C("empty_alac.m4a"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3705, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::ALAC, f.audioProperties()->codec());
  }

  void testPropertiesALACWithoutBitrate()
  {
    ByteVector alacData = PlainFile(TEST_FILE_PATH_C("empty_alac.m4a")).readAll();
    CPPUNIT_ASSERT_GREATER(474U, alacData.size());
    CPPUNIT_ASSERT_EQUAL(ByteVector("alac"), alacData.mid(446, 4));
    // Set the bitrate to zero
    for (int offset = 470; offset < 474; ++offset) {
      alacData[offset] = 0;
    }
    ByteVectorStream alacStream(alacData);
    MP4::File f(&alacStream);
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3705, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::ALAC, f.audioProperties()->codec());
  }

  void testPropertiesAACWithoutLength()
  {
    ByteVector m4aData = PlainFile(TEST_FILE_PATH_C("no-tags.m4a")).readAll();
    CPPUNIT_ASSERT_EQUAL(2898U, m4aData.size());
    CPPUNIT_ASSERT_EQUAL(ByteVector("mdhd"), m4aData.mid(1749, 4));
    // Set the length to zero
    for (int offset = 1769; offset < 1773; ++offset) {
      m4aData[offset] = 0;
    }
    ByteVectorStream m4aStream(m4aData);
    MP4::File f(&m4aStream);
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(3707, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(3, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::AAC, f.audioProperties()->codec());
  }

  void testPropertiesAC3()
  {
    MP4::File f(TEST_FILE_PATH_C("ac3.m4a"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(48000, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT(f.audioProperties()->bitrate() > 0);
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::AC3, f.audioProperties()->codec());
    CPPUNIT_ASSERT_EQUAL(String("ac-3"), f.audioProperties()->codecId());
  }

  void testPropertiesEAC3()
  {
    MP4::File f(TEST_FILE_PATH_C("eac3.m4a"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(48000, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(128, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::EAC3, f.audioProperties()->codec());
    CPPUNIT_ASSERT_EQUAL(String("ec-3"), f.audioProperties()->codecId());
  }

  void testPropertiesFLAC()
  {
    MP4::File f(TEST_FILE_PATH_C("flac.m4a"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(48000, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT(f.audioProperties()->bitrate() > 0);
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::FLAC, f.audioProperties()->codec());
    CPPUNIT_ASSERT_EQUAL(String("fLaC"), f.audioProperties()->codecId());
  }

  void testPropertiesFLACHighResolution()
  {
    // The AudioSampleEntry sample rate field cannot hold rates above 65535 Hz,
    // so the exact values must come from the FLAC STREAMINFO in the 'dfLa' box.
    MP4::File f(TEST_FILE_PATH_C("flac96.m4a"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(96000, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(24, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT(f.audioProperties()->bitrate() > 0);
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::FLAC, f.audioProperties()->codec());
    CPPUNIT_ASSERT_EQUAL(String("fLaC"), f.audioProperties()->codecId());
  }

  void testPropertiesOpus()
  {
    MP4::File f(TEST_FILE_PATH_C("opus.m4a"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(48000, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT(f.audioProperties()->bitrate() > 0);
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::Opus, f.audioProperties()->codec());
    CPPUNIT_ASSERT_EQUAL(String("Opus"), f.audioProperties()->codecId());
  }

  void testPropertiesM4V()
  {
    MP4::File f(TEST_FILE_PATH_C("blank_video.m4v"));
    CPPUNIT_ASSERT(f.audioProperties());
    CPPUNIT_ASSERT_EQUAL(0, f.audioProperties()->lengthInSeconds());
    CPPUNIT_ASSERT_EQUAL(975, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(96, f.audioProperties()->bitrate());
    CPPUNIT_ASSERT_EQUAL(2, f.audioProperties()->channels());
    CPPUNIT_ASSERT_EQUAL(44100, f.audioProperties()->sampleRate());
    CPPUNIT_ASSERT_EQUAL(16, f.audioProperties()->bitsPerSample());
    CPPUNIT_ASSERT_EQUAL(false, f.audioProperties()->isEncrypted());
    CPPUNIT_ASSERT_EQUAL(MP4::Properties::AAC, f.audioProperties()->codec());
  }

  void testCheckValid()
  {
    MP4::File f(TEST_FILE_PATH_C("empty.aiff"));
    CPPUNIT_ASSERT(!f.isValid());
    CPPUNIT_ASSERT(f.properties().isEmpty());
    f.removeUnsupportedProperties(StringList("TITLE"));
    const PropertyMap props({{"TITLE", StringList("Test")}});
    CPPUNIT_ASSERT(props == f.setProperties(props));
  }

  // The user data list can be terminated by a 32-bit zero, see "User Data
  // Atoms" in the QuickTime File Format Specification.
  void testUserDataTerminator()
  {
    const auto atom = [](const char *name, const ByteVector &content) {
      return ByteVector::fromUInt(content.size() + 8) + ByteVector(name) + content;
    };
    const ByteVector terminator(4, '\0');
    const ByteVector data = PlainFile(TEST_FILE_PATH_C("no-tags.m4a")).readAll();
    // ftyp, mdat, mdat | moov: mvhd, iods, trak, empty udta | free
    CPPUNIT_ASSERT_EQUAL(ByteVector("\0\0\x05\x08moov", 8), data.mid(1497, 8));
    CPPUNIT_ASSERT_EQUAL(ByteVector("\0\0\0\x08udta", 8), data.mid(2777, 8));
    const int trak = data.find("trak") - 4;
    const ByteVector trackUdta =
      atom("udta", atom("name", ByteVector("Track")) + terminator);
    const ByteVector moov = atom("moov", data.mid(1505, trak - 1505) +
      atom("trak", data.mid(trak + 8, 2777 - trak - 8) + trackUdta) +
      atom("udta", terminator));

    for(const bool atEnd : {false, true}) {
      ByteVectorStream stream(data.mid(0, 1497) + moov +
                              (atEnd ? ByteVector() : data.mid(2785)));
      {
        MP4::File f(&stream);
        CPPUNIT_ASSERT(f.isValid());
        CPPUNIT_ASSERT_EQUAL(3708, f.audioProperties()->lengthInMilliseconds());
        const MP4::Atoms atoms(&f);
        CPPUNIT_ASSERT(atoms.find("moov", "trak", "udta", "name"));
        CPPUNIT_ASSERT(atoms.find("moov", "udta"));
        f.tag()->setTitle("Title");
        CPPUNIT_ASSERT(f.save());
      }
      stream.seek(0);
      {
        MP4::File f(&stream);
        CPPUNIT_ASSERT(f.isValid());
        CPPUNIT_ASSERT_EQUAL(String("Title"), f.tag()->title());
        CPPUNIT_ASSERT_EQUAL(3708, f.audioProperties()->lengthInMilliseconds());
      }
    }
  }

  void testChildAtomExceedingParent()
  {
    const auto atom = [](const ByteVector &name, const ByteVector &payload) {
      return ByteVector::fromUInt(8 + payload.size()) + name + payload;
    };
    const ByteVector data = atom("data",
      ByteVector::fromUInt(1) + ByteVector::fromUInt(0) + ByteVector("OldTitle"));
    const ByteVector ilst = atom("ilst", atom(ByteVector("\xa9nam", 4), data));
    const ByteVector hdlr = atom("hdlr",
      ByteVector(8, '\0') + ByteVector("mdir") + ByteVector(12, '\0'));
    const ByteVector mdat = atom("mdat", ByteVector("AUDIOSENTINEL"));
    const auto build = [&atom, &hdlr, &mdat](const ByteVector &ilstAtom) {
      const ByteVector meta = atom("meta", ByteVector(4, '\0') + hdlr + ilstAtom);
      return atom("ftyp", ByteVector("M4A \x00\x00\x00\x00M4A mp42", 16)) +
             atom("moov", atom("udta", meta)) + mdat;
    };

    {
      ByteVectorStream stream(build(ilst));
      MP4::File f(&stream);
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(String("OldTitle"), f.tag()->title());
    }

    // An ilst atom whose declared size extends past its parent atoms and
    // over the following mdat must be rejected.  Otherwise saving the tag
    // would replace the mdat atom and destroy the audio data.
    const ByteVector oversizedIlst =
      ByteVector::fromUInt(ilst.size() + mdat.size()) + ilst.mid(4);
    {
      ByteVectorStream stream(build(oversizedIlst));
      MP4::File f(&stream);
      CPPUNIT_ASSERT(!f.isValid());
    }
  }

  void testHasTag()
  {
    {
      MP4::File f(TEST_FILE_PATH_C("has-tags.m4a"));
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(f.hasMP4Tag());
    }

    ScopedFileCopy copy("no-tags", ".m4a");

    {
      MP4::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(!f.hasMP4Tag());
      f.tag()->setTitle("TITLE");
      f.save();
    }
    {
      MP4::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(f.hasMP4Tag());
    }
  }

  void testIsEmpty()
  {
    MP4::Tag t1;
    CPPUNIT_ASSERT(t1.isEmpty());
    t1.setArtist("Foo");
    CPPUNIT_ASSERT(!t1.isEmpty());

    MP4::Tag t2;
    t2.setItem("foo", "bar");
    CPPUNIT_ASSERT(!t2.isEmpty());
  }

  void testUpdateStco()
  {
    ScopedFileCopy copy("no-tags", ".3g2");
    string filename = copy.fileName();

    ByteVectorList data1;

    {
      MP4::File f(filename.c_str());
      f.tag()->setArtist(ByteVector(3000, 'x'));

      MP4::Atoms a(&f);
      MP4::Atom *stco = a.find("moov")->findall("stco", true)[0];
      f.seek(stco->offset() + 12);
      ByteVector data = f.readBlock(stco->length() - 12);
      unsigned int count = data.mid(0, 4).toUInt();
      int pos = 4;
      while (count--) {
        unsigned int offset = data.mid(pos, 4).toUInt();
        f.seek(offset);
        data1.append(f.readBlock(20));
        pos += 4;
      }

      f.save();
    }

    {
      MP4::File f(filename.c_str());

      MP4::Atoms a(&f);
      MP4::Atom *stco = a.find("moov")->findall("stco", true)[0];
      f.seek(stco->offset() + 12);
      ByteVector data = f.readBlock(stco->length() - 12);
      unsigned int count = data.mid(0, 4).toUInt();
      int pos = 4, i = 0;
      while (count--) {
        unsigned int offset = data.mid(pos, 4).toUInt();
        f.seek(offset);
        CPPUNIT_ASSERT_EQUAL(data1[i], f.readBlock(20));
        pos += 4;
        i++;
      }
    }
  }

  void testFreeForm()
  {
    ScopedFileCopy copy("has-tags", ".m4a");
    string filename = copy.fileName();

    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.tag()->contains("----:com.apple.iTunes:iTunNORM"));
      f.tag()->setItem("----:org.kde.TagLib:Foo", StringList("Bar"));
      PropertyMap properties = f.properties();
      properties["COMMENT:SAMPLE"] = StringList("Baz");
      CPPUNIT_ASSERT(f.setProperties(properties).isEmpty());
      f.save();
    }
    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.tag()->contains("----:org.kde.TagLib:Foo"));
      CPPUNIT_ASSERT_EQUAL(String("Bar"),
                           f.tag()->item("----:org.kde.TagLib:Foo").toStringList().front());
      CPPUNIT_ASSERT_EQUAL(StringList("Baz"), f.properties()["COMMENT:SAMPLE"]);
      f.save();
    }
  }

  void testSaveExisingWhenIlstIsLast()
  {
    ScopedFileCopy copy("ilst-is-last", ".m4a");
    string filename = copy.fileName();

    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT_EQUAL(String("82,164"),
        f.tag()->item("----:com.apple.iTunes:replaygain_track_minmax").toStringList().front());
      CPPUNIT_ASSERT_EQUAL(String("Pearl Jam"), f.tag()->artist());
      f.tag()->setComment("foo");
      f.save();
    }
    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT_EQUAL(String("82,164"),
                           f.tag()->item("----:com.apple.iTunes:replaygain_track_minmax").toStringList().front());
      CPPUNIT_ASSERT_EQUAL(String("Pearl Jam"), f.tag()->artist());
      CPPUNIT_ASSERT_EQUAL(String("foo"), f.tag()->comment());
    }
  }

  void test64BitAtom()
  {
    ScopedFileCopy copy("64bit", ".mp4");
    string filename = copy.fileName();

    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT_EQUAL(true, f.tag()->itemMap()["cpil"].toBool());

      MP4::Atoms atoms(&f);
      MP4::Atom *moov = atoms.atoms()[0];
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(85), moov->length());

      f.tag()->setItem("pgap", true);
      f.save();
    }
    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT_EQUAL(true, f.tag()->item("cpil").toBool());
      CPPUNIT_ASSERT_EQUAL(true, f.tag()->item("pgap").toBool());

      MP4::Atoms atoms(&f);
      MP4::Atom *moov = atoms.atoms()[0];
      // original size + 'pgap' size + padding
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(85 + 25 + 974), moov->length());
    }
  }

  // no-tags.m4a with the moov atom (and its empty udta atom, unless it is
  // removed) rewritten with a 64-bit size. The mdat atoms come before moov,
  // so no chunk offsets have to be adjusted.
  static ByteVector noTagsWith64BitMoov(bool removeUdta)
  {
    const ByteVector data = PlainFile(TEST_FILE_PATH_C("no-tags.m4a")).readAll();
    CPPUNIT_ASSERT_EQUAL(2898U, data.size());
    CPPUNIT_ASSERT_EQUAL(ByteVector("\0\0\x05\x08moov", 8), data.mid(1497, 8));
    CPPUNIT_ASSERT_EQUAL(ByteVector("\0\0\0\x08udta", 8), data.mid(2777, 8));
    const ByteVector moovContent = data.mid(1505, 2777 - 1505);
    const ByteVector udta = removeUdta ? ByteVector()
      : ByteVector::fromUInt(1) + ByteVector("udta") + ByteVector::fromLongLong(16);
    return data.mid(0, 1497) + ByteVector::fromUInt(1) + ByteVector("moov") +
      ByteVector::fromLongLong(16 + moovContent.size() + udta.size()) +
      moovContent + udta + data.mid(2785);
  }

  void testSaveNewWith64BitParents()
  {
    for(bool removeUdta : {false, true}) {
      ByteVectorStream stream(noTagsWith64BitMoov(removeUdta));
      {
        MP4::File f(&stream);
        CPPUNIT_ASSERT(f.isValid());
        CPPUNIT_ASSERT(!f.hasMP4Tag());
        f.tag()->setTitle("Title");
        CPPUNIT_ASSERT(f.save());
      }
      stream.seek(0);
      {
        MP4::File f(&stream);
        CPPUNIT_ASSERT(f.isValid());
        CPPUNIT_ASSERT_EQUAL(String("Title"), f.tag()->title());
        CPPUNIT_ASSERT_EQUAL(3708, f.audioProperties()->lengthInMilliseconds());

        MP4::Atoms atoms(&f);
        CPPUNIT_ASSERT(atoms.find("moov", "udta", "meta", "ilst"));
        CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(1497),
                             atoms.find("moov")->offset());
        CPPUNIT_ASSERT_EQUAL(f.length() - 1497 - 113,
                             atoms.find("moov")->length());
      }
    }
  }

  void testChapterListWriteWith64BitParents()
  {
    for(bool removeUdta : {false, true}) {
      ByteVectorStream stream(noTagsWith64BitMoov(removeUdta));
      {
        MP4::File f(&stream);
        CPPUNIT_ASSERT(f.isValid());
        f.setNeroChapters(MP4::ChapterList{
          MP4::Chapter("Introduction", 0),
          MP4::Chapter("Conclusion", 60000LL)
        });
        CPPUNIT_ASSERT(f.save());
      }
      stream.seek(0);
      {
        MP4::File f(&stream);
        CPPUNIT_ASSERT(f.isValid());
        CPPUNIT_ASSERT_EQUAL(3708, f.audioProperties()->lengthInMilliseconds());
        const MP4::ChapterList chapters = f.neroChapters();
        CPPUNIT_ASSERT_EQUAL(2U, chapters.size());
        CPPUNIT_ASSERT_EQUAL(String("Conclusion"), chapters[1].title());
      }
    }
  }

  void testGnre()
  {
    MP4::File f(TEST_FILE_PATH_C("gnre.m4a"));
    CPPUNIT_ASSERT_EQUAL(TagLib::String("Ska"), f.tag()->genre());
  }

  void testCovrRead()
  {
    MP4::File f(TEST_FILE_PATH_C("has-tags.m4a"));
    CPPUNIT_ASSERT(f.tag()->contains("covr"));
    MP4::CoverArtList l = f.tag()->item("covr").toCoverArtList();
    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(2), l.size());
    CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::PNG, l[0].format());
    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(79), l[0].data().size());
    CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::JPEG, l[1].format());
    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(287), l[1].data().size());
  }

  void testCovrWrite()
  {
    ScopedFileCopy copy("has-tags", ".m4a");
    string filename = copy.fileName();

    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.tag()->contains("covr"));
      MP4::CoverArtList l = f.tag()->item("covr").toCoverArtList();
      l.append(MP4::CoverArt(MP4::CoverArt::PNG, "foo"));
      f.tag()->setItem("covr", l);
      f.save();
    }
    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.tag()->contains("covr"));
      MP4::CoverArtList l = f.tag()->item("covr").toCoverArtList();
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(3), l.size());
      CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::PNG, l[0].format());
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(79), l[0].data().size());
      CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::JPEG, l[1].format());
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(287), l[1].data().size());
      CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::PNG, l[2].format());
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(3), l[2].data().size());
    }
  }

  void testCovrRead2()
  {
    MP4::File f(TEST_FILE_PATH_C("covr-junk.m4a"));
    CPPUNIT_ASSERT(f.tag()->contains("covr"));
    MP4::CoverArtList l = f.tag()->item("covr").toCoverArtList();
    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(2), l.size());
    CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::PNG, l[0].format());
    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(79), l[0].data().size());
    CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::JPEG, l[1].format());
    CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(287), l[1].data().size());
  }

  void testProperties()
  {
    MP4::File f(TEST_FILE_PATH_C("has-tags.m4a"));

    PropertyMap tags = f.properties();

    CPPUNIT_ASSERT_EQUAL(StringList("Test Artist"), tags["ARTIST"]);

    tags["TRACKNUMBER"] = StringList("2/4");
    tags["DISCNUMBER"] = StringList("3/5");
    tags["BPM"] = StringList("123");
    tags["ARTIST"] = StringList("Foo Bar");
    tags["COMPILATION"] = StringList("1");
    tags["REMIXEDBY"] = StringList("Remixed by");
    f.setProperties(tags);

    tags = f.properties();

    CPPUNIT_ASSERT(f.tag()->contains("trkn"));
    CPPUNIT_ASSERT_EQUAL(2, f.tag()->item("trkn").toIntPair().first);
    CPPUNIT_ASSERT_EQUAL(4, f.tag()->item("trkn").toIntPair().second);
    CPPUNIT_ASSERT_EQUAL(StringList("2/4"), tags["TRACKNUMBER"]);

    CPPUNIT_ASSERT(f.tag()->contains("disk"));
    CPPUNIT_ASSERT_EQUAL(3, f.tag()->item("disk").toIntPair().first);
    CPPUNIT_ASSERT_EQUAL(5, f.tag()->item("disk").toIntPair().second);
    CPPUNIT_ASSERT_EQUAL(StringList("3/5"), tags["DISCNUMBER"]);

    CPPUNIT_ASSERT(f.tag()->contains("tmpo"));
    CPPUNIT_ASSERT_EQUAL(123, f.tag()->item("tmpo").toInt());
    CPPUNIT_ASSERT_EQUAL(StringList("123"), tags["BPM"]);

    tags["RATING"] = StringList("80");
    f.setProperties(tags);

    tags = f.properties();

    CPPUNIT_ASSERT(f.tag()->contains("rate"));
    CPPUNIT_ASSERT_EQUAL(StringList("80"), tags["RATING"]);

    CPPUNIT_ASSERT(f.tag()->contains("\251ART"));
    CPPUNIT_ASSERT_EQUAL(StringList("Foo Bar"), f.tag()->item("\251ART").toStringList());
    CPPUNIT_ASSERT_EQUAL(StringList("Foo Bar"), tags["ARTIST"]);

    CPPUNIT_ASSERT(f.tag()->contains("cpil"));
    CPPUNIT_ASSERT_EQUAL(true, f.tag()->item("cpil").toBool());
    CPPUNIT_ASSERT_EQUAL(StringList("1"), tags["COMPILATION"]);

    CPPUNIT_ASSERT(f.tag()->contains("----:com.apple.iTunes:REMIXEDBY"));
    CPPUNIT_ASSERT_EQUAL(StringList("Remixed by"),
      f.tag()->item("----:com.apple.iTunes:REMIXEDBY").toStringList());
    CPPUNIT_ASSERT_EQUAL(StringList("Remixed by"), tags["REMIXEDBY"]);

    tags["COMPILATION"] = StringList("0");
    f.setProperties(tags);

    tags = f.properties();

    CPPUNIT_ASSERT(f.tag()->contains("cpil"));
    CPPUNIT_ASSERT_EQUAL(false, f.tag()->item("cpil").toBool());
    CPPUNIT_ASSERT_EQUAL(StringList("0"), tags["COMPILATION"]);

    // Empty properties do not result in access violations
    // when converting integers
    tags["TRACKNUMBER"] = StringList();
    tags["DISCNUMBER"] = StringList();
    tags["BPM"] = StringList();
    tags["COMPILATION"] = StringList();
    f.setProperties(tags);
  }

  void testPropertiesAllSupported()
  {
    PropertyMap tags;
    tags["ALBUM"] = StringList("Album");
    tags["ALBUMARTIST"] = StringList("Album Artist");
    tags["ALBUMARTISTSORT"] = StringList("Album Artist Sort");
    tags["ALBUMSORT"] = StringList("Album Sort");
    tags["ARTIST"] = StringList("Artist");
    tags["ARTISTS"] = StringList("Artists");
    tags["ARTISTSORT"] = StringList("Artist Sort");
    tags["ASIN"] = StringList("ASIN");
    tags["BARCODE"] = StringList("Barcode");
    tags["BPM"] = StringList("123");
    tags["CATALOGNUMBER"] = StringList("Catalog Number");
    tags["COMMENT"] = StringList("Comment");
    tags["COMPILATION"] = StringList("1");
    tags["COMPOSER"] = StringList("Composer");
    tags["COMPOSERSORT"] = StringList("Composer Sort");
    tags["CONDUCTOR"] = StringList("Conductor");
    tags["COPYRIGHT"] = StringList("2021 Copyright");
    tags["DATE"] = StringList("2021-01-03 12:29:23");
    tags["DISCNUMBER"] = StringList("3/5");
    tags["DISCSUBTITLE"] = StringList("Disc Subtitle");
    tags["DJMIXER"] = StringList("DJ Mixer");
    tags["ENCODEDBY"] = StringList("Encoded by");
    tags["ENCODING"] = StringList("Encoding");
    tags["ENGINEER"] = StringList("Engineer");
    tags["GAPLESSPLAYBACK"] = StringList("1");
    tags["GENRE"] = StringList("Genre");
    tags["GROUPING"] = StringList("Grouping");
    tags["ISRC"] = StringList("UKAAA0500001");
    tags["LABEL"] = StringList("Label");
    tags["LANGUAGE"] = StringList("eng");
    tags["LICENSE"] = StringList("License");
    tags["LYRICIST"] = StringList("Lyricist");
    tags["LYRICS"] = StringList("Lyrics");
    tags["MEDIA"] = StringList("Media");
    tags["MIXER"] = StringList("Mixer");
    tags["MOOD"] = StringList("Mood");
    tags["MOVEMENTCOUNT"] = StringList("3");
    tags["MOVEMENTNAME"] = StringList("Movement Name");
    tags["MOVEMENTNUMBER"] = StringList("2");
    tags["MUSICBRAINZ_ALBUMARTISTID"] = StringList("MusicBrainz_AlbumartistID");
    tags["MUSICBRAINZ_ALBUMID"] = StringList("MusicBrainz_AlbumID");
    tags["MUSICBRAINZ_ARTISTID"] = StringList("MusicBrainz_ArtistID");
    tags["MUSICBRAINZ_RELEASEGROUPID"] = StringList("MusicBrainz_ReleasegroupID");
    tags["MUSICBRAINZ_RELEASETRACKID"] = StringList("MusicBrainz_ReleasetrackID");
    tags["MUSICBRAINZ_TRACKID"] = StringList("MusicBrainz_TrackID");
    tags["MUSICBRAINZ_WORKID"] = StringList("MusicBrainz_WorkID");
    tags["ORIGINALDATE"] = StringList("2021-01-03 13:52:19");
    tags["OWNER"] = StringList("Owner");
    tags["PODCAST"] = StringList("1");
    tags["PODCASTCATEGORY"] = StringList("Podcast Category");
    tags["PODCASTDESC"] = StringList("Podcast Description");
    tags["PODCASTID"] = StringList("Podcast ID");
    tags["PODCASTURL"] = StringList("Podcast URL");
    tags["PRODUCER"] = StringList("Producer");
    tags["RELEASECOUNTRY"] = StringList("Release Country");
    tags["RELEASESTATUS"] = StringList("Release Status");
    tags["RELEASETYPE"] = StringList("Release Type");
    tags["REMIXER"] = StringList("Remixer");
    tags["SCRIPT"] = StringList("Script");
    tags["SHOWSORT"] = StringList("Show Sort");
    tags["SHOWWORKMOVEMENT"] = StringList("1");
    tags["SUBTITLE"] = StringList("Subtitle");
    tags["TITLE"] = StringList("Title");
    tags["TITLESORT"] = StringList("Title Sort");
    tags["TRACKNUMBER"] = StringList("2/4");
    tags["TVEPISODE"] = StringList("3");
    tags["TVEPISODEID"] = StringList("TV Episode ID");
    tags["TVNETWORK"] = StringList("TV Network");
    tags["TVSEASON"] = StringList("2");
    tags["TVSHOW"] = StringList("TV Show");
    tags["WORK"] = StringList("Work");

    ScopedFileCopy copy("no-tags", ".m4a");
    {
      MP4::File f(copy.fileName().c_str());
      PropertyMap properties = f.properties();
      CPPUNIT_ASSERT(properties.isEmpty());
      f.setProperties(tags);
      f.save();
    }
    {
      const MP4::File f(copy.fileName().c_str());
      PropertyMap properties = f.properties();
      if (tags != properties) {
        CPPUNIT_ASSERT_EQUAL(tags.toString(), properties.toString());
      }
      CPPUNIT_ASSERT(tags == properties);
    }
  }

  void testPropertiesMovement()
  {
    MP4::File f(TEST_FILE_PATH_C("has-tags.m4a"));

    PropertyMap tags = f.properties();

    tags["WORK"] = StringList("Foo");
    tags["MOVEMENTNAME"] = StringList("Bar");
    tags["MOVEMENTNUMBER"] = StringList("2");
    tags["MOVEMENTCOUNT"] = StringList("3");
    tags["SHOWWORKMOVEMENT"] = StringList("1");
    f.setProperties(tags);

    tags = f.properties();

    CPPUNIT_ASSERT(f.tag()->contains("\251wrk"));
    CPPUNIT_ASSERT_EQUAL(StringList("Foo"), f.tag()->item("\251wrk").toStringList());
    CPPUNIT_ASSERT_EQUAL(StringList("Foo"), tags["WORK"]);

    CPPUNIT_ASSERT(f.tag()->contains("\251mvn"));
    CPPUNIT_ASSERT_EQUAL(StringList("Bar"), f.tag()->item("\251mvn").toStringList());
    CPPUNIT_ASSERT_EQUAL(StringList("Bar"), tags["MOVEMENTNAME"]);

    CPPUNIT_ASSERT(f.tag()->contains("\251mvi"));
    CPPUNIT_ASSERT_EQUAL(2, f.tag()->item("\251mvi").toInt());
    CPPUNIT_ASSERT_EQUAL(StringList("2"), tags["MOVEMENTNUMBER"]);

    CPPUNIT_ASSERT(f.tag()->contains("\251mvc"));
    CPPUNIT_ASSERT_EQUAL(3, f.tag()->item("\251mvc").toInt());
    CPPUNIT_ASSERT_EQUAL(StringList("3"), tags["MOVEMENTCOUNT"]);

    CPPUNIT_ASSERT(f.tag()->contains("shwm"));
    CPPUNIT_ASSERT_EQUAL(true, f.tag()->item("shwm").toBool());
    CPPUNIT_ASSERT_EQUAL(StringList("1"), tags["SHOWWORKMOVEMENT"]);

    tags["SHOWWORKMOVEMENT"] = StringList("0");
    f.setProperties(tags);

    tags = f.properties();

    CPPUNIT_ASSERT(f.tag()->contains("shwm"));
    CPPUNIT_ASSERT_EQUAL(false, f.tag()->item("shwm").toBool());
    CPPUNIT_ASSERT_EQUAL(StringList("0"), tags["SHOWWORKMOVEMENT"]);

    tags["WORK"] = StringList();
    tags["MOVEMENTNAME"] = StringList();
    tags["MOVEMENTNUMBER"] = StringList();
    tags["MOVEMENTCOUNT"] = StringList();
    tags["SHOWWORKMOVEMENT"] = StringList();
    f.setProperties(tags);
  }

  void testFuzzedFile()
  {
    MP4::File f(TEST_FILE_PATH_C("infloop.m4a"));
    CPPUNIT_ASSERT(f.isValid());
  }

  void testRepeatedSave()
  {
    ScopedFileCopy copy("no-tags", ".m4a");

    MP4::File f(copy.fileName().c_str());
    f.tag()->setTitle("0123456789");
    f.save();
    f.save();
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(2862), f.find("0123456789"));
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(-1), f.find("0123456789", 2863));
  }

  void testWithZeroLengthAtom()
  {
    MP4::File f(TEST_FILE_PATH_C("zero-length-mdat.m4a"));
    CPPUNIT_ASSERT(f.isValid());
    CPPUNIT_ASSERT_EQUAL(1115, f.audioProperties()->lengthInMilliseconds());
    CPPUNIT_ASSERT_EQUAL(22050, f.audioProperties()->sampleRate());
  }

  void testEmptyValuesRemoveItems()
  {
    const MP4::File f(TEST_FILE_PATH_C("has-tags.m4a"));
    MP4::Tag *tag = f.tag();
    const String testTitle("Title");
    const String testArtist("Artist");
    const String testAlbum("Album");
    const String testComment("Comment");
    const String testGenre("Genre");
    const String nullString;
    constexpr unsigned int testYear = 2020;
    constexpr unsigned int testTrack = 1;
    constexpr unsigned int zeroUInt = 0;

    tag->setTitle(testTitle);
    CPPUNIT_ASSERT_EQUAL(testTitle, tag->title());
    CPPUNIT_ASSERT(tag->contains("\251nam"));
    tag->setArtist(testArtist);
    CPPUNIT_ASSERT_EQUAL(testArtist, tag->artist());
    CPPUNIT_ASSERT(tag->contains("\251ART"));
    tag->setAlbum(testAlbum);
    CPPUNIT_ASSERT_EQUAL(testAlbum, tag->album());
    CPPUNIT_ASSERT(tag->contains("\251alb"));
    tag->setComment(testComment);
    CPPUNIT_ASSERT_EQUAL(testComment, tag->comment());
    CPPUNIT_ASSERT(tag->contains("\251cmt"));
    tag->setGenre(testGenre);
    CPPUNIT_ASSERT_EQUAL(testGenre, tag->genre());
    CPPUNIT_ASSERT(tag->contains("\251gen"));
    tag->setYear(testYear);
    CPPUNIT_ASSERT_EQUAL(testYear, tag->year());
    CPPUNIT_ASSERT(tag->contains("\251day"));
    tag->setTrack(testTrack);
    CPPUNIT_ASSERT_EQUAL(testTrack, tag->track());
    CPPUNIT_ASSERT(tag->contains("trkn"));

    tag->setTitle(nullString);
    CPPUNIT_ASSERT_EQUAL(nullString, tag->title());
    CPPUNIT_ASSERT(!tag->contains("\251nam"));
    tag->setArtist(nullString);
    CPPUNIT_ASSERT_EQUAL(nullString, tag->artist());
    CPPUNIT_ASSERT(!tag->contains("\251ART"));
    tag->setAlbum(nullString);
    CPPUNIT_ASSERT_EQUAL(nullString, tag->album());
    CPPUNIT_ASSERT(!tag->contains("\251alb"));
    tag->setComment(nullString);
    CPPUNIT_ASSERT_EQUAL(nullString, tag->comment());
    CPPUNIT_ASSERT(!tag->contains("\251cmt"));
    tag->setGenre(nullString);
    CPPUNIT_ASSERT_EQUAL(nullString, tag->genre());
    CPPUNIT_ASSERT(!tag->contains("\251gen"));
    tag->setYear(zeroUInt);
    CPPUNIT_ASSERT_EQUAL(zeroUInt, tag->year());
    CPPUNIT_ASSERT(!tag->contains("\251day"));
    tag->setTrack(zeroUInt);
    CPPUNIT_ASSERT_EQUAL(zeroUInt, tag->track());
    CPPUNIT_ASSERT(!tag->contains("trkn"));
  }

  void testRemoveMetadata()
  {
    ScopedFileCopy copy("no-tags", ".m4a");

    {
      MP4::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(!f.hasMP4Tag());
      MP4::Tag *tag = f.tag();
      CPPUNIT_ASSERT(tag->isEmpty());
      tag->setTitle("TITLE");
      f.save();
    }
    {
      MP4::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(f.hasMP4Tag());
      CPPUNIT_ASSERT(!f.tag()->isEmpty());
      f.strip();
    }
    {
      MP4::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(!f.hasMP4Tag());
      CPPUNIT_ASSERT(f.tag()->isEmpty());
      CPPUNIT_ASSERT(fileEqual(
        copy.fileName(),
        testFilePath("no-tags.m4a")));
    }
  }

  void testKeyedMetadata()
  {
    // FFmpeg -movflags +use_metadata_tags, with title, com.apple.quicktime.artist,
    // album and a private session_id key.
    MP4::File f(TEST_FILE_PATH_C("keyed.m4a"));
    CPPUNIT_ASSERT(f.isValid());
    CPPUNIT_ASSERT_EQUAL(String("Call 17"), f.tag()->title());
    CPPUNIT_ASSERT_EQUAL(String("Test caller"), f.tag()->artist());
    CPPUNIT_ASSERT_EQUAL(String("Support calls"), f.tag()->album());
    CPPUNIT_ASSERT_EQUAL(StringList("Test caller"), f.properties()["ARTIST"]);
  }

  void testKeyedMetadataSave()
  {
    const ByteVector original = PlainFile(TEST_FILE_PATH_C("keyed.m4a")).readAll();
    ByteVectorStream stream(original);
    MP4::File f(&stream);
    CPPUNIT_ASSERT(f.save());
    CPPUNIT_ASSERT_EQUAL(original, *stream.data());

    const String title("Réunion", String::UTF8);
    f.tag()->setTitle(title);
    f.tag()->setArtist("Another caller");
    f.tag()->setAlbum("");
    CPPUNIT_ASSERT(f.save());
    {
      MP4::File reopened(&stream);
      CPPUNIT_ASSERT_EQUAL(title, reopened.tag()->title());
      CPPUNIT_ASSERT_EQUAL(String("Another caller"), reopened.tag()->artist());
      CPPUNIT_ASSERT(reopened.tag()->album().isEmpty());
    }
    f.tag()->setAlbum("Restored album");
    CPPUNIT_ASSERT(f.save());
    MP4::File reopened(&stream);
    CPPUNIT_ASSERT_EQUAL(String("Restored album"), reopened.tag()->album());
    CPPUNIT_ASSERT(stream.data()->find("session_id") >= 0);
    CPPUNIT_ASSERT(stream.data()->find("case-17") >= 0);
    const ByteVector saved = *stream.data();
    f.tag()->setItem("stik", MP4::Item(static_cast<unsigned char>(1)));
    CPPUNIT_ASSERT(f.save());
    CPPUNIT_ASSERT_EQUAL(saved, *stream.data());
    f.tag()->setComment("Recorded meeting");
    f.tag()->setGenre("Speech");
    f.tag()->setYear(2026);
    CPPUNIT_ASSERT(f.save());
    MP4::File updated(&stream);
    CPPUNIT_ASSERT_EQUAL(String("Recorded meeting"), updated.tag()->comment());
    CPPUNIT_ASSERT_EQUAL(String("Speech"), updated.tag()->genre());
    CPPUNIT_ASSERT_EQUAL(2026U, updated.tag()->year());
    CPPUNIT_ASSERT_EQUAL(0U, updated.tag()->track());
    CPPUNIT_ASSERT(stream.data()->find("case-17") >= 0);
  }

  void testKeyedMetadataAdd()
  {
    auto original = PlainFile(TEST_FILE_PATH_C("keyed.m4a")).readAll();
    original.replace("mdtaalbum", "mdtaother");
    ByteVectorStream stream(original);
    MP4::File f(&stream);
    CPPUNIT_ASSERT(f.tag()->album().isEmpty());
    f.tag()->setAlbum("New album");
    CPPUNIT_ASSERT(f.save());
    f.tag()->setTitle("Another title");
    CPPUNIT_ASSERT(f.save());
    MP4::File reopened(&stream);
    CPPUNIT_ASSERT_EQUAL(String("New album"), reopened.tag()->album());
    CPPUNIT_ASSERT_EQUAL(String("Another title"), reopened.tag()->title());
    CPPUNIT_ASSERT(stream.data()->find("mdtaother") >= 0);
    CPPUNIT_ASSERT(stream.data()->find("Support calls") >= 0);
  }

  void testKeyedMetadataFields()
  {
    const ByteVector image("\xff\xd8\xff\xe0 image");
    MP4::CoverArtList covers;
    covers.append(MP4::CoverArt(MP4::CoverArt::JPEG, image));

    ByteVectorStream stream(PlainFile(TEST_FILE_PATH_C("keyed.m4a")).readAll());
    {
      MP4::File f(&stream);
      f.tag()->setItem("rate", MP4::Item(80));
      f.tag()->setItem("tmpo", MP4::Item(120));
      f.tag()->setItem("trkn", MP4::Item(3, 12));
      f.tag()->setItem("aART", StringList("Album artist"));
      f.tag()->setItem("----:com.apple.iTunes:ISRC", StringList("USXXX2600001"));
      f.tag()->setItem("covr", covers);
      CPPUNIT_ASSERT(f.save());
    }
    for(const auto &key : {"mdtarate", "mdtabpm", "mdtatrack", "mdtaalbum_artist",
                           "mdtaISRC",
                           "mdtacom.apple.quicktime.artwork"})
      CPPUNIT_ASSERT(stream.data()->find(key) >= 0);
    {
      MP4::File f(&stream);
      CPPUNIT_ASSERT_EQUAL(StringList("80"), f.tag()->item("rate").toStringList());
      CPPUNIT_ASSERT_EQUAL(120, f.tag()->item("tmpo").toInt());
      CPPUNIT_ASSERT_EQUAL(3, f.tag()->item("trkn").toIntPair().first);
      CPPUNIT_ASSERT_EQUAL(12, f.tag()->item("trkn").toIntPair().second);
      CPPUNIT_ASSERT_EQUAL(StringList("Album artist"), f.properties()["ALBUMARTIST"]);
      CPPUNIT_ASSERT_EQUAL(StringList("USXXX2600001"), f.properties()["ISRC"]);
      const auto pictures = f.tag()->item("covr").toCoverArtList();
      CPPUNIT_ASSERT_EQUAL(1U, pictures.size());
      CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::JPEG, pictures.front().format());
      CPPUNIT_ASSERT_EQUAL(image, pictures.front().data());

      for(const auto &name : {"rate", "tmpo", "trkn", "aART",
                              "----:com.apple.iTunes:ISRC", "covr"})
        f.tag()->removeItem(name);
      CPPUNIT_ASSERT(f.save());
    }
    MP4::File f(&stream);
    CPPUNIT_ASSERT_EQUAL(5U, f.tag()->itemMap().size());
    CPPUNIT_ASSERT_EQUAL(String("Call 17"), f.tag()->title());
    CPPUNIT_ASSERT_EQUAL(StringList("case-17"), f.properties()["SESSION_ID"]);
    CPPUNIT_ASSERT(stream.data()->find("case-17") >= 0);
  }

  void testKeyedMetadataDate()
  {
    // FFmpeg writes the year as "date". The next key is made longer to keep
    // the size of the table.
    auto original = PlainFile(TEST_FILE_PATH_C("keyed.m4a")).readAll();
    original.replace(ByteVector("\x0dmdtaalbum\0\0\0\x12mdtasession_id", 28),
                     ByteVector("\x0cmdtadate\0\0\0\x13mdtasession__id", 28));
    original.replace("Support calls", "2019-01-02T03");
    ByteVectorStream stream(original);
    {
      MP4::File f(&stream);
      CPPUNIT_ASSERT_EQUAL(StringList("2019-01-02T03"), f.properties()["DATE"]);
      f.tag()->setYear(2026);
      CPPUNIT_ASSERT(f.save());
    }
    MP4::File f(&stream);
    CPPUNIT_ASSERT_EQUAL(2026U, f.tag()->year());
    CPPUNIT_ASSERT(stream.data()->find("2019") < 0);
    CPPUNIT_ASSERT(stream.data()->find("creationdate") < 0);
  }

  void testKeyedMetadataKeyNames()
  {
    // The names of properties, one of them for a field stored as "track".
    auto original = PlainFile(TEST_FILE_PATH_C("keyed.m4a")).readAll();
    original.replace(ByteVector("\x0dmdtaalbum\0\0\0\x12mdtasession_id", 28),
                     ByteVector("\x13mdtaTRACKNUMBER\0\0\0\x0cmdtamood", 28));
    original.replace("Support calls", "0000003/00012");
    ByteVectorStream stream(original);
    {
      MP4::File f(&stream);
      CPPUNIT_ASSERT_EQUAL(StringList("3/12"), f.properties()["TRACKNUMBER"]);
      CPPUNIT_ASSERT_EQUAL(StringList("case-17"), f.properties()["MOOD"]);
      f.tag()->setItem("trkn", MP4::Item(4, 12));
      f.tag()->setItem("----:com.apple.iTunes:Mood", StringList("Calm"));
      CPPUNIT_ASSERT(f.save());
      CPPUNIT_ASSERT_EQUAL(StringList("Calm"), f.properties()["MOOD"]);
    }
    {
      // The existing keys are used, without adding others.
      MP4::File f(&stream);
      CPPUNIT_ASSERT_EQUAL(StringList("4/12"), f.properties()["TRACKNUMBER"]);
      CPPUNIT_ASSERT_EQUAL(StringList("Calm"), f.properties()["MOOD"]);
      CPPUNIT_ASSERT(stream.data()->find("mdtaTRACKNUMBER") >= 0);
      CPPUNIT_ASSERT(stream.data()->find("mdtamood") >= 0);
      CPPUNIT_ASSERT(stream.data()->find("mdtatrack") < 0);
      CPPUNIT_ASSERT(stream.data()->find("mdtaMood") < 0);
      CPPUNIT_ASSERT(stream.data()->find("case-17") < 0);

      auto properties = f.properties();
      properties.erase("TRACKNUMBER");
      properties.erase("MOOD");
      f.setProperties(properties);
      CPPUNIT_ASSERT(f.save());
    }
    MP4::File f(&stream);
    CPPUNIT_ASSERT(!f.properties().contains("TRACKNUMBER"));
    CPPUNIT_ASSERT(!f.properties().contains("MOOD"));
  }

  void testKeyedMetadataAdvisory()
  {
    // FFmpeg stores the content advisory as "rating".
    auto original = PlainFile(TEST_FILE_PATH_C("keyed.m4a")).readAll();
    original.replace(ByteVector("\x0dmdtaalbum\0\0\0\x12mdtasession_id", 28),
                     ByteVector("\x0emdtarating\0\0\0\x11mdtasessionid", 28));
    ByteVectorStream stream(original);
    {
      MP4::File f(&stream);
      CPPUNIT_ASSERT(!f.properties().contains("RATING"));
      f.tag()->setItem("rate", MP4::Item(80));
      f.tag()->setItem("----:com.apple.iTunes:RATING", StringList("80"));
      CPPUNIT_ASSERT(f.save());
    }
    MP4::File f(&stream);
    CPPUNIT_ASSERT_EQUAL(StringList("80"), f.properties()["RATING"]);
    CPPUNIT_ASSERT(stream.data()->find("mdtaRATING") < 0);
    CPPUNIT_ASSERT(stream.data()->find("Support calls") >= 0);
  }

  void testNonFullMetaAtom()
  {
    {
      MP4::File f(TEST_FILE_PATH_C("non-full-meta.m4a"));
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(f.hasMP4Tag());

      CPPUNIT_ASSERT(f.tag()->contains("covr"));
      MP4::CoverArtList l = f.tag()->item("covr").toCoverArtList();
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(2), l.size());
      CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::PNG, l[0].format());
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(79), l[0].data().size());
      CPPUNIT_ASSERT_EQUAL(MP4::CoverArt::JPEG, l[1].format());
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(287), l[1].data().size());

      PropertyMap properties = f.properties();
      CPPUNIT_ASSERT_EQUAL(StringList("Test Artist!!!!"), properties["ARTIST"]);
      CPPUNIT_ASSERT_EQUAL(StringList("FAAC 1.24"), properties["ENCODING"]);
    }
  }

  void testItemFactory()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    {
      MP4::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(!f.hasMP4Tag());
      MP4::Tag *tag = f.tag();
      tag->setItem("tsti", MP4::Item(123));
      tag->setItem("tstt", MP4::Item(StringList("Test text")));
      f.save();
    }
    {
      MP4::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(f.hasMP4Tag());
      MP4::Tag *tag = f.tag();
      // Without a custom item factory, only custom text atoms with four
      // letter names are possible.
      MP4::Item item = tag->item("tsti");
      CPPUNIT_ASSERT(!item.isValid());
      CPPUNIT_ASSERT(item.toInt() != 123);
      item = tag->item("tstt");
      CPPUNIT_ASSERT(item.isValid());
      CPPUNIT_ASSERT_EQUAL(StringList("Test text"), item.toStringList());
      f.strip();
    }
    {
      MP4::File f(copy.fileName().c_str(),
                  true, MP4::Properties::Average, CustomItemFactory::instance());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(!f.hasMP4Tag());
      MP4::Tag *tag = f.tag();
      tag->setItem("tsti", MP4::Item(123));
      tag->setItem("tstt", MP4::Item(StringList("Test text")));
      tag->setItem("trkn", MP4::Item(2, 10));
      tag->setItem("rate", MP4::Item(80));
      tag->setItem("plID", MP4::Item(1540934238LL));
      tag->setItem("cnID", MP4::Item(9876543210LL));
      tag->setItem("rtng", MP4::Item(static_cast<unsigned char>(2)));
      f.save();
    }
    {
      MP4::File f(copy.fileName().c_str(),
                  true, MP4::Properties::Average, CustomItemFactory::instance());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(f.hasMP4Tag());
      MP4::Tag *tag = f.tag();
      MP4::Item item = tag->item("tsti");
      CPPUNIT_ASSERT(item.isValid());
      CPPUNIT_ASSERT_EQUAL(123, item.toInt());
      item = tag->item("tstt");
      CPPUNIT_ASSERT(item.isValid());
      CPPUNIT_ASSERT_EQUAL(StringList("Test text"), item.toStringList());
      item = tag->item("trkn");
      CPPUNIT_ASSERT(item.isValid());
      CPPUNIT_ASSERT_EQUAL(2, item.toIntPair().first);
      CPPUNIT_ASSERT_EQUAL(10, item.toIntPair().second);
      CPPUNIT_ASSERT_EQUAL(80, tag->item("rate").toInt());
      CPPUNIT_ASSERT_EQUAL(1540934238LL, tag->item("plID").toLongLong());
      CPPUNIT_ASSERT_EQUAL(9876543210LL, tag->item("cnID").toLongLong());
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned char>(2), tag->item("rtng").toByte());
      PropertyMap properties = tag->properties();
      CPPUNIT_ASSERT_EQUAL(StringList("123"), properties.value("TESTINTEGER"));
      CPPUNIT_ASSERT_EQUAL(StringList("2/10"), properties.value("TRACKNUMBER"));
      properties["TESTINTEGER"] = StringList("456");
      tag->setProperties(properties);
      f.save();
    }
    {
      MP4::File f(copy.fileName().c_str(),
                  true, MP4::Properties::Average, CustomItemFactory::instance());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT(f.hasMP4Tag());
      MP4::Tag *tag = f.tag();
      MP4::Item item = tag->item("tsti");
      CPPUNIT_ASSERT(item.isValid());
      CPPUNIT_ASSERT_EQUAL(456, item.toInt());
      PropertyMap properties = tag->properties();
      CPPUNIT_ASSERT_EQUAL(StringList("456"), properties.value("TESTINTEGER"));
    }
  }

  void testNonPrintableAtom()
  {
    ScopedFileCopy copy("nonprintable-atom-type", ".m4a");
    {
      MP4::File f(copy.fileName().c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(1, f.audioProperties()->channels());
      CPPUNIT_ASSERT_EQUAL(32000, f.audioProperties()->sampleRate());
      f.tag()->setTitle("TITLE");
      f.save();
    }
    {
        MP4::File f(copy.fileName().c_str());
        CPPUNIT_ASSERT(f.isValid());
        CPPUNIT_ASSERT(f.hasMP4Tag());
        CPPUNIT_ASSERT_EQUAL(String("TITLE"), f.tag()->title());
    }
  }

  void testChapterListWrite()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // File should have no chapters initially
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.neroChapters();
      CPPUNIT_ASSERT(chapters.isEmpty());
    }

    // Write chapters
    {
      MP4::File f(filename.c_str());
      f.setNeroChapters(MP4::ChapterList{
        MP4::Chapter("Introduction", 0),
        MP4::Chapter("Main Content", 30000LL),
        MP4::Chapter("Conclusion", 60000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Read back and verify
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.neroChapters();
      CPPUNIT_ASSERT_EQUAL(3U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(0LL, chapters[0].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Introduction"), chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(30000LL, chapters[1].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Main Content"), chapters[1].title());
      CPPUNIT_ASSERT_EQUAL(60000LL, chapters[2].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Conclusion"), chapters[2].title());

      // Overwrite with different chapters
      f.setNeroChapters(MP4::ChapterList{
        MP4::Chapter("Part One", 0)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Verify overwrite
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.neroChapters();
      CPPUNIT_ASSERT_EQUAL(1U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(String("Part One"), chapters[0].title());
    }
  }

  void testChapterListRemove()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // Write chapters
    {
      MP4::File f(filename.c_str());
      f.setNeroChapters(MP4::ChapterList{
        MP4::Chapter("Chapter 1", 0)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Verify written
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.neroChapters();
      CPPUNIT_ASSERT_EQUAL(1U, chapters.size());

      // Remove chapters
      f.setNeroChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.save());
    }

    // Verify removed
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.neroChapters();
      CPPUNIT_ASSERT(chapters.isEmpty());

      // Remove from file with no chapters should also succeed
      f.setNeroChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.save());
    }
  }

  void testChapterListWithExistingTags()
  {
    ScopedFileCopy copy("has-tags", ".m4a");
    string filename = copy.fileName();

    // File has existing tags -- verify they survive chapter operations
    String originalArtist;
    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.isValid());
      originalArtist = f.tag()->artist();
      CPPUNIT_ASSERT(!originalArtist.isEmpty());

      // Write chapters
      f.setNeroChapters(MP4::ChapterList{
        MP4::Chapter("Intro", 0),
        MP4::Chapter("Verse", 10000LL)});
      CPPUNIT_ASSERT(f.save());
    }

    // Verify chapters are written AND existing tags are preserved
    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.isValid());
      MP4::ChapterList chapters = f.neroChapters();
      CPPUNIT_ASSERT_EQUAL(2U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(String("Intro"), chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(String("Verse"), chapters[1].title());
      CPPUNIT_ASSERT_EQUAL(originalArtist, f.tag()->artist());

      // Remove chapters and verify tags still survive
      f.setNeroChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.save());
    }

    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(originalArtist, f.tag()->artist());
      CPPUNIT_ASSERT(f.neroChapters().isEmpty());
    }
  }

  void testChapterListReadEmpty()
  {
    // Reading from a file with no chpl atom should return empty list
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.neroChapters().isEmpty());
    }
  }

  void testQTChapterListWrite()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // File should have no QT chapters initially
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT(chapters.isEmpty());
    }

    // Write chapters (times in 100-nanosecond units)
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("Intro", 0),
        MP4::Chapter("Verse", 15000LL),
        MP4::Chapter("Outro", 30000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Read back and verify
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(3U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(0LL, chapters[0].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Intro"), chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(15000LL, chapters[1].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Verse"), chapters[1].title());
      CPPUNIT_ASSERT_EQUAL(30000LL, chapters[2].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Outro"), chapters[2].title());
    }
  }

  void testQTChapterListRemove()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // Write chapters first
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("Chapter 1", 0),
        MP4::Chapter("Chapter 2", 10000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Verify written
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(2U, chapters.size());

      // Remove chapters
      f.setQtChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.save());
    }

    // Verify removed
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT(chapters.isEmpty());

      // Remove from file with no chapters should also succeed
      f.setQtChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.save());
    }
  }

  void testQTChapterListWithExistingTags()
  {
    ScopedFileCopy copy("has-tags", ".m4a");
    string filename = copy.fileName();

    // File has existing tags -- verify they survive chapter operations
    String originalArtist;
    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.isValid());
      originalArtist = f.tag()->artist();
      CPPUNIT_ASSERT(!originalArtist.isEmpty());

      // Write chapters
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("Intro", 0),
        MP4::Chapter("Verse", 10000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Verify chapters are written AND existing tags are preserved
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(2U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(String("Intro"), chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(String("Verse"), chapters[1].title());

      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(originalArtist, f.tag()->artist());

      // Remove chapters and verify tags still survive
      f.setQtChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.save());
    }

    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.isValid());
      CPPUNIT_ASSERT_EQUAL(originalArtist, f.tag()->artist());
      CPPUNIT_ASSERT(f.qtChapters().isEmpty());
    }
  }

  void testQTChapterListReadEmpty()
  {
    // Reading from a file with no chapter track should return empty list
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.qtChapters().isEmpty());
    }
  }

  void testQTChapterListOverwrite()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // Write initial chapters
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("Old1", 0),
        MP4::Chapter("Old2", 5000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Verify initial
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(2U, chapters.size());
    }

    // Overwrite with different chapters
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("New1", 0),
        MP4::Chapter("New2", 10000LL),
        MP4::Chapter("New3", 20000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Verify overwrite
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(3U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(String("New1"), chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(String("New2"), chapters[1].title());
      CPPUNIT_ASSERT_EQUAL(String("New3"), chapters[2].title());
    }
  }

  void testQTChapterListTimestampPrecision()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // Write chapters at precise times
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("Start", 0),
        MP4::Chapter("Precise", 1500LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Read back and verify timestamps
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(2U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(0LL, chapters[0].startTime());
      CPPUNIT_ASSERT_EQUAL(1500LL, chapters[1].startTime());
    }
  }

  void testQTChapterListNonZeroFirstChapter()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // Write chapters where first chapter is NOT at time 0
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("One", 10000LL),
        MP4::Chapter("Two", 20000LL),
        MP4::Chapter("Three", 30000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Read back -- dummy chapter at time 0 should be stripped
    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(3U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(10000LL, chapters[0].startTime());
      CPPUNIT_ASSERT_EQUAL(20000LL, chapters[1].startTime());
      CPPUNIT_ASSERT_EQUAL(30000LL, chapters[2].startTime());
      CPPUNIT_ASSERT_EQUAL(String("One"), chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(String("Two"), chapters[1].title());
      CPPUNIT_ASSERT_EQUAL(String("Three"), chapters[2].title());
    }
  }

  // A chapter track's samples run back to back from media time 0, so a list
  // whose first chapter starts later is written with an untitled placeholder
  // sample before it.  The edit list covers that placeholder with an empty edit,
  // so that players which honor edit lists start at the first written chapter.
  void testQTChapterListNonZeroFirstChapterEditList()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    struct EditListEntry {
      unsigned int segmentDuration;
      int mediaTime;
    };
    struct ChapterTrackTiming {
      unsigned int movieTimescale = 0;
      unsigned int movieDuration = 0;
      unsigned int mediaTimescale = 0;
      std::vector<EditListEntry> edits;
    };

    // The mvhd timing, and the chapter (text) track's mdhd timescale and
    // version 0 edit list entries.
    auto chapterTrackTiming = [&]() {
      ChapterTrackTiming timing;
      PlainFile pf(filename.c_str());
      MP4::Atoms atoms(&pf);
      MP4::Atom *moov = atoms.find("moov");
      if(!moov)
        return timing;

      if(const MP4::Atom *mvhd = moov->find("mvhd")) {
        pf.seek(mvhd->offset());
        const ByteVector data = pf.readBlock(mvhd->length());
        if(data.size() >= 28 && data[8] == 0) {
          timing.movieTimescale = data.toUInt(20U);
          timing.movieDuration = data.toUInt(24U);
        }
      }

      for(auto *trak : moov->findall("trak")) {
        const MP4::Atom *hdlr = trak->find("mdia", "hdlr");
        if(!hdlr)
          continue;
        pf.seek(hdlr->offset());
        if(!pf.readBlock(hdlr->length()).containsAt("text", 16))
          continue;

        if(const MP4::Atom *mdhd = trak->find("mdia", "mdhd")) {
          pf.seek(mdhd->offset());
          const ByteVector data = pf.readBlock(mdhd->length());
          if(data.size() >= 24 && data[8] == 0)
            timing.mediaTimescale = data.toUInt(20U);
        }

        // edts is not parsed as a container, so its elst is read from its data.
        if(const MP4::Atom *edts = trak->find("edts")) {
          pf.seek(edts->offset());
          const ByteVector data = pf.readBlock(edts->length());
          if(data.size() >= 24 && data.containsAt("elst", 12) && data[16] == 0) {
            const unsigned int count = data.toUInt(20U);
            for(unsigned int i = 0; i < count && 24 + (i + 1) * 12 <= data.size(); ++i) {
              const unsigned int pos = 24 + i * 12;
              timing.edits.push_back({
                data.toUInt(pos),
                static_cast<int>(data.toUInt(pos + 4))
              });
            }
          }
        }
        break;
      }
      return timing;
    };

    // First chapter after 0: an empty edit spans the gap, then the media plays
    // from the first written chapter.
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("One", 1000LL),
        MP4::Chapter("Two", 2000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }
    {
      const ChapterTrackTiming timing = chapterTrackTiming();
      CPPUNIT_ASSERT(timing.movieTimescale > 0);
      CPPUNIT_ASSERT(timing.mediaTimescale > 0);
      CPPUNIT_ASSERT_EQUAL(static_cast<size_t>(2), timing.edits.size());

      const unsigned int lead = timing.movieTimescale;
      CPPUNIT_ASSERT_EQUAL(lead, timing.edits[0].segmentDuration);
      CPPUNIT_ASSERT_EQUAL(-1, timing.edits[0].mediaTime);
      CPPUNIT_ASSERT_EQUAL(timing.movieDuration - lead, timing.edits[1].segmentDuration);
      CPPUNIT_ASSERT_EQUAL(static_cast<int>(timing.mediaTimescale), timing.edits[1].mediaTime);
    }
    {
      MP4::File f(filename.c_str());
      const MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(2U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(String("One"), chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(1000LL, chapters[0].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Two"), chapters[1].title());
      CPPUNIT_ASSERT_EQUAL(2000LL, chapters[1].startTime());
    }

    // First chapter at 0: a single edit plays the whole media.
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("One", 0),
        MP4::Chapter("Two", 2000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }
    {
      const ChapterTrackTiming timing = chapterTrackTiming();
      CPPUNIT_ASSERT_EQUAL(static_cast<size_t>(1), timing.edits.size());
      CPPUNIT_ASSERT_EQUAL(timing.movieDuration, timing.edits[0].segmentDuration);
      CPPUNIT_ASSERT_EQUAL(0, timing.edits[0].mediaTime);
    }
    {
      MP4::File f(filename.c_str());
      const MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(2U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(String("One"), chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(0LL, chapters[0].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Two"), chapters[1].title());
      CPPUNIT_ASSERT_EQUAL(2000LL, chapters[1].startTime());
    }
  }

  // Regression test for the orphaned-mdat bug reported in PR #1325 by ufleisch.
  // Each add/remove cycle must leave the file's mdat count unchanged.  Before
  // the fix, the chapter mdat appended by write() was never removed, so three
  // cycles produced originalCount + 3 mdat atoms.
  void testQTChapterListNoOrphanedMdat()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // Count top-level mdat atoms using TagLib's own atom parser.
    auto countMdatTagLib = [&]() -> int {
      PlainFile pf(filename.c_str());
      MP4::Atoms atoms(&pf);
      int count = 0;
      for(const auto *atom : atoms.atoms())
        if(atom->name() == "mdat")
          ++count;
      return count;
    };

    const int baseMdatTagLib = countMdatTagLib();

    // Three add/remove cycles (the scenario ufleisch demonstrated).
    for(int cycle = 0; cycle < 3; ++cycle) {
      {
        MP4::File f(filename.c_str());
        f.setQtChapters(MP4::ChapterList{
          MP4::Chapter("Chapter 1", 0),
          MP4::Chapter("Chapter 2", 10000LL)
        });
        CPPUNIT_ASSERT(f.save());
      }
      {
        MP4::File f(filename.c_str());
        f.setQtChapters(MP4::ChapterList());
        CPPUNIT_ASSERT(f.save());
      }
    }

    // No orphaned mdat atoms should remain.
    CPPUNIT_ASSERT_EQUAL(baseMdatTagLib, countMdatTagLib());
  }

  // A trak may hold at most one tref, so a chapter reference has to join the atom
  // already there rather than add a second one.  Parsers differ on a track carrying
  // two: the lenient ones ignore the surplus atom, the strict ones discard the whole
  // track rather than just the reference.  The file therefore still reads correctly
  // here while presenting as having no audio elsewhere, and a remux driven by such a
  // parser writes that loss back to disk.
  //
  // A pre-existing tref is usual in camera recordings, whose audio track references
  // a timecode track.  No file in tests/data carries one, so it is injected here.
  void testQTChapterListSharedTref()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // The reference types inside each tref of the first audio trak, grouped per
    // tref so that two atoms are distinguishable from one merged atom.
    auto audioTrefs = [&]() {
      std::vector<std::vector<String>> result;
      PlainFile pf(filename.c_str());
      MP4::Atoms atoms(&pf);
      MP4::Atom *moov = atoms.find("moov");
      if(!moov)
        return result;

      for(auto *trak : moov->findall("trak")) {
        const MP4::Atom *hdlr = trak->find("mdia", "hdlr");
        if(!hdlr)
          continue;
        pf.seek(hdlr->offset());
        if(!pf.readBlock(hdlr->length()).containsAt("soun", 16))
          continue;

        for(const auto *child : trak->children()) {
          if(child->name() != "tref")
            continue;

          std::vector<String> refs;
          const offset_t trefEnd = child->offset() + child->length();
          pf.seek(child->offset() + 8);

          while(pf.tell() + 8 <= trefEnd) {
            const offset_t boxStart = pf.tell();
            const ByteVector header = pf.readBlock(8);
            if(header.size() < 8)
              break;
            const unsigned int boxSize = header.toUInt();
            if(boxSize < 8)
              break;
            refs.push_back(String(header.mid(4, 4)));
            pf.seek(boxStart + boxSize);
          }
          result.push_back(refs);
        }
        break;
      }
      return result;
    };

    // Give the audio track a timecode reference of its own.  moov follows mdat in
    // this file, so the insertion shifts no chunk offset.
    {
      PlainFile pf(filename.c_str());
      MP4::Atoms atoms(&pf);
      MP4::Atom *moov = atoms.find("moov");
      CPPUNIT_ASSERT(moov);
      const MP4::AtomList traks = moov->findall("trak");
      CPPUNIT_ASSERT(!traks.isEmpty());
      const MP4::Atom *trak = traks.front();

      const ByteVector tmcd = ByteVector::fromUInt(12) + ByteVector("tmcd") +
                              ByteVector::fromUInt(3);
      const ByteVector tref = ByteVector::fromUInt(8 + tmcd.size()) +
                              ByteVector("tref") + tmcd;

      pf.insert(tref, trak->offset() + trak->length(), 0);

      pf.seek(trak->offset());
      const unsigned int trakSize = pf.readBlock(4).toUInt();
      pf.seek(trak->offset());
      pf.writeBlock(ByteVector::fromUInt(trakSize + tref.size()));

      pf.seek(moov->offset());
      const unsigned int moovSize = pf.readBlock(4).toUInt();
      pf.seek(moov->offset());
      pf.writeBlock(ByteVector::fromUInt(moovSize + tref.size()));
    }

    const std::vector<std::vector<String>> before = audioTrefs();
    CPPUNIT_ASSERT_EQUAL(static_cast<size_t>(1), before.size());
    CPPUNIT_ASSERT_EQUAL(static_cast<size_t>(1), before[0].size());
    CPPUNIT_ASSERT_EQUAL(String("tmcd"), before[0][0]);

    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("Chapter 1", 0),
        MP4::Chapter("Chapter 2", 10000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // One tref still, now carrying both references.
    const std::vector<std::vector<String>> written = audioTrefs();
    CPPUNIT_ASSERT_EQUAL(static_cast<size_t>(1), written.size());
    CPPUNIT_ASSERT_EQUAL(static_cast<size_t>(2), written[0].size());
    CPPUNIT_ASSERT_EQUAL(String("tmcd"), written[0][0]);
    CPPUNIT_ASSERT_EQUAL(String("chap"), written[0][1]);

    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(2), f.qtChapters().size());
      f.setQtChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.save());
    }

    // Removal takes the chapter reference back out and leaves the timecode one.
    const std::vector<std::vector<String>> removed = audioTrefs();
    CPPUNIT_ASSERT_EQUAL(static_cast<size_t>(1), removed.size());
    CPPUNIT_ASSERT_EQUAL(static_cast<size_t>(1), removed[0].size());
    CPPUNIT_ASSERT_EQUAL(String("tmcd"), removed[0][0]);
  }

  // Regression test for the data-loss bug reported in PR #1343 by ufleisch.
  // Audiobook-style files co-locate chapter text samples inside the main
  // audio mdat.  In that case the chapter track's stco[0] does NOT mark a
  // dedicated chapter mdat -- it points into the shared audio mdat, and
  // naively deleting "the mdat at stco[0] - 8" destroys the audio payload.
  //
  // Simulate that layout by writing a chapter track, then rewriting its
  // stco[0] to point at the start of the primary audio mdat.  Removing the
  // chapter track must leave the audio mdat fully intact.
  void testQTChapterListSharedMdatPreservesAudio()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    struct MdatInfo { offset_t offset; offset_t length; };
    auto findFirstMdat = [&]() -> MdatInfo {
      PlainFile pf(filename.c_str());
      MP4::Atoms atoms(&pf);
      for(const auto *atom : atoms.atoms())
        if(atom->name() == "mdat")
          return {atom->offset(), atom->length()};
      return {-1, 0};
    };

    const MdatInfo audioMdat = findFirstMdat();
    CPPUNIT_ASSERT(audioMdat.offset >= 0);
    CPPUNIT_ASSERT(audioMdat.length > 16);

    // Capture the audio mdat bytes so we can confirm byte-for-byte preservation.
    ByteVector originalAudioMdat;
    {
      PlainFile pf(filename.c_str());
      pf.seek(audioMdat.offset);
      originalAudioMdat = pf.readBlock(audioMdat.length);
    }

    // Add a chapter track.  write() appends its own mdat for the chapter text
    // at EOF; we'll relocate stco[0] below to simulate the shared-mdat case.
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("Chapter 1", 0),
        MP4::Chapter("Chapter 2", 1000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Rewrite the chapter track's stco[0] to point inside the audio mdat's
    // data, so findMdatContaining() will identify the audio mdat as the
    // candidate target.  Choosing audioMdat.offset + 8 (the data start) is
    // the worst case: without the shared-mdat guard, the old code would
    // treat the audio mdat header as the chapter mdat header and wipe it.
    {
      PlainFile pf(filename.c_str());
      MP4::Atoms atoms(&pf);
      MP4::Atom *moov = atoms.find("moov");
      CPPUNIT_ASSERT(moov);
      const MP4::AtomList traks = moov->findall("trak");
      CPPUNIT_ASSERT(traks.size() >= 2);
      // The chapter trak is the most recently added -- find the one whose
      // hdlr handler_type is "text".
      MP4::Atom *chapterTrak = nullptr;
      for(auto *t : traks) {
        MP4::Atom *hdlr = t->find("mdia", "hdlr");
        if(!hdlr) continue;
        pf.seek(hdlr->offset());
        if(ByteVector d = pf.readBlock(hdlr->length()); d.containsAt("text", 16)) {
          chapterTrak = t;
          break;
        }
      }
      CPPUNIT_ASSERT(chapterTrak);
      MP4::Atom *stco = chapterTrak->find("mdia", "minf", "stbl", "stco");
      CPPUNIT_ASSERT(stco);
      // stco payload: full-box header(4) + entry_count(4) + offsets[]
      pf.seek(stco->offset() + 16);
      pf.writeBlock(ByteVector::fromUInt(
        static_cast<unsigned int>(audioMdat.offset + 8)));
    }

    // Trigger the chapter-removal path with the crafted stco[0].
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.save());
    }

    // The audio mdat must survive with its contents byte-identical.
    const MdatInfo afterMdat = findFirstMdat();
    CPPUNIT_ASSERT(afterMdat.offset >= 0);
    CPPUNIT_ASSERT_EQUAL(audioMdat.length, afterMdat.length);
    {
      PlainFile pf(filename.c_str());
      pf.seek(afterMdat.offset);
      const ByteVector afterBytes = pf.readBlock(afterMdat.length);
      CPPUNIT_ASSERT(afterBytes == originalAudioMdat);
    }
  }

  // Unicode titles (CJK, Latin with diacritics, Cyrillic) survive the
  // write -> save -> open -> read round-trip through the QT chapter track.
  // This exercises the text-sample serialisation in mp4qtchapterlist.cpp.
  void testQTChapterListUnicodeTitles()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // UTF-8: 日本語, Über, Привет
    const String japanese("\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", String::UTF8);
    const String german("\xc3\x9c" "ber", String::UTF8);
    const String russian("\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82", String::UTF8);

    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter(japanese, 0),
        MP4::Chapter(german,   15000LL),
        MP4::Chapter(russian,  30000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(3U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(japanese, chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(german,   chapters[1].title());
      CPPUNIT_ASSERT_EQUAL(russian,  chapters[2].title());
    }
  }

  // Unicode titles survive the write -> save -> open -> read round-trip
  // through the Nero chpl atom, which uses a different serialisation path
  // (length-prefixed UTF-8 inside udta/chpl).
  void testChapterListUnicodeTitles()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // UTF-8: 日本語, Über, Привет
    const String japanese("\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", String::UTF8);
    const String german("\xc3\x9c" "ber", String::UTF8);
    const String russian("\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82", String::UTF8);

    {
      MP4::File f(filename.c_str());
      f.setNeroChapters(MP4::ChapterList{
        MP4::Chapter(japanese, 0),
        MP4::Chapter(german,   15000LL),
        MP4::Chapter(russian,  30000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.neroChapters();
      CPPUNIT_ASSERT_EQUAL(3U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(japanese, chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(german,   chapters[1].title());
      CPPUNIT_ASSERT_EQUAL(russian,  chapters[2].title());
    }
  }

  // When a multi-chapter list begins with an empty-titled chapter at time 0,
  // that entry matches the QT dummy-marker pattern and must be stripped on
  // read-back.  This test documents the stripping behaviour so a regression
  // is immediately detectable.
  void testQTChapterListEmptyTitleStripped()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    {
      MP4::File f(filename.c_str());
      // First entry has an empty title at t=0.  write() sees the list already
      // starts at t=0 so no dummy is prepended; the empty entry is written
      // as-is.  read() must strip it because size > 1 && startTime()==0 &&
      // title().isEmpty().
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("",           0),
        MP4::Chapter("Chapter 1", 5000LL),
        MP4::Chapter("Chapter 2", 10000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      // The empty t=0 entry is stripped; only the two real chapters remain.
      CPPUNIT_ASSERT_EQUAL(2U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(5000LL,            chapters[0].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Chapter 1"), chapters[0].title());
      CPPUNIT_ASSERT_EQUAL(10000LL,           chapters[1].startTime());
      CPPUNIT_ASSERT_EQUAL(String("Chapter 2"), chapters[1].title());
    }
  }

  // A single chapter with an empty title at time 0 must NOT be stripped.
  // The stripping rule applies only when size > 1 -- a file with exactly one
  // chapter is valid and its t=0 marker is not a dummy.
  void testQTChapterListSingleEmptyTitleNotStripped()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("", 0)
      });
      CPPUNIT_ASSERT(f.save());
    }

    {
      MP4::File f(filename.c_str());
      MP4::ChapterList chapters = f.qtChapters();
      CPPUNIT_ASSERT_EQUAL(1U, chapters.size());
      CPPUNIT_ASSERT_EQUAL(0LL,        chapters[0].startTime());
      CPPUNIT_ASSERT_EQUAL(String(""), chapters[0].title());
    }
  }

  // Both Nero (chpl) and QT chapter tracks can coexist in the same file.
  // Writing one format must not disturb the other, and removing one must
  // leave the other intact -- this validates the saveChaptersIfModified lazy
  // save contract in mp4file.cpp.
  void testNeroAndQTChaptersAreIndependent()
  {
    ScopedFileCopy copy("no-tags", ".m4a");
    string filename = copy.fileName();

    // Write both formats in a single save.
    {
      MP4::File f(filename.c_str());
      f.setNeroChapters(MP4::ChapterList{
        MP4::Chapter("Nero 1", 0),
        MP4::Chapter("Nero 2", 10000LL)
      });
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("QT 1", 0),
        MP4::Chapter("QT 2", 20000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Verify both are present and distinct.
    {
      MP4::File f(filename.c_str());
      const MP4::ChapterList nero = f.neroChapters();
      const MP4::ChapterList qt   = f.qtChapters();

      CPPUNIT_ASSERT_EQUAL(2U, nero.size());
      CPPUNIT_ASSERT_EQUAL(String("Nero 1"), nero[0].title());
      CPPUNIT_ASSERT_EQUAL(String("Nero 2"), nero[1].title());

      CPPUNIT_ASSERT_EQUAL(2U, qt.size());
      CPPUNIT_ASSERT_EQUAL(String("QT 1"), qt[0].title());
      CPPUNIT_ASSERT_EQUAL(String("QT 2"), qt[1].title());

      // Remove only the QT track.
      f.setQtChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.save());
    }

    // QT removed; Nero chapters must be fully intact.
    {
      MP4::File f(filename.c_str());
      CPPUNIT_ASSERT(f.qtChapters().isEmpty());

      const MP4::ChapterList nero = f.neroChapters();
      CPPUNIT_ASSERT_EQUAL(2U, nero.size());
      CPPUNIT_ASSERT_EQUAL(String("Nero 1"), nero[0].title());
      CPPUNIT_ASSERT_EQUAL(String("Nero 2"), nero[1].title());
    }
  }

  // Writing only Nero chapters must not accidentally create a QT chapter track,
  // and writing only QT chapters must not accidentally create a Nero chpl atom.
  void testNeroChaptersAloneWhenNoQT()
  {
    // Nero only -- QT track must remain absent.
    {
      ScopedFileCopy copy("no-tags", ".m4a");
      string filename = copy.fileName();

      {
        MP4::File f(filename.c_str());
        f.setNeroChapters(MP4::ChapterList{
          MP4::Chapter("Nero Only", 0)
        });
        CPPUNIT_ASSERT(f.save());
      }

      {
        MP4::File f(filename.c_str());
        CPPUNIT_ASSERT_EQUAL(1U, f.neroChapters().size());
        CPPUNIT_ASSERT(f.qtChapters().isEmpty());
      }
    }

    // QT only -- Nero chpl atom must remain absent.
    {
      ScopedFileCopy copy("no-tags", ".m4a");
      string filename = copy.fileName();

      {
        MP4::File f(filename.c_str());
        f.setQtChapters(MP4::ChapterList{
          MP4::Chapter("QT Only", 0)
        });
        CPPUNIT_ASSERT(f.save());
      }

      {
        MP4::File f(filename.c_str());
        CPPUNIT_ASSERT_EQUAL(1U, f.qtChapters().size());
        CPPUNIT_ASSERT(f.neroChapters().isEmpty());
      }
    }
  }

  void testLazyReadingAndWritingChapters()
  {
    // No reads or writes if chapters are not used
    {
      MockChapterFile f(TEST_FILE_PATH_C("no-tags.m4a"));
      f.save();
      CPPUNIT_ASSERT(!f.chapterList);
    }
    // Do not read if already read, do not write if not modified
    {
      MockChapterFile f(TEST_FILE_PATH_C("no-tags.m4a"));
      auto chapters = f.chapters();
      CPPUNIT_ASSERT(chapters == MockChapterList::mockChapters);
      CPPUNIT_ASSERT(f.chapterList);
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->readCount);
      chapters = f.chapters();
      CPPUNIT_ASSERT(chapters == MockChapterList::mockChapters);
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->readCount);
      f.save();
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->readCount);
      CPPUNIT_ASSERT_EQUAL(0, f.chapterList->writeCount);
    }
    // Do not write if not modified
    {
      MockChapterFile f(TEST_FILE_PATH_C("no-tags.m4a"));
      auto chapters = f.chapters();
      CPPUNIT_ASSERT(chapters == MockChapterList::mockChapters);
      CPPUNIT_ASSERT(f.chapterList);
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->readCount);
      f.setChapters(MockChapterList::mockChapters);
      f.save();
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->readCount);
      CPPUNIT_ASSERT_EQUAL(0, f.chapterList->writeCount);
    }
    // Write if set without being read before
    {
      MockChapterFile f(TEST_FILE_PATH_C("no-tags.m4a"));
      f.setChapters(MP4::ChapterList());
      f.save();
      CPPUNIT_ASSERT(f.chapterList);
      CPPUNIT_ASSERT_EQUAL(0, f.chapterList->readCount);
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->writeCount);
    }
    // Do write if modified
    {
      MockChapterFile f(TEST_FILE_PATH_C("no-tags.m4a"));
      CPPUNIT_ASSERT(f.chapters() == MockChapterList::mockChapters);
      CPPUNIT_ASSERT(f.chapterList);
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->readCount);
      const auto chapters1 = MP4::ChapterList({
        MP4::Chapter("Chapter 1", 0),
      });
      f.setChapters(chapters1);
      CPPUNIT_ASSERT(f.chapters() == chapters1);
      f.save();
      CPPUNIT_ASSERT(f.chapters() == chapters1);
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->readCount);
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->writeCount);
      f.setChapters(chapters1);
      f.save();
      CPPUNIT_ASSERT_EQUAL(1, f.chapterList->writeCount);
      auto chapters2 = MP4::ChapterList({
        MP4::Chapter("Chapter 1", 0),
        MP4::Chapter("Chapter 2", 1),
      });
      f.setChapters(chapters2);
      CPPUNIT_ASSERT(f.chapters() == chapters2);
      f.save();
      CPPUNIT_ASSERT(f.chapters() == chapters2);
      CPPUNIT_ASSERT_EQUAL(2, f.chapterList->writeCount);
      chapters2 = MP4::ChapterList({
        MP4::Chapter("Chapter 1", 0),
        MP4::Chapter("Chapter 2", 2),
      });
      f.setChapters(chapters2);
      f.save();
      CPPUNIT_ASSERT_EQUAL(3, f.chapterList->writeCount);
      f.setChapters(chapters2);
      CPPUNIT_ASSERT(f.chapters() == chapters2);
      f.save();
      CPPUNIT_ASSERT(f.chapters() == chapters2);
      CPPUNIT_ASSERT_EQUAL(3, f.chapterList->writeCount);
      const auto chapters3 = MP4::ChapterList({
        MP4::Chapter("Chapter 1", 0),
        MP4::Chapter("Chapter 3", 2),
      });
      f.setChapters(chapters3);
      CPPUNIT_ASSERT(f.chapters() == chapters3);
      f.save();
      CPPUNIT_ASSERT(f.chapters() == chapters3);
      CPPUNIT_ASSERT_EQUAL(4, f.chapterList->writeCount);
      f.setChapters(MP4::ChapterList());
      CPPUNIT_ASSERT(f.chapters().isEmpty());
      f.save();
      CPPUNIT_ASSERT(f.chapters().isEmpty());
      CPPUNIT_ASSERT_EQUAL(5, f.chapterList->writeCount);
    }
  }

  void testReadingChaptersAfterSave()
  {
    ScopedFileCopy copy("has-tags", ".m4a");
    string filename = copy.fileName();

    {
      MP4::File f(filename.c_str());
      f.setNeroChapters(MP4::ChapterList{
        MP4::Chapter("Nero 1", 0),
        MP4::Chapter("Nero 2", 10000LL)
      });
      CPPUNIT_ASSERT(f.save());
    }

    // Writing QT chapters moves atoms, chapters first read afterwards must
    // not use the atoms parsed when the file was opened.
    {
      MP4::File f(filename.c_str());
      f.setQtChapters(MP4::ChapterList{
        MP4::Chapter("QT 1", 0),
        MP4::Chapter("QT 2", 20000LL)
      });
      CPPUNIT_ASSERT(f.save());

      const MP4::ChapterList nero = f.neroChapters();
      CPPUNIT_ASSERT_EQUAL(2U, nero.size());
      CPPUNIT_ASSERT_EQUAL(String("Nero 2"), nero[1].title());
      CPPUNIT_ASSERT_EQUAL(10000LL, nero[1].startTime());
    }
  }

};

CPPUNIT_TEST_SUITE_REGISTRATION(TestMP4);
