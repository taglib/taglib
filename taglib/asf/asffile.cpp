/**************************************************************************
    copyright            : (C) 2005-2007 by Lukáš Lalinský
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

#include "asffile.h"

#include <limits>

#include <utility>

#include "tdebug.h"
#include "tpropertymap.h"
#include "tbytevectorlist.h"
#include "tagutils.h"
#include "asftag.h"
#include "asfproperties.h"
#include "asfutils.h"

using namespace TagLib;

class ASF::File::FilePrivate
{
public:
  class BaseObject;
  class UnknownObject;
  class FilePropertiesObject;
  class StreamPropertiesObject;
  class ContentDescriptionObject;
  class ExtendedContentDescriptionObject;
  class HeaderExtensionObject;
  class CodecListObject;
  class MetadataObject;
  class MetadataLibraryObject;

  FilePrivate()
  {
    objects.setAutoDelete(true);
  }

  ~FilePrivate() = default;

  FilePrivate(const FilePrivate &) = delete;
  FilePrivate &operator=(const FilePrivate &) = delete;

  unsigned long long headerSize { 0 };

  std::unique_ptr<ASF::Tag> tag;
  std::unique_ptr<ASF::Properties> properties;

  List<BaseObject *> objects;

  ContentDescriptionObject *contentDescriptionObject { nullptr };
  ExtendedContentDescriptionObject *extendedContentDescriptionObject { nullptr };
  HeaderExtensionObject *headerExtensionObject { nullptr };
  MetadataObject *metadataObject { nullptr };
  MetadataLibraryObject *metadataLibraryObject { nullptr };

  // Attributes which are added to the tag after those of the extended content
  // description object, because save() writes the first value of an attribute
  // there and the other values to the header extension object.
  List<std::pair<String, Attribute>> metadataAttributes;
  List<std::pair<String, Attribute>> metadataLibraryAttributes;
};

namespace
{
  const ByteVector headerGuid("\x30\x26\xB2\x75\x8E\x66\xCF\x11\xA6\xD9\x00\xAA\x00\x62\xCE\x6C", 16);
  const ByteVector filePropertiesGuid("\xA1\xDC\xAB\x8C\x47\xA9\xCF\x11\x8E\xE4\x00\xC0\x0C\x20\x53\x65", 16);
  const ByteVector streamPropertiesGuid("\x91\x07\xDC\xB7\xB7\xA9\xCF\x11\x8E\xE6\x00\xC0\x0C\x20\x53\x65", 16);
  const ByteVector contentDescriptionGuid("\x33\x26\xB2\x75\x8E\x66\xCF\x11\xA6\xD9\x00\xAA\x00\x62\xCE\x6C", 16);
  const ByteVector extendedContentDescriptionGuid("\x40\xA4\xD0\xD2\x07\xE3\xD2\x11\x97\xF0\x00\xA0\xC9\x5E\xA8\x50", 16);
  const ByteVector headerExtensionGuid("\xb5\x03\xbf_.\xa9\xcf\x11\x8e\xe3\x00\xc0\x0c Se", 16);
  const ByteVector metadataGuid("\xEA\xCB\xF8\xC5\xAF[wH\204g\xAA\214D\xFAL\xCA", 16);
  const ByteVector metadataLibraryGuid("\224\034#D\230\224\321I\241A\x1d\x13NEpT", 16);
  const ByteVector codecListGuid("\x40\x52\xd1\x86\x1d\x31\xd0\x11\xa3\xa4\x00\xa0\xc9\x03\x48\xf6", 16);
  const ByteVector contentEncryptionGuid("\xFB\xB3\x11\x22\x23\xBD\xD2\x11\xB4\xB7\x00\xA0\xC9\x55\xFC\x6E", 16);
  const ByteVector extendedContentEncryptionGuid("\x14\xE6\x8A\x29\x22\x26\x17\x4C\xB9\x35\xDA\xE0\x7E\xE9\x28\x9C", 16);
  const ByteVector advancedContentEncryptionGuid("\x33\x85\x05\x43\x81\x69\xE6\x49\x9B\x74\xAD\x12\xCB\x86\xD5\x8C", 16);
  constexpr unsigned int MAX_ASF_HEADER_EXTENSION_OBJECT_COUNT = 50000;

  bool attributeDataFits(File *file, long long size, offset_t &end)
  {
    if(size < 26)
      return false;

    const offset_t position = file->tell();
    const offset_t fileLength = file->length();
    const auto dataSize = size - 24;
    if(position < 0 || position > fileLength || dataSize > fileLength - position)
      return false;

    end = position + dataSize;
    return true;
  }
}  // namespace

class ASF::File::FilePrivate::BaseObject
{
public:
  ByteVector data;
  virtual ~BaseObject() = default;
  virtual ByteVector guid() const = 0;
  virtual void parse(ASF::File *file, long long size);
  virtual ByteVector render(ASF::File *file);
};

class ASF::File::FilePrivate::UnknownObject : public ASF::File::FilePrivate::BaseObject
{
  ByteVector myGuid;
public:
  UnknownObject(const ByteVector &guid);
  ByteVector guid() const override;
};

class ASF::File::FilePrivate::FilePropertiesObject : public ASF::File::FilePrivate::BaseObject
{
public:
  ByteVector guid() const override;
  void parse(ASF::File *file, long long size) override;
};

class ASF::File::FilePrivate::StreamPropertiesObject : public ASF::File::FilePrivate::BaseObject
{
public:
  ByteVector guid() const override;
  void parse(ASF::File *file, long long size) override;
};

class ASF::File::FilePrivate::ContentDescriptionObject : public ASF::File::FilePrivate::BaseObject
{
public:
  ByteVector guid() const override;
  void parse(ASF::File *file, long long size) override;
  ByteVector render(ASF::File *file) override;
};

class ASF::File::FilePrivate::ExtendedContentDescriptionObject : public ASF::File::FilePrivate::BaseObject
{
public:
  ByteVectorList attributeData;
  ByteVector guid() const override;
  void parse(ASF::File *file, long long size) override;
  ByteVector render(ASF::File *file) override;
};

class ASF::File::FilePrivate::MetadataObject : public ASF::File::FilePrivate::BaseObject
{
public:
  ByteVectorList attributeData;
  ByteVector guid() const override;
  void parse(ASF::File *file, long long size) override;
  ByteVector render(ASF::File *file) override;
};

class ASF::File::FilePrivate::MetadataLibraryObject : public ASF::File::FilePrivate::BaseObject
{
public:
  ByteVectorList attributeData;
  ByteVector guid() const override;
  void parse(ASF::File *file, long long size) override;
  ByteVector render(ASF::File *file) override;
};

class ASF::File::FilePrivate::HeaderExtensionObject : public ASF::File::FilePrivate::BaseObject
{
public:
  List<ASF::File::FilePrivate::BaseObject *> objects;
  HeaderExtensionObject();
  ByteVector guid() const override;
  void parse(ASF::File *file, long long size) override;
  ByteVector render(ASF::File *file) override;
};

class ASF::File::FilePrivate::CodecListObject : public ASF::File::FilePrivate::BaseObject
{
public:
  ByteVector guid() const override;
  void parse(ASF::File *file, long long size) override;

private:
  enum CodecType
  {
    Video   = 0x0001,
    Audio   = 0x0002,
    Unknown = 0xFFFF
  };
};

void ASF::File::FilePrivate::BaseObject::parse(ASF::File *file, long long size)
{
  data.clear();
  if(size > 24 && size <= file->length())
    data = file->readBlock(size - 24);
  else
    data = ByteVector();
}

ByteVector ASF::File::FilePrivate::BaseObject::render(ASF::File * /*file*/)
{
  return guid() + ByteVector::fromLongLong(data.size() + 24, false) + data;
}

ASF::File::FilePrivate::UnknownObject::UnknownObject(const ByteVector &guid) : myGuid(guid)
{
}

ByteVector ASF::File::FilePrivate::UnknownObject::guid() const
{
  return myGuid;
}

ByteVector ASF::File::FilePrivate::FilePropertiesObject::guid() const
{
  return filePropertiesGuid;
}

void ASF::File::FilePrivate::FilePropertiesObject::parse(ASF::File *file, long long size)
{
  BaseObject::parse(file, size);
  if(data.size() < 64) {
    debug("ASF::File::FilePrivate::FilePropertiesObject::parse() -- data is too short.");
    return;
  }

  const long long duration = data.toLongLong(40, false);
  const long long preroll  = data.toLongLong(56, false);
  // duration and preroll are both read from the file, so the result can land outside
  // int, and converting a double the destination type cannot represent is undefined.
  const double milliseconds =
    static_cast<double>(duration) / 10000.0 - static_cast<double>(preroll) + 0.5;

  // A preroll larger than the duration would otherwise report a negative
  // length; report an unknown length instead.
  if(milliseconds >= 0.0 &&
     milliseconds < static_cast<double>(std::numeric_limits<int>::max()))
    file->d->properties->setLengthInMilliseconds(static_cast<int>(milliseconds));
}

ByteVector ASF::File::FilePrivate::StreamPropertiesObject::guid() const
{
  return streamPropertiesGuid;
}

void ASF::File::FilePrivate::StreamPropertiesObject::parse(ASF::File *file, long long size)
{
  BaseObject::parse(file, size);
  if(data.size() < 70) {
    debug("ASF::File::FilePrivate::StreamPropertiesObject::parse() -- data is too short.");
    return;
  }

  file->d->properties->setCodec(data.toUShort(54, false));
  file->d->properties->setChannels(data.toUShort(56, false));
  // The sample rate is read from the file as an unsigned int, so a value
  // above INT_MAX would wrap to a negative int sample rate.
  const unsigned int sampleRate = data.toUInt(58, false);
  if(sampleRate <= static_cast<unsigned int>(std::numeric_limits<int>::max()))
    file->d->properties->setSampleRate(static_cast<int>(sampleRate));
  file->d->properties->setBitrate(static_cast<int>(data.toUInt(62, false) * 8.0 / 1000.0 + 0.5));
  file->d->properties->setBitsPerSample(data.toUShort(68, false));
}

ByteVector ASF::File::FilePrivate::ContentDescriptionObject::guid() const
{
  return contentDescriptionGuid;
}

void ASF::File::FilePrivate::ContentDescriptionObject::parse(ASF::File *file, long long size)
{
  // Bound the five strings to this object's data, as is already done for
  // the attribute objects. Otherwise a large declared length consumes the
  // following header objects and audio data as metadata.
  offset_t end;
  if(!attributeDataFits(file, size, end) || size < 34) {
    file->setValid(false);
    return;
  }

  const int titleLength     = readWORD(file);
  const int artistLength    = readWORD(file);
  const int copyrightLength = readWORD(file);
  const int commentLength   = readWORD(file);
  const int ratingLength    = readWORD(file);
  const long long stringsLength = static_cast<long long>(titleLength) +
    artistLength + copyrightLength + commentLength + ratingLength;
  if(stringsLength > size - 34) {
    file->setValid(false);
    return;
  }

  file->d->tag->setTitle(readString(file,titleLength));
  file->d->tag->setArtist(readString(file,artistLength));
  file->d->tag->setCopyright(readString(file,copyrightLength));
  file->d->tag->setComment(readString(file,commentLength));
  file->d->tag->setRating(readString(file,ratingLength));
  file->seek(end);
}

ByteVector ASF::File::FilePrivate::ContentDescriptionObject::render(ASF::File *file)
{
  const ByteVector v1 = renderString(file->d->tag->title());
  const ByteVector v2 = renderString(file->d->tag->artist());
  const ByteVector v3 = renderString(file->d->tag->copyright());
  const ByteVector v4 = renderString(file->d->tag->comment());
  const ByteVector v5 = renderString(file->d->tag->rating());
  data.clear();
  data.append(ByteVector::fromShort(static_cast<short>(v1.size()), false));
  data.append(ByteVector::fromShort(static_cast<short>(v2.size()), false));
  data.append(ByteVector::fromShort(static_cast<short>(v3.size()), false));
  data.append(ByteVector::fromShort(static_cast<short>(v4.size()), false));
  data.append(ByteVector::fromShort(static_cast<short>(v5.size()), false));
  data.append(v1);
  data.append(v2);
  data.append(v3);
  data.append(v4);
  data.append(v5);
  return BaseObject::render(file);
}

ByteVector ASF::File::FilePrivate::ExtendedContentDescriptionObject::guid() const
{
  return extendedContentDescriptionGuid;
}

void ASF::File::FilePrivate::ExtendedContentDescriptionObject::parse(ASF::File *file, long long size)
{
  offset_t end;
  if(!attributeDataFits(file, size, end)) {
    file->setValid(false);
    return;
  }

  int count = readWORD(file);
  while(count--) {
    if(file->tell() >= end) {
      file->setValid(false);
      break;
    }

    ASF::Attribute attribute;
    if(String name = attribute.parse(*file); !name.isEmpty()) {
      file->d->tag->addAttribute(name, attribute);
    }

    if(file->tell() > end) {
      file->setValid(false);
      break;
    }
  }
}

ByteVector ASF::File::FilePrivate::ExtendedContentDescriptionObject::render(ASF::File *file)
{
  data.clear();
  data.append(ByteVector::fromShort(static_cast<short>(attributeData.size()), false));
  data.append(attributeData.toByteVector(""));
  return BaseObject::render(file);
}

ByteVector ASF::File::FilePrivate::MetadataObject::guid() const
{
  return metadataGuid;
}

void ASF::File::FilePrivate::MetadataObject::parse(ASF::File *file, long long size)
{
  offset_t end;
  if(!attributeDataFits(file, size, end)) {
    file->setValid(false);
    return;
  }

  int count = readWORD(file);
  while(count--) {
    if(file->tell() >= end) {
      file->setValid(false);
      break;
    }

    ASF::Attribute attribute;
    if(String name = attribute.parse(*file, 1); !name.isEmpty()) {
      file->d->metadataAttributes.append({name, attribute});
    }

    if(file->tell() > end) {
      file->setValid(false);
      break;
    }
  }
}

ByteVector ASF::File::FilePrivate::MetadataObject::render(ASF::File *file)
{
  data.clear();
  data.append(ByteVector::fromShort(static_cast<short>(attributeData.size()), false));
  data.append(attributeData.toByteVector(""));
  return BaseObject::render(file);
}

ByteVector ASF::File::FilePrivate::MetadataLibraryObject::guid() const
{
  return metadataLibraryGuid;
}

void ASF::File::FilePrivate::MetadataLibraryObject::parse(ASF::File *file, long long size)
{
  offset_t end;
  if(!attributeDataFits(file, size, end)) {
    file->setValid(false);
    return;
  }

  int count = readWORD(file);
  while(count--) {
    if(file->tell() >= end) {
      file->setValid(false);
      break;
    }

    ASF::Attribute attribute;
    if(String name = attribute.parse(*file, 2); !name.isEmpty()) {
      file->d->metadataLibraryAttributes.append({name, attribute});
    }

    if(file->tell() > end) {
      file->setValid(false);
      break;
    }
  }
}

ByteVector ASF::File::FilePrivate::MetadataLibraryObject::render(ASF::File *file)
{
  data.clear();
  data.append(ByteVector::fromShort(static_cast<short>(attributeData.size()), false));
  data.append(attributeData.toByteVector(""));
  return BaseObject::render(file);
}

ASF::File::FilePrivate::HeaderExtensionObject::HeaderExtensionObject()
{
  objects.setAutoDelete(true);
}

ByteVector ASF::File::FilePrivate::HeaderExtensionObject::guid() const
{
  return headerExtensionGuid;
}

void ASF::File::FilePrivate::HeaderExtensionObject::parse(ASF::File *file, long long size)
{
  // The object header is 24 bytes. The extension header contains an 18-byte
  // reserved field and a 4-byte data size before the child objects.
  if(size < 46) {
    file->setValid(false);
    return;
  }

  file->seek(18, File::Current);
  bool ok;
  const long long dataSize = readDWORD(file, &ok);
  if(!ok || dataSize > size - 46) {
    file->setValid(false);
    return;
  }

  long long dataPos = 0;
  unsigned int objectCount = 0;
  while(dataPos < dataSize) {
    if(objectCount++ >= MAX_ASF_HEADER_EXTENSION_OBJECT_COUNT) {
      debug("ASF::HeaderExtensionObject::parse(): Maximum child object count exceeded.");
      file->setValid(false);
      break;
    }

    ByteVector uid = file->readBlock(16);
    if(uid.size() != 16) {
      file->setValid(false);
      break;
    }
    const long long childSize = readQWORD(file, &ok);
    if(!ok || childSize < 24 || childSize > dataSize - dataPos) {
      file->setValid(false);
      break;
    }
    BaseObject *obj;
    if(uid == metadataGuid) {
      file->d->metadataObject = new MetadataObject();
      obj = file->d->metadataObject;
    }
    else if(uid == metadataLibraryGuid) {
      file->d->metadataLibraryObject = new MetadataLibraryObject();
      obj = file->d->metadataLibraryObject;
    }
    else {
      if(uid == advancedContentEncryptionGuid) {
        file->d->properties->setEncrypted(true);
      }
      obj = new UnknownObject(uid);
    }
    obj->parse(file, childSize);
    objects.append(obj);
    dataPos += childSize;
  }
}

ByteVector ASF::File::FilePrivate::HeaderExtensionObject::render(ASF::File *file)
{
  data.clear();
  for(const auto &object : std::as_const(objects)) {
    data.append(object->render(file));
  }
  data = ByteVector("\x11\xD2\xD3\xAB\xBA\xA9\xcf\x11\x8E\xE6\x00\xC0\x0C\x20\x53\x65\x06\x00", 18) + ByteVector::fromUInt(data.size(), false) + data;
  return BaseObject::render(file);
}

ByteVector ASF::File::FilePrivate::CodecListObject::guid() const
{
  return codecListGuid;
}

void ASF::File::FilePrivate::CodecListObject::parse(ASF::File *file, long long size)
{
  BaseObject::parse(file, size);
  if(data.size() <= 20) {
    debug("ASF::File::FilePrivate::CodecListObject::parse() -- data is too short.");
    return;
  }

  unsigned int pos = 16;

  const int count = data.toUInt(pos, false);
  pos += 4;

  for(int i = 0; i < count; ++i) {

    if(pos >= data.size())
      break;

    const auto type = static_cast<CodecType>(data.toUShort(pos, false));
    pos += 2;

    int nameLength = data.toUShort(pos, false);
    pos += 2;

    const unsigned int namePos = pos;
    pos += nameLength * 2;

    const int descLength = data.toUShort(pos, false);
    pos += 2;

    const unsigned int descPos = pos;
    pos += descLength * 2;

    const int infoLength = data.toUShort(pos, false);
    pos += 2 + infoLength * 2;

    if(type == CodecListObject::Audio) {
      // First audio codec found.

      const String name(data.mid(namePos, nameLength * 2), String::UTF16LE);
      file->d->properties->setCodecName(name.stripWhiteSpace());

      const String desc(data.mid(descPos, descLength * 2), String::UTF16LE);
      file->d->properties->setCodecDescription(desc.stripWhiteSpace());

      break;
    }
  }
}

////////////////////////////////////////////////////////////////////////////////
// static members
////////////////////////////////////////////////////////////////////////////////

bool ASF::File::isSupported(IOStream *stream)
{
  // An ASF file has to start with the designated GUID.

  const ByteVector id = Utils::readHeader(stream, 16, false);
  return id == headerGuid;
}

////////////////////////////////////////////////////////////////////////////////
// public members
////////////////////////////////////////////////////////////////////////////////

ASF::File::File(FileName file, bool, Properties::ReadStyle) :
  TagLib::File(file),
  d(std::make_unique<FilePrivate>())
{
  if(isOpen())
    read();
}

ASF::File::File(IOStream *stream, bool, Properties::ReadStyle) :
  TagLib::File(stream),
  d(std::make_unique<FilePrivate>())
{
  if(isOpen())
    read();
}

ASF::File::~File() = default;

ASF::Tag *ASF::File::tag() const
{
  return d->tag.get();
}

PropertyMap ASF::File::properties() const
{
  return d->tag ? d->tag->properties() : PropertyMap();
}

void ASF::File::removeUnsupportedProperties(const StringList &properties)
{
  if(d->tag)
    d->tag->removeUnsupportedProperties(properties);
}

PropertyMap ASF::File::setProperties(const PropertyMap &properties)
{
  return d->tag ? d->tag->setProperties(properties) : properties;
}

ASF::Properties *ASF::File::audioProperties() const
{
  return d->properties.get();
}

bool ASF::File::save()
{
  if(readOnly()) {
    debug("ASF::File::save() -- File is read only.");
    return false;
  }

  if(!isValid()) {
    debug("ASF::File::save() -- Trying to save invalid file.");
    return false;
  }

  if(!d->contentDescriptionObject) {
    d->contentDescriptionObject = new FilePrivate::ContentDescriptionObject();
    d->objects.append(d->contentDescriptionObject);
  }
  if(!d->extendedContentDescriptionObject) {
    d->extendedContentDescriptionObject = new FilePrivate::ExtendedContentDescriptionObject();
    d->objects.append(d->extendedContentDescriptionObject);
  }
  if(!d->headerExtensionObject) {
    d->headerExtensionObject = new FilePrivate::HeaderExtensionObject();
    d->objects.append(d->headerExtensionObject);
  }
  if(!d->metadataObject) {
    d->metadataObject = new FilePrivate::MetadataObject();
    d->headerExtensionObject->objects.append(d->metadataObject);
  }
  if(!d->metadataLibraryObject) {
    d->metadataLibraryObject = new FilePrivate::MetadataLibraryObject();
    d->headerExtensionObject->objects.append(d->metadataLibraryObject);
  }

  d->extendedContentDescriptionObject->attributeData.clear();
  d->metadataObject->attributeData.clear();
  d->metadataLibraryObject->attributeData.clear();

  for(const auto &[name, attributes] : std::as_const(d->tag->attributeListMap())) {
    bool inExtendedContentDescriptionObject = false;
    bool inMetadataObject = false;

    for(const auto &attribute : attributes) {
      const bool largeValue = attribute.dataSize() > 65535;
      const bool guid       = attribute.type() == Attribute::GuidType;

      if(!inExtendedContentDescriptionObject && !guid && !largeValue && attribute.language() == 0 && attribute.stream() == 0) {
        d->extendedContentDescriptionObject->attributeData.append(attribute.render(name));
        inExtendedContentDescriptionObject = true;
      }
      else if(!inMetadataObject && !guid && !largeValue && attribute.language() == 0 && attribute.stream() != 0) {
        d->metadataObject->attributeData.append(attribute.render(name, 1));
        inMetadataObject = true;
      }
      else {
        d->metadataLibraryObject->attributeData.append(attribute.render(name, 2));
      }
    }
  }

  ByteVector data;
  for(const auto &object : std::as_const(d->objects)) {
    data.append(object->render(this));
  }

  seek(16);
  writeBlock(ByteVector::fromLongLong(data.size() + 30, false));
  writeBlock(ByteVector::fromUInt(d->objects.size(), false));
  writeBlock(ByteVector("\x01\x02", 2));

  insert(data, 30, static_cast<unsigned long>(d->headerSize - 30));

  d->headerSize = data.size() + 30;

  return true;
}

////////////////////////////////////////////////////////////////////////////////
// private members
////////////////////////////////////////////////////////////////////////////////

void ASF::File::read()
{
  if(!isValid())
    return;

  if(readBlock(16) != headerGuid) {
    debug("ASF::File::read(): Not an ASF file.");
    setValid(false);
    return;
  }

  d->tag = std::make_unique<ASF::Tag>();
  d->properties = std::make_unique<ASF::Properties>();

  bool ok;
  d->headerSize = readQWORD(this, &ok);
  // The header must contain at least the 30-byte fixed portion
  // (16-byte GUID + 8-byte size + 4-byte count + 2 reserved bytes),
  // and it cannot extend beyond the physical file.
  if(!ok || d->headerSize < 30 || d->headerSize > static_cast<unsigned long long>(length())) {
    debug("ASF::File::read(): Invalid header size.");
    setValid(false);
    return;
  }
  static constexpr unsigned int MAX_ASF_HEADER_OBJECT_COUNT = 50000;
  const unsigned int numObjects = readDWORD(this, &ok);
  if(!ok) {
    setValid(false);
    return;
  }
  if(numObjects > MAX_ASF_HEADER_OBJECT_COUNT) {
    debug("ASF::File::read(): Maximum header object count exceeded.");
    setValid(false);
    return;
  }
  seek(2, Current);

  FilePrivate::FilePropertiesObject   *filePropertiesObject   = nullptr;
  FilePrivate::StreamPropertiesObject *streamPropertiesObject = nullptr;
  for(unsigned int i = 0; i < numObjects; i++) {
    const ByteVector guid = readBlock(16);
    if(guid.size() != 16) {
      setValid(false);
      break;
    }
    auto size = readQWORD(this, &ok);
    if(!ok) {
      setValid(false);
      break;
    }
    FilePrivate::BaseObject *obj;
    if(guid == filePropertiesGuid) {
      filePropertiesObject = new FilePrivate::FilePropertiesObject();
      obj = filePropertiesObject;
    }
    else if(guid == streamPropertiesGuid) {
      streamPropertiesObject = new FilePrivate::StreamPropertiesObject();
      obj = streamPropertiesObject;
    }
    else if(guid == contentDescriptionGuid) {
      if(d->contentDescriptionObject) {
        debug("ASF::File::read(): Duplicate content description object.");
        setValid(false);
        break;
      }
      d->contentDescriptionObject = new FilePrivate::ContentDescriptionObject();
      obj = d->contentDescriptionObject;
    }
    else if(guid == extendedContentDescriptionGuid) {
      d->extendedContentDescriptionObject = new FilePrivate::ExtendedContentDescriptionObject();
      obj = d->extendedContentDescriptionObject;
    }
    else if(guid == headerExtensionGuid) {
      d->headerExtensionObject = new FilePrivate::HeaderExtensionObject();
      obj = d->headerExtensionObject;
    }
    else if(guid == codecListGuid) {
      obj = new FilePrivate::CodecListObject();
    }
    else {
      if(guid == contentEncryptionGuid ||
         guid == extendedContentEncryptionGuid) {
        d->properties->setEncrypted(true);
      }
      obj = new FilePrivate::UnknownObject(guid);
    }
    obj->parse(this, size);
    d->objects.append(obj);
  }

  for(const auto &attributes : {&d->metadataAttributes, &d->metadataLibraryAttributes}) {
    for(const auto &[name, attribute] : std::as_const(*attributes)) {
      d->tag->addAttribute(name, attribute);
    }
    attributes->clear();
  }

  if(!filePropertiesObject || !streamPropertiesObject) {
    debug("ASF::File::read(): Missing mandatory header objects.");
    setValid(false);
  }
}
