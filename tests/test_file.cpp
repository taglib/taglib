/***************************************************************************
    copyright           : (C) 2015 by Tsuda Kageyu
    email               : tsuda.kageyu@gmail.com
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

#include "tfile.h"
#include "plainfile.h"
#include <cppunit/extensions/HelperMacros.h>
#include "utils.h"

using namespace TagLib;

class TestFile : public CppUnit::TestFixture
{
  CPPUNIT_TEST_SUITE(TestFile);
  CPPUNIT_TEST(testFindInSmallFile);
  CPPUNIT_TEST(testRFindInSmallFile);
  CPPUNIT_TEST(testRFindAcrossBufferBoundary);
  CPPUNIT_TEST(testSeek);
  CPPUNIT_TEST(testTruncate);
  CPPUNIT_TEST(testOutOfBounds);
  CPPUNIT_TEST_SUITE_END();

public:

  void testFindInSmallFile()
  {
    ScopedFileCopy copy("empty", ".ogg");
    std::string name = copy.fileName();
    {
      PlainFile file(name.c_str());
      file.seek(0);
      file.writeBlock(ByteVector("0123456239", 10));
      file.truncate(10);
    }
    {
      PlainFile file(name.c_str());
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(10), file.length());

      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(2), file.find(ByteVector("23", 2)));
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(2), file.find(ByteVector("23", 2), 2));
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(7), file.find(ByteVector("23", 2), 3));

      file.seek(0);
      const ByteVector v = file.readBlock(file.length());
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(10), v.size());

      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(v.find("23")),    file.find("23"));
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(v.find("23", 2)), file.find("23", 2));
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(v.find("23", 3)), file.find("23", 3));
    }
  }

  void testRFindInSmallFile()
  {
    ScopedFileCopy copy("empty", ".ogg");
    std::string name = copy.fileName();
    {
      PlainFile file(name.c_str());
      file.seek(0);
      file.writeBlock(ByteVector("0123456239", 10));
      file.truncate(10);
    }
    {
      PlainFile file(name.c_str());
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(10), file.length());

      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(7), file.rfind(ByteVector("23", 2)));
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(7), file.rfind(ByteVector("23", 2), 7));
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(2), file.rfind(ByteVector("23", 2), 6));

      file.seek(0);
      const ByteVector v = file.readBlock(file.length());
      CPPUNIT_ASSERT_EQUAL(static_cast<unsigned int>(10), v.size());

      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(v.rfind("23")),    file.rfind("23"));
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(v.rfind("23", 7)), file.rfind("23", 7));
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(v.rfind("23", 6)), file.rfind("23", 6));
    }
  }

  void testRFindAcrossBufferBoundary()
  {
    ScopedFileCopy copy("empty", ".ogg");
    std::string name = copy.fileName();
    {
      PlainFile file(name.c_str());
      file.seek(0);
      file.writeBlock(ByteVector(3000, 'x'));
      file.truncate(3000);
    }
    {
      PlainFile file(name.c_str());
      for(offset_t pos = 0; pos <= 2996; ++pos) {
        file.seek(pos);
        file.writeBlock("OggS");
        CPPUNIT_ASSERT_EQUAL(pos, file.rfind("OggS"));
        CPPUNIT_ASSERT_EQUAL(pos, file.rfind("OggS", pos));
        file.seek(pos);
        file.writeBlock("xxxx");
      }

      file.seek(100);
      file.writeBlock("OggS");
      file.seek(1978);
      file.writeBlock("OggS");
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(1978), file.rfind("OggS"));
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(100), file.rfind("OggS", 1977));

      const ByteVector longPattern(1024, 'y');
      file.seek(1976);
      file.writeBlock(longPattern);
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(1976), file.rfind(longPattern));
    }
  }

  void testSeek()
  {
    ScopedFileCopy copy("empty", ".ogg");
    std::string name = copy.fileName();

    PlainFile f(name.c_str());
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(0), f.tell());
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(4328), f.length());

    f.seek(100, File::Beginning);
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(100), f.tell());
    f.seek(100, File::Current);
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(200), f.tell());
    f.seek(-300, File::Current);
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(200), f.tell());

    f.seek(-100, File::End);
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(4228), f.tell());
    f.seek(-100, File::Current);
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(4128), f.tell());
    f.seek(300, File::Current);
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(4428), f.tell());
  }

  void testOutOfBounds()
  {
    ScopedFileCopy copy("empty", ".ogg");
    std::string name = copy.fileName();

    PlainFile f(name.c_str());
    f.seek(0);
    f.writeBlock(ByteVector("abc", 3));
    f.truncate(3);

    f.insert(ByteVector("x", 1), -1, 0);
    f.insert(ByteVector("x", 1), 4, 0);
    f.insert(ByteVector("x", 1), 0, 4);
    f.insert(ByteVector("x", 1), 2, 2);
    f.removeBlock(-1, 1);
    f.removeBlock(4, 1);
    CPPUNIT_ASSERT_EQUAL(ByteVector("abc", 3), f.readAll());

    f.removeBlock(1, 100);
    CPPUNIT_ASSERT_EQUAL(ByteVector("a", 1), f.readAll());

    f.removeBlock(0, 1);
    f.insert(ByteVector(), 0, 0);
    CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(0), f.length());
  }

  void testTruncate()
  {
    ScopedFileCopy copy("empty", ".ogg");
    std::string name = copy.fileName();

    {
      PlainFile f(name.c_str());
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(4328), f.length());

      f.truncate(2000);
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(2000), f.length());
    }
    {
      PlainFile f(name.c_str());
      CPPUNIT_ASSERT_EQUAL(static_cast<offset_t>(2000), f.length());
    }
  }

};

CPPUNIT_TEST_SUITE_REGISTRATION(TestFile);
