/**************************************************************************
    copyright            : (C) 2007 by Lukáš Lalinský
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

#include "mp4file.h"

#include "tdebug.h"
#include "tpropertymap.h"
#include "tagutils.h"

#include "mp4itemfactory.h"
#include "mp4nerochapterlist.h"
#include "mp4qtchapterlist.h"

using namespace TagLib;

class MP4::File::FilePrivate
{
public:
  FilePrivate(const MP4::ItemFactory *mp4ItemFactory)
        : itemFactory(mp4ItemFactory ? mp4ItemFactory
                                     : MP4::ItemFactory::instance())
  {
  }

  ~FilePrivate() = default;

  const ItemFactory *itemFactory;
  std::unique_ptr<MP4::Tag> tag;
  std::unique_ptr<MP4::Atoms> atoms;
  std::unique_ptr<MP4::Properties> properties;
  std::unique_ptr<MP4::NeroChapterList> neroChapterList;
  std::unique_ptr<MP4::QtChapterList> qtChapterList;
  // Saving can move atoms without updating all offsets of the parsed tree.
  bool atomsStale = false;
};

////////////////////////////////////////////////////////////////////////////////
// static members
////////////////////////////////////////////////////////////////////////////////

bool MP4::File::isSupported(IOStream *stream)
{
  // An MP4 file has to have an "ftyp" box first.

  const ByteVector id = Utils::readHeader(stream, 8, false);
  return id.containsAt("ftyp", 4);
}

////////////////////////////////////////////////////////////////////////////////
// public members
////////////////////////////////////////////////////////////////////////////////

MP4::File::File(FileName file, bool readProperties, AudioProperties::ReadStyle,
                ItemFactory *itemFactory) :
  TagLib::File(file),
  d(std::make_unique<FilePrivate>(itemFactory))
{
  if(isOpen())
    read(readProperties);
}

MP4::File::File(IOStream *stream, bool readProperties, AudioProperties::ReadStyle,
                ItemFactory *itemFactory) :
  TagLib::File(stream),
  d(std::make_unique<FilePrivate>(itemFactory))
{
  if(isOpen())
    read(readProperties);
}

MP4::File::~File() = default;

MP4::Tag *MP4::File::tag() const
{
  return d->tag.get();
}

PropertyMap MP4::File::properties() const
{
  return d->tag ? d->tag->properties() : PropertyMap();
}

void MP4::File::removeUnsupportedProperties(const StringList &properties)
{
  if(d->tag)
    d->tag->removeUnsupportedProperties(properties);
}

PropertyMap MP4::File::setProperties(const PropertyMap &properties)
{
  return d->tag ? d->tag->setProperties(properties) : properties;
}

MP4::Properties *MP4::File::audioProperties() const
{
  return d->properties.get();
}

MP4::ChapterList MP4::File::neroChapters()
{
  if(d->atomsStale)
    return getChaptersLazy(d->neroChapterList, this);
  return getChaptersLazy(d->neroChapterList, this, d->atoms.get());
}

void MP4::File::setNeroChapters(const ChapterList& chapters)
{
  setChaptersLazy(d->neroChapterList, chapters);
}

MP4::ChapterList MP4::File::qtChapters()
{
  if(d->atomsStale)
    return getChaptersLazy(d->qtChapterList, this);
  return getChaptersLazy(d->qtChapterList, this, d->atoms.get());
}

void MP4::File::setQtChapters(const ChapterList& chapters)
{
  setChaptersLazy(d->qtChapterList, chapters);
}

void
MP4::File::read(bool readProperties)
{
  if(!isValid())
    return;

  d->atoms = std::make_unique<Atoms>(this);
  if(!d->atoms->checkRootLevelAtoms()) {
    setValid(false);
    return;
  }

  // must have a moov atom, otherwise consider it invalid
  if(!d->atoms->find("moov")) {
    setValid(false);
    return;
  }

  d->tag = std::make_unique<Tag>(this, d->atoms.get(), d->itemFactory);
  if(readProperties) {
    d->properties = std::make_unique<Properties>(this, d->atoms.get());
  }
}

bool
MP4::File::save()
{
  if(readOnly()) {
    debug("MP4::File::save() -- File is read only.");
    return false;
  }

  if(!isValid()) {
    debug("MP4::File::save() -- Trying to save invalid file.");
    return false;
  }

  d->atomsStale = true;
  return d->tag->save() &&
    saveChaptersIfModified(d->neroChapterList, this) &&
    saveChaptersIfModified(d->qtChapterList, this);
}

bool
MP4::File::strip(int tags)
{
  if(readOnly()) {
    debug("MP4::File::strip() - Cannot strip tags from a read only file.");
    return false;
  }

  if(!isValid()) {
    debug("MP4::File::strip() -- Cannot strip tags from an invalid file.");
    return false;
  }

  if(tags & MP4) {
    d->atomsStale = true;
    return d->tag->strip();
  }

  return true;
}

bool
MP4::File::hasMP4Tag() const
{
  return d->atoms->find("moov", "udta", "meta", "ilst") != nullptr;
}
