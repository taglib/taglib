/**************************************************************************
    copyright            : (C) 2007,2011 by Lukáš Lalinský
    email                : lalinsky@gmail.com
 **************************************************************************/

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

#include "mp4tag.h"

#include <limits>
#include <optional>
#include <utility>

#include "tdebug.h"
#include "tpropertymap.h"
#include "mp4itemfactory.h"
#include "mp4atom.h"
#include "mp4coverart.h"
#include "mp4stem.h"

using namespace TagLib;

namespace {
  using KeyedItemNames = Map<unsigned int, String>;

  const Map<String, ByteVector> keyedFields {
    {"\251alb", "album"},
    {"\251ART", "artist"},
    {"\251cmt", "comment"},
    {"\251wrt", "composer"},
    {"cprt",    "copyright"},
    {"\251day", "creationdate"},
    {"desc",    "description"},
    {"\251enc", "encoder"},
    {"\251gen", "genre"},
    {"keyw",    "keywords"},
    {"\251too", "software"},
    {"\251nam", "title"}
  };

  // Keys without a QuickTime name, most of them as written by FFmpeg.
  const Map<String, ByteVector> otherKeyedFields {
    {"covr",    "com.apple.quicktime.artwork"},
    {"rate",    "rate"},
    {"aART",    "album_artist"},
    {"trkn",    "track"},
    {"disk",    "disc"},
    {"cpil",    "compilation"},
    {"\251lyr", "lyrics"},
    {"\251grp", "grouping"},
    {"sonm",    "sort_name"},
    {"soar",    "sort_artist"},
    {"soal",    "sort_album"},
    {"soaa",    "sort_album_artist"},
    {"soco",    "sort_composer"},
    {"sosn",    "sort_show"},
    {"tvsh",    "show"},
    {"tvnn",    "network"},
    {"tven",    "episode_id"},
    {"tves",    "episode_sort"},
    {"tvsn",    "season_number"},
    {"catg",    "category"},
    {"pcst",    "podcast"},
    {"pgap",    "gapless_playback"},
    {"egid",    "episode_uid"}
  };

  constexpr char freeFormPrefix[] = "----:com.apple.iTunes:";
  constexpr unsigned int maxKeyedNameSize = 255;

  // Gives access to the functions which do not depend on the atom name, which
  // is an index in keyed metadata.
  class KeyedItemFactory final : public MP4::ItemFactory
  {
  public:
    using ItemFactory::parseCovr;
    using ItemFactory::renderText;
  };

  ByteVector toLower(ByteVector key)
  {
    for(auto &c : key) {
      if(c >= 'A' && c <= 'Z')
        c += 'a' - 'A';
    }
    return key;
  }

  // Returns the name of the item stored under a key, empty if there is none.
  // The case of the key is ignored.
  String itemNameForKey(const MP4::ItemFactory *factory, const ByteVector &key)
  {
    const ByteVector lowerKey = toLower(key);
    for(const auto &[name, field] : keyedFields) {
      if(lowerKey == field || lowerKey == ByteVector("com.apple.quicktime.") + field)
        return name;
    }
    // FFmpeg writes the year as "date".
    if(lowerKey == "date")
      return "\251day";
    for(const auto &[name, field] : otherKeyedFields) {
      if(lowerKey == field)
        return name;
    }
    // FFmpeg uses "rating" for the content advisory, not for a rating.
    if(lowerKey == "rating")
      return String();

    // Other keys are named after their property, so that setting or removing
    // the property finds the item. This does not work for non-ASCII names.
    const String text(key, String::UTF8);
    if(!text.isAscii())
      return String();
    const String property =
      factory->propertyKeyForName((freeFormPrefix + text).data(String::Latin1)).upper();
    return String(factory->nameForPropertyKey(property), String::Latin1);
  }

  // Returns the key used to store an item, empty if it has no keyed form.
  ByteVector keyForItemName(const MP4::ItemFactory *factory, const String &name)
  {
    if(keyedFields.contains(name))
      return keyedFields.value(name);
    if(otherKeyedFields.contains(name))
      return otherKeyedFields.value(name);

    ByteVector key;
    if(name.startsWith(freeFormPrefix)) {
      key = name.substr(std::size(freeFormPrefix) - 1).data(String::UTF8);
      // A name which is the key of another field would be read as that field.
      if(!itemNameForKey(factory, key).startsWith(freeFormPrefix))
        return ByteVector();
    }
    else {
      key = toLower(factory->propertyKeyForName(name.data(String::Latin1)).data(String::UTF8));
    }
    return key.size() <= maxKeyedNameSize ? key : ByteVector();
  }

  // Returns the item for the content of a keyed atom, with the same type as if
  // it was parsed from an atom called name.
  MP4::Item parseKeyedItem(const MP4::ItemFactory *factory, const String &name,
                           const MP4::Atom *atom, const ByteVector &data)
  {
    if(name == "covr")
      return KeyedItemFactory::parseCovr(atom, data).second;

    MP4::Item item = factory->parseItem(atom, data).second;
    if(!item.isValid() || keyedFields.contains(name) || name == "rate")
      return item;
    if(name.startsWith(freeFormPrefix)) {
      item.setAtomDataType(MP4::TypeUTF8);
      return item;
    }
    const String property = factory->propertyKeyForName(name.data(String::Latin1));
    return factory->itemFromProperty(property, item.toStringList()).second;
  }

  // Returns the content of the keyed atom for an item, which is empty if the
  // item has no value, or nothing if the item cannot be stored.
  std::optional<ByteVector> renderKeyedItem(const MP4::ItemFactory *factory,
                                            const String &name, const MP4::Item &item)
  {
    const auto type = item.type();
    ByteVector rendered;
    if(keyedFields.contains(name) || name == "covr") {
      if(type != (name == "covr" ? MP4::Item::Type::CoverArtList
                                 : MP4::Item::Type::StringList))
        return std::nullopt;
      rendered = factory->renderItem(name, item);
    }
    else {
      StringList values = item.toStringList();
      if(name == "rate" && type == MP4::Item::Type::Int) {
        values = String::number(item.toInt());
      }
      else if(name == "rate" || name.startsWith(freeFormPrefix)) {
        if(type != MP4::Item::Type::StringList ||
           (item.atomDataType() != MP4::TypeUTF8 &&
            item.atomDataType() != MP4::TypeUndefined))
          return std::nullopt;
      }
      else {
        const auto [property, propertyValues] =
          factory->itemToProperty(name.data(String::Latin1), item);
        // An item of an unexpected type would not be read back.
        if(property.isEmpty() ||
           factory->itemFromProperty(property, propertyValues).second != item)
          return std::nullopt;
        values = propertyValues;
      }
      rendered = KeyedItemFactory::renderText(ByteVector(4, '\0'), values);
    }
    if(rendered.size() < 8)
      return std::nullopt;
    return rendered.mid(8);
  }

  std::optional<KeyedItemNames> keyedItemNames(TagLib::File *file, MP4::Atom *meta,
                                               const MP4::ItemFactory *factory,
                                               std::optional<unsigned int> *entryCount = nullptr)
  {
    auto *handler = meta->find("hdlr");
    if(!handler || handler->length() < 20)
      return std::nullopt;
    file->seek(handler->offset() + 16);
    if(file->readBlock(4) != "mdta")
      return std::nullopt;

    KeyedItemNames names;
    auto *keys = meta->find("keys");
    if(!keys || keys->length() < 16)
      return names;

    // ilst atom names are one-based indices into the keys table.
    file->seek(keys->offset() + 12);
    const auto count = file->readBlock(4).toUInt();
    const auto end = keys->offset() + keys->length();
    auto pos = file->tell();
    unsigned int i = 0;
    for(; i < count && end - pos >= 8; ++i) {
      file->seek(pos);
      const ByteVector header = file->readBlock(8);
      const auto size = header.toUInt();
      if(size < 8 || static_cast<offset_t>(size) > end - pos)
        break;
      if(header.mid(4, 4) == "mdta" && size - 8 <= maxKeyedNameSize) {
        if(const auto name = itemNameForKey(factory, file->readBlock(size - 8));
           !name.isEmpty())
          names[i + 1] = name;
      }
      pos += size;
    }
    if(entryCount && i == count && pos == end)
      *entryCount = count;
    return names;
  }

  // Size of the header of an atom, which is followed by its content: 16 if
  // the atom has a 64-bit size, otherwise 8.
  offset_t atomHeaderSize(TagLib::File *file, const MP4::Atom *atom)
  {
    file->seek(atom->offset());
    return file->readBlock(4).toUInt() == 1 ? 16 : 8;
  }
}  // namespace

class MP4::Tag::TagPrivate
{
public:
  TagPrivate(const ItemFactory *itemFactory) :
    factory(itemFactory ? itemFactory
                        : ItemFactory::instance())
  {
  }

  ~TagPrivate() = default;

  const ItemFactory *factory;
  TagLib::File *file { nullptr };
  Atoms *atoms { nullptr };
  ItemMap items;
  std::optional<ItemMap> originalKeyedItems;
};

MP4::Tag::Tag() :
  d(std::make_unique<TagPrivate>(ItemFactory::instance()))
{
}

MP4::Tag::Tag(TagLib::File *file, MP4::Atoms *atoms,
              const MP4::ItemFactory *factory) :
  d(std::make_unique<TagPrivate>(factory))
{
  d->file = file;
  d->atoms = atoms;

  auto *meta = atoms->find("moov", "udta", "meta");
  const auto names = meta ? keyedItemNames(file, meta, d->factory) : std::nullopt;
  const MP4::Atom *ilst = meta ? meta->find("ilst") : nullptr;
  if(ilst) {
    for(const auto &atom : ilst->children()) {
      const String keyedName = names ? names->value(atom->name().toUInt()) : String();
      if(names && keyedName.isEmpty())
        continue;
      file->seek(atom->offset() + 8);
      ByteVector data = d->file->readBlock(atom->length() - 8);
      if(names) {
        if(const auto itm = parseKeyedItem(d->factory, keyedName, atom, data);
           itm.isValid()) {
          addItem(keyedName, itm);
        }
      }
      else if(const auto &[name, itm] = d->factory->parseItem(atom, data);
              itm.isValid()) {
        addItem(name, itm);
      }
    }
  }

  const MP4::Atom *stem = atoms->find("moov", "udta", "stem");
  if(stem) {
    file->seek(stem->offset() + 8);
    ByteVector data = d->file->readBlock(stem->length() - 8);
    if(const auto &[name, itm] = d->factory->parseItem(stem, data);
       itm.isValid()) {
      addItem(name, itm);
    }
  }
  if(names)
    d->originalKeyedItems = d->items;
}

MP4::Tag::~Tag() = default;

ByteVector
MP4::Tag::padIlst(const ByteVector &data, int length) const
{
  if(length == -1) {
    length = ((data.size() + 1023) & ~1023) - data.size();
  }
  return renderAtom("free", ByteVector(length, '\1'));
}

ByteVector
MP4::Tag::renderAtom(const ByteVector &name, const ByteVector &data) const
{
  return ByteVector::fromUInt(data.size() + 8) + name + data;
}

bool
MP4::Tag::save()
{
  if(d->originalKeyedItems)
    return d->items == *d->originalKeyedItems || saveKeyed();

  ByteVector ilstData, stemData;
  for(const auto &[name, itm] : std::as_const(d->items)) {
    if(name == "stem"){
      stemData.append(d->factory->renderItem(name, itm));
    } else {
      ilstData.append(d->factory->renderItem(name, itm));
    }
  }
  ilstData = renderAtom("ilst", ilstData);

  AtomList path = d->atoms->path("moov", "udta", "meta", "ilst");
  if(path.size() == 4) {
    saveExisting(ilstData, path);
  }
  else {
    ByteVector metaData = renderAtom("meta", ByteVector(4, '\0') +
                      renderAtom("hdlr", ByteVector(8, '\0') + ByteVector("mdirappl") +
                                ByteVector(9, '\0')) +
                      ilstData + padIlst(ilstData));
    saveNew(metaData);
  }

  path = d->atoms->path("moov", "udta", "stem");
  if(path.size() == 3) {
    saveExisting(stemData, path);
  } else if (!stemData.isEmpty()) {
    saveNew(stemData);
  }

  return true;
}

bool
MP4::Tag::saveKeyed()
{
  const auto &original = *d->originalKeyedItems;

  auto path = d->atoms->path("moov", "udta", "meta", "ilst");
  if(path.size() != 4)
    return false;
  auto *meta = path[2];
  std::optional<unsigned int> count;
  const auto names = keyedItemNames(d->file, meta, d->factory, &count);
  if(!names || !count)
    return false;

  Map<String, unsigned int> indices;
  for(const auto &[index, name] : *names) {
    if(!indices.contains(name))
      indices[name] = index;
  }
  // Free-form items are matched by the name their key is read as, because
  // names differing only in case share a key. The edited one is preferred.
  ItemMap items;
  Map<String, ByteVector> itemKeys;
  for(const auto &[name, item] : std::as_const(d->items)) {
    const auto key = keyForItemName(d->factory, name);
    const String keyedName = key.isEmpty() ? name : itemNameForKey(d->factory, key);
    Item keyedItem = item;
    if(keyedName.startsWith(freeFormPrefix) && item.type() == Item::Type::StringList &&
       item.atomDataType() == TypeUndefined)
      keyedItem.setAtomDataType(TypeUTF8);
    if(!items.contains(keyedName) ||
       (original.contains(keyedName) && items.value(keyedName) == original.value(keyedName))) {
      items[keyedName] = keyedItem;
      itemKeys[keyedName] = key;
    }
  }

  // An empty replacement removes the value but leaves its key index reserved.
  Map<String, ByteVector> changes;
  ByteVector extraKeys;
  for(const auto &[name, item] : original) {
    if(!items.contains(name) && !keyForItemName(d->factory, name).isEmpty())
      changes[name] = ByteVector();
  }
  for(const auto &[name, item] : std::as_const(items)) {
    if(original.contains(name) && original.value(name) == item)
      continue;
    const auto key = itemKeys.value(name);
    if(key.isEmpty())
      continue;
    const auto rendered = renderKeyedItem(d->factory, name, item);
    if(!rendered)
      return false;
    if(!rendered->isEmpty() && !indices.contains(name)) {
      extraKeys.append(renderAtom("mdta", key));
      indices[name] = ++*count;
    }
    changes[name] = *rendered;
  }

  if(changes.isEmpty())
    return true;

  ByteVector ilst;
  auto missing = changes;
  for(const auto *child : path.back()->children()) {
    const auto name = names->value(child->name().toUInt());
    if(changes.contains(name)) {
      const auto data = changes.value(name);
      if(!data.isEmpty())
        ilst.append(renderAtom(child->name(), data));
      missing.erase(name);
    }
    else {
      if(static_cast<unsigned long long>(child->length()) >
         static_cast<unsigned long long>(std::numeric_limits<unsigned int>::max() - ilst.size()))
        return false;
      d->file->seek(child->offset());
      const auto bytes = d->file->readBlock(child->length());
      if(static_cast<offset_t>(bytes.size()) != child->length())
        return false;
      ilst.append(bytes);
    }
  }
  for(const auto &[name, data] : std::as_const(missing)) {
    if(!data.isEmpty())
      ilst.append(renderAtom(ByteVector::fromUInt(indices.value(name)), data));
  }

  if(!extraKeys.isEmpty()) {
    const auto keys = d->atoms->path("moov", "udta", "meta", "keys");
    const auto length = keys.back()->length();
    if(length < 16 || static_cast<unsigned long long>(length) >
       static_cast<unsigned long long>(std::numeric_limits<unsigned int>::max() - extraKeys.size()))
      return false;
    d->file->seek(keys.back()->offset() + 8);
    const auto payload = d->file->readBlock(length - 8);
    if(static_cast<offset_t>(payload.size()) != length - 8)
      return false;
    saveExisting(renderAtom("keys", payload.mid(0, 4) + ByteVector::fromUInt(*count) +
                            payload.mid(8) + extraKeys), keys);
    d->atoms->read(d->file);
    path = d->atoms->path("moov", "udta", "meta", "ilst");
    if(path.size() != 4)
      return false;
  }
  saveExisting(renderAtom("ilst", ilst), path);
  d->atoms->read(d->file);
  d->items = items;
  d->originalKeyedItems = d->items;
  return true;
}

bool
MP4::Tag::strip()
{
  d->items.clear();
  d->originalKeyedItems.reset();

  AtomList path = d->atoms->path("moov", "udta", "meta", "ilst");
  if(path.size() == 4) {
    saveExisting(ByteVector(), path);
  }

  path = d->atoms->path("moov", "udta", "stem");
  if(path.size() == 3) {
    saveExisting(ByteVector(), path);
  }

  return true;
}

void
MP4::Tag::updateParents(const AtomList &path, offset_t delta, int ignore)
{
  if(static_cast<int>(path.size()) <= ignore)
    return;

  auto itEnd = path.end();
  std::advance(itEnd, 0 - ignore);

  for(auto it = path.begin(); it != itEnd; ++it) {
    d->file->seek((*it)->offset());
    long size = d->file->readBlock(4).toUInt();
    // 64-bit
    if (size == 1) {
      d->file->seek(4, File::Current); // Skip name
      long long longSize = d->file->readBlock(8).toLongLong();
      // Seek the offset of the 64-bit size
      d->file->seek((*it)->offset() + 8);
      d->file->writeBlock(ByteVector::fromLongLong(longSize + delta));
    }
    // 32-bit
    else {
      d->file->seek((*it)->offset());
      d->file->writeBlock(ByteVector::fromUInt(static_cast<unsigned int>(size + delta)));
    }
  }
}

void
MP4::Tag::updateOffsets(offset_t delta, offset_t offset)
{
  if(MP4::Atom *moov = d->atoms->find("moov")) {
    const MP4::AtomList stco = moov->findall("stco", true);
    for(const auto &atom : stco) {
      if(atom->offset() > offset) {
        atom->addToOffset(delta);
      }
      if(atom->length() < 16) {
        continue;
      }
      d->file->seek(atom->offset() + 12);
      ByteVector data = d->file->readBlock(atom->length() - 12);
      unsigned int count = data.toUInt();
      d->file->seek(atom->offset() + 16);
      unsigned int pos = 4;
      const unsigned int maxPos = data.size() - 4;
      while(count-- && pos <= maxPos) {
        auto o = static_cast<offset_t>(data.toUInt(pos));
        if(o > offset) {
          o += delta;
        }
        d->file->writeBlock(ByteVector::fromUInt(static_cast<unsigned int>(o)));
        pos += 4;
      }
    }

    const MP4::AtomList co64 = moov->findall("co64", true);
    for(const auto &atom : co64) {
      if(atom->offset() > offset) {
        atom->addToOffset(delta);
      }
      if(atom->length() < 20) {
        continue;
      }
      d->file->seek(atom->offset() + 12);
      ByteVector data = d->file->readBlock(atom->length() - 12);
      unsigned int count = data.toUInt();
      d->file->seek(atom->offset() + 16);
      unsigned int pos = 4;
      const unsigned int maxPos = data.size() - 8;
      while(count-- && pos <= maxPos) {
        long long o = data.toLongLong(pos);
        if(o > offset) {
          o += delta;
        }
        d->file->writeBlock(ByteVector::fromLongLong(o));
        pos += 8;
      }
    }
  }

  // A fragmented file has a moof for each fragment.
  for(const MP4::Atom *moof : d->atoms->atoms()) {
    if(moof->name() != "moof") {
      continue;
    }
    const MP4::AtomList tfhd = moof->findall("tfhd", true);
    for(const auto &atom : tfhd) {
      if(atom->offset() > offset) {
        atom->addToOffset(delta);
      }
      if(atom->length() < 24) {
        continue;
      }
      d->file->seek(atom->offset() + 9);
      ByteVector data = d->file->readBlock(atom->length() - 9);
      if(const unsigned int flags = data.toUInt(0, 3, true);
         flags & 1) {
        long long o = data.toLongLong(7U);
        if(o > offset) {
          o += delta;
        }
        d->file->seek(atom->offset() + 16);
        d->file->writeBlock(ByteVector::fromLongLong(o));
      }
    }
  }
}

void
MP4::Tag::saveNew(ByteVector data)
{
  AtomList path = d->atoms->path("moov", "udta");
  if(path.size() != 2) {
    path = d->atoms->path("moov");
    data = renderAtom("udta", data);
  }

  offset_t offset = path.back()->offset() +
                   atomHeaderSize(d->file, path.back());
  d->file->insert(data, offset, 0);

  updateParents(path, data.size());
  updateOffsets(data.size(), offset);

  // Insert the newly created atoms into the tree to keep it up-to-date.

  d->file->seek(offset);
  path.back()->prependChild(new Atom(d->file));
}

void
MP4::Tag::saveExisting(ByteVector data, const AtomList &path)
{
  auto it = path.end();

  MP4::Atom *ilst = *(--it);
  offset_t offset = ilst->offset();
  offset_t length = ilst->length();

  MP4::Atom *meta = *(--it);
  auto index = meta->children().cfind(ilst);

  // check if there is an atom before 'ilst', and possibly use it as padding
  if(index != meta->children().cbegin()) {
    auto prevIndex = std::prev(index);
    if(const MP4::Atom *prev = *prevIndex; prev->name() == "free") {
      offset = prev->offset();
      length += prev->length();
    }
  }
  // check if there is an atom after 'ilst', and possibly use it as padding
  auto nextIndex = std::next(index);
  if(nextIndex != meta->children().cend()) {
    if(const MP4::Atom *next = *nextIndex; next->name() == "free") {
      length += next->length();
    }
  }

  offset_t delta = data.size() - length;
  if(!data.isEmpty()) {
    if(delta > 0 || (delta < 0 && delta > -8)) {
      data.append(padIlst(data));
      delta = data.size() - length;
    }
    else if(delta < 0) {
      data.append(padIlst(data, static_cast<int>(-delta - 8)));
      delta = 0;
    }

    d->file->insert(data, offset, length);

    if(delta) {
      updateParents(path, delta, 1);
      updateOffsets(delta, offset);
    }
  }
  else {
    // Strip meta if data is empty, only the case when called from strip().
    if(MP4::Atom *udta = *std::prev(it); udta->removeChild(meta)) {
      offset = meta->offset();
      delta = - meta->length();
      d->file->removeBlock(meta->offset(), meta->length());
      delete meta;

      if(delta) {
        updateParents(path, delta, 2);
        updateOffsets(delta, offset);
      }
    }
  }
}

String
MP4::Tag::title() const
{
  if(d->items.contains("\251nam"))
    return d->items["\251nam"].toStringList().toString(", ");
  return String();
}

String
MP4::Tag::artist() const
{
  if(d->items.contains("\251ART"))
    return d->items["\251ART"].toStringList().toString(", ");
  return String();
}

String
MP4::Tag::album() const
{
  if(d->items.contains("\251alb"))
    return d->items["\251alb"].toStringList().toString(", ");
  return String();
}

String
MP4::Tag::comment() const
{
  if(d->items.contains("\251cmt"))
    return d->items["\251cmt"].toStringList().toString(", ");
  return String();
}

String
MP4::Tag::genre() const
{
  if(d->items.contains("\251gen"))
    return d->items["\251gen"].toStringList().toString(", ");
  return String();
}

unsigned int
MP4::Tag::year() const
{
  if(d->items.contains("\251day"))
    return d->items["\251day"].toStringList().toString().toInt();
  return 0;
}

unsigned int
MP4::Tag::track() const
{
  if(d->items.contains("trkn"))
    return d->items["trkn"].toIntPair().first;
  return 0;
}

void
MP4::Tag::setTitle(const String &value)
{
  setTextItem("\251nam", value);
}

void
MP4::Tag::setArtist(const String &value)
{
  setTextItem("\251ART", value);
}

void
MP4::Tag::setAlbum(const String &value)
{
  setTextItem("\251alb", value);
}

void
MP4::Tag::setComment(const String &value)
{
  setTextItem("\251cmt", value);
}

void
MP4::Tag::setGenre(const String &value)
{
  setTextItem("\251gen", value);
}

void
MP4::Tag::setTextItem(const String &key, const String &value)
{
  if (!value.isEmpty()) {
    d->items[key] = StringList(value);
  } else {
    d->items.erase(key);
  }
}

void
MP4::Tag::setYear(unsigned int value)
{
  if (value == 0) {
    d->items.erase("\251day");
  }
  else {
    d->items["\251day"] = StringList(String::number(value));
  }
}

void
MP4::Tag::setTrack(unsigned int value)
{
  if (value == 0) {
    d->items.erase("trkn");
  }
  else {
    d->items["trkn"] = MP4::Item(value, 0);
  }
}

bool MP4::Tag::isEmpty() const
{
  return d->items.isEmpty();
}

const MP4::ItemMap &MP4::Tag::itemMap() const
{
  return d->items;
}

MP4::Item MP4::Tag::item(const String &key) const
{
  return d->items[key];
}

void MP4::Tag::setItem(const String &key, const Item &value)
{
  d->items[key] = value;
}

void MP4::Tag::removeItem(const String &key)
{
  d->items.erase(key);
}

bool MP4::Tag::contains(const String &key) const
{
  return d->items.contains(key);
}

PropertyMap MP4::Tag::properties() const
{
  PropertyMap props;
  for(const auto &[k, t] : std::as_const(d->items)) {
    if(auto [key, val] = d->factory->itemToProperty(k.data(String::Latin1), t);
       !key.isEmpty()) {
      props[key] = val;
    }
    else {
      props.addUnsupportedData(k);
    }
  }
  return props;
}

void MP4::Tag::removeUnsupportedProperties(const StringList &props)
{
  for(const auto &prop : props)
    d->items.erase(prop);
}

PropertyMap MP4::Tag::setProperties(const PropertyMap &props)
{
  const PropertyMap origProps = properties();
  for(const auto &[prop, _] : origProps) {
    if(!props.contains(prop) || props[prop].isEmpty()) {
      d->items.erase(d->factory->nameForPropertyKey(prop));
    }
  }

  PropertyMap ignoredProps;
  for(const auto &[prop, val] : props) {
    if(auto [name, itm] = d->factory->itemFromProperty(prop, val);
       itm.isValid()) {
      d->items[name] = itm;
    }
    else {
      ignoredProps.insert(prop, val);
    }
  }

  return ignoredProps;
}

StringList MP4::Tag::complexPropertyKeys() const
{
  StringList keys;
  if(d->items.contains("covr")) {
    keys.append("PICTURE");
  }
  if(d->items.contains("stem")) {
    keys.append("STEM");
  }
  return keys;
}

List<VariantMap> MP4::Tag::complexProperties(const String &key) const
{
  List<VariantMap> props;
  const String uppercaseKey = key.upper();
  if(uppercaseKey == "PICTURE") {
    const CoverArtList pictures = d->items.value("covr").toCoverArtList();
    for(const CoverArt &picture : pictures) {
      String mimeType = "image/";
      switch(picture.format()) {
      case CoverArt::BMP:
        mimeType.append("bmp");
        break;
      case CoverArt::JPEG:
        mimeType.append("jpeg");
        break;
      case CoverArt::GIF:
        mimeType.append("gif");
        break;
      case CoverArt::PNG:
        mimeType.append("png");
        break;
      case CoverArt::Unknown:
        break;
      }

      VariantMap property;
      property.insert("data", picture.data());
      property.insert("mimeType", mimeType);
      props.append(property);
    }
  }
  else if(uppercaseKey == "STEM" && d->items.contains("stem")) {
    const Stem stem = d->items.value("stem").toStem();

    VariantMap property;
    property.insert("manifest", stem.data());
    props.append(property);
  }
  return props;
}

bool MP4::Tag::setComplexProperties(const String &key, const List<VariantMap> &value)
{
  const String uppercaseKey = key.upper();
  if(uppercaseKey == "PICTURE") {
    CoverArtList pictures;
    for(const auto &property : value) {
      auto mimeType = property.value("mimeType").value<String>();
      CoverArt::Format format;
      if(mimeType == "image/bmp") {
        format = CoverArt::BMP;
      } else if(mimeType == "image/png") {
        format = CoverArt::PNG;
      } else if(mimeType == "image/gif") {
        format = CoverArt::GIF;
      } else if(mimeType == "image/jpeg") {
        format = CoverArt::JPEG;
      } else {
        format = CoverArt::Unknown;
      }
      pictures.append(CoverArt(format, property.value("data").value<ByteVector>()));
    }
    d->items["covr"] = pictures;
  }
  else if(uppercaseKey == "STEM") {
    if (!value.isEmpty()) {
      d->items["stem"] = Stem(value.front().value("manifest").value<ByteVector>());
    } else {
      d->items.erase("stem");
    }
  }
  else {
    return false;
  }
  return true;
}

void MP4::Tag::addItem(const String &name, const Item &value)
{
  if(!d->items.contains(name)) {
    d->items.insert(name, value);
  }
  else {
    debug("MP4: Ignoring duplicate atom \"" + name + "\"");
  }
}
