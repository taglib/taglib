/***************************************************************************
    copyright           : (C) 2012 by Michael Helmling
    email               : helmling@mathematik.uni-kl.de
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

#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "taglib_config.h"
#include "tpropertymap.h"
#include "tag.h"
#include "id3v1tag.h"
#include "id3v2tag.h"
#include "commentsframe.h"
#include "textidentificationframe.h"
#include "unsynchronizedlyricsframe.h"
#include "urllinkframe.h"
#ifdef TAGLIB_WITH_APE
#include "apetag.h"
#endif
#ifdef TAGLIB_WITH_ASF
#include "asftag.h"
#endif
#ifdef TAGLIB_WITH_RIFF
#include "infotag.h"
#endif
#ifdef TAGLIB_WITH_MP4
#include "mp4tag.h"
#endif
#ifdef TAGLIB_WITH_VORBIS
#include "xiphcomment.h"
#endif
#ifdef TAGLIB_WITH_MATROSKA
#include "matroskatag.h"
#include "matroskasimpletag.h"
#endif
#include <cppunit/extensions/HelperMacros.h>
#include "utils.h"
#include "propertymapping.h"

using namespace TagLib;

namespace
{
  // The table in taglib/toolkit/propertymapping.dox.
  struct MappingTable
  {
    StringList header;            // "Key", then the format names
    std::vector<StringList> rows; // a key, then its name in each format

    unsigned int column(const String &format) const
    {
      const auto it = header.find(format);
      CPPUNIT_ASSERT_MESSAGE("No column " + format.to8Bit(true), it != header.end());
      return static_cast<unsigned int>(std::distance(header.begin(), it));
    }
  };

  void replaceAll(std::string &s, const std::string &from, const std::string &to)
  {
    for(size_t pos = 0; (pos = s.find(from, pos)) != std::string::npos; pos += to.size())
      s.replace(pos, from.size(), to);
  }

  MappingTable readMappingTable()
  {
    MappingTable table;
    std::istringstream file(reinterpret_cast<const char *>(propertyMappingDox));
    for(std::string line; std::getline(file, line);) {
      // Skip the text around the table and the line below its header.
      const size_t start = line.find_first_not_of(" \t");
      if(start == std::string::npos || line[start] != '|' ||
         line.find_first_not_of("|-: \t\r") == std::string::npos)
        continue;

      // Undo the Doxygen escapes and replace placeholders such as
      // \<description> with a sample text.
      for(size_t pos; (pos = line.find("\\<")) != std::string::npos;)
        line.replace(pos, line.find('>', pos) + 1 - pos, "SAMPLE");
      replaceAll(line, "\\----", "----");
      replaceAll(line, "&copy;", "\xC2\xA9");
      replaceAll(line, "%", "");

      // The bars at both ends leave an empty part before and after the cells.
      const StringList parts = String(line, String::UTF8).split("|");
      StringList cells;
      for(auto it = std::next(parts.begin()); it != std::prev(parts.end()); ++it)
        cells.append(it->stripWhiteSpace());

      if(table.header.isEmpty())
        table.header = cells;
      else {
        CPPUNIT_ASSERT_EQUAL_MESSAGE("Cells in row " + line,
                                     table.header.size(), cells.size());
        table.rows.push_back(cells);
      }
    }
    return table;
  }

  StringList sampleValue(const String &key)
  {
    // ID3v2 reads a number as an ID3v1 genre.
    if(key == "GENRE")
      return StringList("Jazz");
    // ASF stores these as GUIDs.
    if(StringList{"COLLECTIONGROUPID", "COLLECTIONID", "CONTENTID",
                  "MEDIACLASSPRIMARYID", "MEDIACLASSSECONDARYID"}.contains(key))
      return StringList("01234567-89AB-CDEF-0123-456789ABCDEF");
    // A number is also valid for the integer and boolean MP4 atoms.
    return StringList("1");
  }

  // The names a tag stores its items under, in the notation of the table.

  StringList nativeNames(const ID3v2::Tag &tag)
  {
    StringList names;
    for(const auto &frame : tag.frameList()) {
      String description;
      if(auto f = dynamic_cast<const ID3v2::UserTextIdentificationFrame *>(frame))
        description = f->description();
      else if(auto f = dynamic_cast<const ID3v2::CommentsFrame *>(frame))
        description = f->description();
      else if(auto f = dynamic_cast<const ID3v2::UnsynchronizedLyricsFrame *>(frame))
        description = f->description();
      else if(auto f = dynamic_cast<const ID3v2::UserUrlLinkFrame *>(frame))
        description = f->description();
      const String id(frame->frameID());
      names.append(description.isEmpty() ? id : id + ":" + description);
    }
    return names;
  }

#ifdef TAGLIB_WITH_RIFF
  StringList nativeNames(const RIFF::Info::Tag &tag)
  {
    StringList names;
    for(const auto &[id, _] : tag.fieldListMap())
      names.append(String(id));
    return names;
  }
#endif

#ifdef TAGLIB_WITH_MP4
  StringList nativeNames(const MP4::Tag &tag)
  {
    StringList names;
    for(const auto &[name, _] : tag.itemMap())
      names.append(name);
    return names;
  }
#endif

#ifdef TAGLIB_WITH_APE
  StringList nativeNames(const APE::Tag &tag)
  {
    StringList names;
    for(const auto &[_, item] : tag.itemListMap())
      names.append(item.key());
    return names;
  }
#endif

#ifdef TAGLIB_WITH_ASF
  StringList nativeNames(const ASF::Tag &tag)
  {
    StringList names;
    if(!tag.title().isEmpty())
      names.append("Title");
    if(!tag.artist().isEmpty())
      names.append("Author");
    if(!tag.copyright().isEmpty())
      names.append("Copyright");
    if(!tag.comment().isEmpty())
      names.append("Description");
    for(const auto &[name, _] : tag.attributeListMap())
      names.append(name);
    return names;
  }
#endif

#ifdef TAGLIB_WITH_VORBIS
  StringList nativeNames(const Ogg::XiphComment &tag)
  {
    StringList names;
    for(const auto &[name, _] : tag.fieldListMap())
      names.append(name);
    return names;
  }
#endif

#ifdef TAGLIB_WITH_MATROSKA
  StringList nativeNames(const Matroska::Tag &tag)
  {
    StringList names;
    for(const auto &simpleTag : tag.simpleTagsList())
      names.append(simpleTag.name() + "/" + String::number(simpleTag.targetTypeValue()));
    return names;
  }
#endif

  // Sets each key of the table on an empty tag of type T. Returns a line for
  // each key that is not stored under the name expectedName() gives, or not
  // read back unchanged, and for each cell that only repeats the name an empty
  // cell gives. expectedName() is called with the key and its cell in the
  // format's column, and returns an empty string for an unsupported key.
  template <typename T>
  String checkMappings(const MappingTable &table, const String &format,
                       String (*expectedName)(const String &key, const String &cell))
  {
    const String unsupported("(unsupported)");
    const unsigned int column = table.column(format);
    String mismatches;
    for(const auto &row : table.rows) {
      const String &key = row.front();
      PropertyMap props;
      props.insert(key, sampleValue(key));

      T tag;
      const bool rejected = tag.setProperties(props).contains(key);
      StringList stored = nativeNames(tag);
      if(rejected)
        stored.append(unsupported);

      const String expected = expectedName(key, row[column]);
      const String documented = expected.isEmpty() ? unsupported : expected;

      // An ID3v2 PCST frame is a flag without a value.
      if(format == "ID3v2" && key == "PODCAST")
        props[key] = StringList();

      if(stored.toString(", ") != documented)
        mismatches += format + " " + key + ": stored as " + stored.toString(", ") +
                      ", documented as " + documented + "\n";
      else if(!expected.isEmpty() && tag.properties() != props)
        mismatches += format + " " + key + ": reads back as " +
                      tag.properties().toString().stripWhiteSpace() + "\n";

      // The Key column is the name itself, the others list only exceptions.
      if(column > 0 && !row[column].isEmpty() &&
         expected == expectedName(key, String()))
        mismatches += format + " " + key + ": " + row[column] +
                      " is the default name, leave the cell empty\n";
    }
    return mismatches;
  }
}  // namespace

class TestPropertyMap : public CppUnit::TestFixture
{
  CPPUNIT_TEST_SUITE(TestPropertyMap);
  CPPUNIT_TEST(testInvalidKeys);
  CPPUNIT_TEST(testGetSetId3v1);
  CPPUNIT_TEST(testGetSetId3v2);
  CPPUNIT_TEST(testGetSet);
#ifdef TAGLIB_WITH_APE
  CPPUNIT_TEST(testGetSetApe);
#endif
#ifdef TAGLIB_WITH_ASF
  CPPUNIT_TEST(testGetSetAsf);
#endif
#ifdef TAGLIB_WITH_RIFF
  CPPUNIT_TEST(testGetSetInfo);
#endif
#ifdef TAGLIB_WITH_MP4
  CPPUNIT_TEST(testGetSetMp4);
#endif
#ifdef TAGLIB_WITH_VORBIS
  CPPUNIT_TEST(testGetSetXiphComment);
#endif
  CPPUNIT_TEST(testDocumentedMappings);
  CPPUNIT_TEST_SUITE_END();

public:
  void testInvalidKeys()
  {
    PropertyMap map1;
    CPPUNIT_ASSERT(map1.isEmpty());
    map1[L"\x00c4\x00d6\x00dc"].append("test");
    CPPUNIT_ASSERT_EQUAL(map1.size(), 1u);

    PropertyMap map2;
    map2[L"\x00c4\x00d6\x00dc"].append("test");
    CPPUNIT_ASSERT(map1 == map2);
    CPPUNIT_ASSERT(map1.contains(map2));

    map2["ARTIST"] = String("Test Artist");
    CPPUNIT_ASSERT(map1 != map2);
    CPPUNIT_ASSERT(map2.contains(map1));

    map2[L"\x00c4\x00d6\x00dc"].append("test 2");
    CPPUNIT_ASSERT(!map2.contains(map1));

  }

  template <typename T>
  void tagGetSet()
  {
    T tag;

    tag.setTitle("Test Title");
    tag.setArtist("Test Artist");
    tag.setAlbum("Test Album");
    tag.setYear(2015);
    tag.setTrack(10);

    {
      PropertyMap prop = tag.properties();
      CPPUNIT_ASSERT_EQUAL(String("Test Title"),  prop["TITLE"      ].front());
      CPPUNIT_ASSERT_EQUAL(String("Test Artist"), prop["ARTIST"     ].front());
      CPPUNIT_ASSERT_EQUAL(String("Test Album"),  prop["ALBUM"      ].front());
      CPPUNIT_ASSERT_EQUAL(String("2015"),        prop["DATE"       ].front());
      CPPUNIT_ASSERT_EQUAL(String("10"),          prop["TRACKNUMBER"].front());

      prop["TITLE"      ].front() = "Test Title 2";
      prop["ARTIST"     ].front() = "Test Artist 2";
      prop["TRACKNUMBER"].front() = "5";

      tag.setProperties(prop);
    }

    CPPUNIT_ASSERT_EQUAL(String("Test Title 2"),  tag.title());
    CPPUNIT_ASSERT_EQUAL(String("Test Artist 2"), tag.artist());
    CPPUNIT_ASSERT_EQUAL(5U, tag.track());
    CPPUNIT_ASSERT(!tag.isEmpty());

    PropertyMap props = tag.properties();
    CPPUNIT_ASSERT_EQUAL(StringList("Test Artist 2"), props.find("ARTIST")->second);
    CPPUNIT_ASSERT(props.find("COMMENT") == props.end());
    props.replace("ARTIST", StringList("Test Artist 3"));
    CPPUNIT_ASSERT_EQUAL(StringList("Test Artist 3"), props["ARTIST"]);

    PropertyMap eraseMap;
    eraseMap.insert("ARTIST", StringList());
    eraseMap.insert("ALBUM", StringList());
    eraseMap.insert("TITLE", StringList());
    props.erase(eraseMap);
    CPPUNIT_ASSERT_EQUAL(String("DATE=2015\nTRACKNUMBER=5\n"), props.toString());

    tag.setProperties(PropertyMap());

    CPPUNIT_ASSERT(tag.isEmpty());
    CPPUNIT_ASSERT(tag.properties().isEmpty());
    CPPUNIT_ASSERT_EQUAL(String(""), tag.title());
    CPPUNIT_ASSERT_EQUAL(String(""), tag.artist());
    CPPUNIT_ASSERT_EQUAL(String(""), tag.album());
    CPPUNIT_ASSERT_EQUAL(String(""), tag.comment());
    CPPUNIT_ASSERT_EQUAL(String(""), tag.genre());
    CPPUNIT_ASSERT_EQUAL(0U, tag.track());
    CPPUNIT_ASSERT(tag.isEmpty());
    CPPUNIT_ASSERT(tag.properties().isEmpty());
  }

  void testGetSetId3v1()
  {
    tagGetSet<ID3v1::Tag>();
  }

  void testGetSetId3v2()
  {
    tagGetSet<ID3v2::Tag>();
  }

#ifdef TAGLIB_WITH_VORBIS
  void testGetSetXiphComment()
  {
    tagGetSet<Ogg::XiphComment>();
  }
#endif

#ifdef TAGLIB_WITH_APE
  void testGetSetApe()
  {
    tagGetSet<APE::Tag>();
  }
#endif

#ifdef TAGLIB_WITH_ASF
  void testGetSetAsf()
  {
    tagGetSet<ASF::Tag>();
  }
#endif

#ifdef TAGLIB_WITH_MP4
  void testGetSetMp4()
  {
    tagGetSet<MP4::Tag>();
  }
#endif

#ifdef TAGLIB_WITH_RIFF
  void testGetSetInfo()
  {
    tagGetSet<RIFF::Info::Tag>();
  }
#endif

  void testGetSet()
  {
    PropertyMap props;
    props["Title"] = String("Test Title");
    StringList artists("Artist 1");
    artists.append("Artist 2");
    props.insert("Artist", artists);
    CPPUNIT_ASSERT_EQUAL(StringList("Test Title"), props.value("TITLE"));
    CPPUNIT_ASSERT_EQUAL(StringList("Test Title"), props.value("Title"));
    CPPUNIT_ASSERT_EQUAL(StringList("Test Title"), props["TITLE"]);
    CPPUNIT_ASSERT_EQUAL(StringList("Test Title"), props["Title"]);
    CPPUNIT_ASSERT(props.contains("title"));
    CPPUNIT_ASSERT_EQUAL(StringList("Test Title"), props.find("TITLE")->second);
    CPPUNIT_ASSERT_EQUAL(2U, props.size());
    CPPUNIT_ASSERT(!props.isEmpty());
    props.clear();
    CPPUNIT_ASSERT(props.isEmpty());
    CPPUNIT_ASSERT_EQUAL(StringList(), props.value("TITLE"));
    CPPUNIT_ASSERT_EQUAL(StringList(), props.value("Title"));
    CPPUNIT_ASSERT_EQUAL(artists, props.value("Title", artists));
    CPPUNIT_ASSERT(!props.contains("title"));
    CPPUNIT_ASSERT(props.find("TITLE") == props.end());
    CPPUNIT_ASSERT_EQUAL(0U, props.size());
    CPPUNIT_ASSERT(props.isEmpty());
    CPPUNIT_ASSERT_EQUAL(StringList(), props["TITLE"]);
    CPPUNIT_ASSERT_EQUAL(StringList(), props["Title"]);
    CPPUNIT_ASSERT(props.contains("title"));
    CPPUNIT_ASSERT(props.find("TITLE") != props.end());
    CPPUNIT_ASSERT_EQUAL(1U, props.size());
    CPPUNIT_ASSERT(!props.isEmpty());
  }

  void testDocumentedMappings()
  {
    // Each format's rule for keys without a name in its column follows the
    // notes above the table.
    const MappingTable table = readMappingTable();
    CPPUNIT_ASSERT(!table.rows.empty());

    String mismatches;
#ifdef TAGLIB_WITH_VORBIS
    // Vorbis Comments use the names in the Key column.
    mismatches += checkMappings<Ogg::XiphComment>(table, "Key",
      [](const String &key, const String &) { return key; });
#endif
    mismatches += checkMappings<ID3v2::Tag>(table, "ID3v2",
      [](const String &key, const String &cell) {
        return cell.isEmpty() ? "TXXX:" + key : cell;
      });
#ifdef TAGLIB_WITH_RIFF
    mismatches += checkMappings<RIFF::Info::Tag>(table, "RIFF",
      [](const String &, const String &cell) { return cell; });
#endif
#ifdef TAGLIB_WITH_MP4
    mismatches += checkMappings<MP4::Tag>(table, "MP4",
      [](const String &key, const String &cell) {
        return cell.isEmpty() ? "----:com.apple.iTunes:" + key : cell;
      });
#endif
#ifdef TAGLIB_WITH_APE
    mismatches += checkMappings<APE::Tag>(table, "APE",
      [](const String &key, const String &cell) {
        return cell.isEmpty() ? key : cell;
      });
#endif
#ifdef TAGLIB_WITH_ASF
    mismatches += checkMappings<ASF::Tag>(table, "ASF",
      [](const String &, const String &cell) { return cell; });
#endif
#ifdef TAGLIB_WITH_MATROSKA
    mismatches += checkMappings<Matroska::Tag>(table, "Matroska",
      [](const String &key, const String &cell) {
        const String name = cell.isEmpty() ? key : cell;
        return name.find("/") == -1 ? name + "/30" : name;
      });
#endif
    CPPUNIT_ASSERT_EQUAL(String(), mismatches);
  }

};

CPPUNIT_TEST_SUITE_REGISTRATION(TestPropertyMap);
