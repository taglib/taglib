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

#include "matroskafile.h"

#include <algorithm>
#include <list>
#include <memory>

#include "matroskatag.h"
#include "matroskaattachments.h"
#include "matroskaattachedfile.h"
#include "matroskachapter.h"
#include "matroskachapteredition.h"
#include "matroskachapters.h"
#include "matroskaseekhead.h"
#include "matroskacues.h"
#include "matroskasegment.h"
#include "ebmlutils.h"
#include "ebmlelement.h"
#include "ebmlstringelement.h"
#include "ebmluintelement.h"
#include "ebmlmksegment.h"
#include "tlist.h"
#include "tdebug.h"
#include "tagutils.h"
#include "tpropertymap.h"

using namespace TagLib;

class Matroska::File::FilePrivate
{
public:
  explicit FilePrivate(TagLib::File *file) : file(file) {}
  ~FilePrivate() = default;

  FilePrivate(const FilePrivate &) = delete;
  FilePrivate &operator=(const FilePrivate &) = delete;

  // The file the elements have been read from, used to load the data of
  // attached files on demand.
  TagLib::File *file;
  std::unique_ptr<Tag> tag;
  std::unique_ptr<Attachments> attachments;
  std::unique_ptr<Chapters> chapters;
  std::unique_ptr<SeekHead> seekHead;
  // Further seek heads the first one refers to.
  std::list<std::unique_ptr<SeekHead>> chainedSeekHeads;
  std::unique_ptr<Cues> cues;
  std::unique_ptr<Segment> segment;
  std::unique_ptr<Properties> properties;
  // Matroska::Tag::title() falls back to this when the file has no TITLE simple
  // tag, so it is read even when the audio properties are not.
  String segmentTitle;
};

////////////////////////////////////////////////////////////////////////////////
// static members
////////////////////////////////////////////////////////////////////////////////

bool Matroska::File::isSupported(IOStream *stream)
{
  const ByteVector id = Utils::readHeader(stream, 4, false);
  return id.startsWith("\x1A\x45\xDF\xA3");
}

////////////////////////////////////////////////////////////////////////////////
// public members
////////////////////////////////////////////////////////////////////////////////

Matroska::File::File(FileName file, bool readProperties,
                     Properties::ReadStyle readStyle) :
  TagLib::File(file),
  d(std::make_unique<FilePrivate>(this))
{
  if(!isOpen()) {
    debug("Failed to open matroska file");
    setValid(false);
    return;
  }
  read(readProperties, readStyle);
}

Matroska::File::File(IOStream *stream, bool readProperties,
                     Properties::ReadStyle readStyle) :
  TagLib::File(stream),
  d(std::make_unique<FilePrivate>(this))
{
  if(!isOpen()) {
    debug("Failed to open matroska file");
    setValid(false);
    return;
  }
  read(readProperties, readStyle);
}

Matroska::File::~File() = default;

Matroska::Properties *Matroska::File::audioProperties() const
{
  return d->properties.get();
}

Tag *Matroska::File::tag() const
{
  return tag(true);
}

Matroska::Tag *Matroska::File::tag(bool create) const
{
  if(!d->tag && create) {
    d->tag = std::make_unique<Tag>();
    d->tag->setSegmentTitle(d->segmentTitle);
  }
  return d->tag.get();
}

PropertyMap Matroska::File::properties() const
{
  return d->tag ? d->tag->properties() : PropertyMap();
}

void Matroska::File::removeUnsupportedProperties(const StringList &properties)
{
  if(d->tag) {
    d->tag->removeUnsupportedProperties(properties);
  }
}

PropertyMap Matroska::File::setProperties(const PropertyMap &properties)
{
  if(!d->tag) {
    d->tag = std::make_unique<Tag>();
  }
  return d->tag->setProperties(properties);
}

namespace {

  constexpr offset_t FAST_SCAN_LIMIT = static_cast<offset_t>(512 * 1024);

  String keyForAttachedFile(const Matroska::AttachedFile &attachedFile)
  {
    if(attachedFile.mediaType().startsWith("image/")) {
      return "PICTURE";
    }
    if(!attachedFile.fileName().isEmpty()) {
      return attachedFile.fileName();
    }
    if(!attachedFile.mediaType().isEmpty()) {
      return attachedFile.mediaType();
    }
    return String::fromULongLong(attachedFile.uid());
  }

  bool keyMatchesAttachedFile(const String &key, const Matroska::AttachedFile &attachedFile)
  {
    return !key.isEmpty() && (
      (key == "PICTURE" && attachedFile.mediaType().startsWith("image/")) ||
      key == attachedFile.fileName() ||
      key == attachedFile.mediaType() ||
      key == String::fromULongLong(attachedFile.uid())
    );
  }

}

StringList Matroska::File::complexPropertyKeys() const
{
  StringList keys = TagLib::File::complexPropertyKeys();
  if(d->attachments) {
    const auto &attachedFiles = d->attachments->attachedFileList();
    for(const auto &attachedFile : attachedFiles) {
      if(String key = keyForAttachedFile(attachedFile);
         !key.isEmpty() && !keys.contains(key)) {
        keys.append(key);
      }
    }
  }
  if(d->chapters && !d->chapters->chapterEditionList().isEmpty()) {
    keys.append("CHAPTERS");
  }
  return keys;
}

List<VariantMap> Matroska::File::complexProperties(const String &key) const
{
  List<VariantMap> props = TagLib::File::complexProperties(key);
  if(key.upper() == "CHAPTERS") {
    if(d->chapters) {
      for(const auto &edition : d->chapters->chapterEditionList()) {
        VariantMap property;
        if(const auto uid = edition.uid()) {
          property.insert("uid", uid);
        }
        if(const auto isDefault = edition.isDefault()) {
          property.insert("isDefault", isDefault);
        }
        if(const auto isOrdered = edition.isOrdered()) {
          property.insert("isOrdered", isOrdered);
        }
        if(auto chapters = edition.chapterList(); !chapters.isEmpty()) {
          VariantList chaps;
          for(const auto &chapter : chapters) {
            VariantMap chap;
            if(const auto uid = chapter.uid()) {
              chap.insert("uid", uid);
            }
            if(const auto isHidden = chapter.isHidden()) {
              chap.insert("isHidden", isHidden);
            }
            chap.insert("timeStart", chapter.timeStart());
            if(const auto timeEnd = chapter.timeEnd()) {
              chap.insert("timeEnd", timeEnd);
            }
            if(auto displays = chapter.displayList(); !displays.isEmpty()) {
              VariantList disps;
              for(const auto &display : displays) {
                VariantMap disp;
                if(auto str = display.string(); !str.isEmpty()) {
                  disp.insert("string", str);
                }
                if(auto language = display.language(); !language.isEmpty()) {
                  disp.insert("language", language);
                }
                disps.append(disp);
              }
              chap.insert("displays", disps);
            }
            chaps.append(chap);
          }
          property.insert("chapters", chaps);
        }
        props.append(property);
      }
    }
  }
  if(d->attachments) {
    loadAttachedFileData();
    const auto &attachedFiles = d->attachments->attachedFileList();
    for(const auto &attachedFile : attachedFiles) {
      if(keyMatchesAttachedFile(key, attachedFile)) {
        VariantMap property;
        property.insert("data", attachedFile.data());
        property.insert("mimeType", attachedFile.mediaType());
        property.insert("description", attachedFile.description());
        property.insert("fileName", attachedFile.fileName());
        property.insert("uid", attachedFile.uid());
        props.append(property);
      }
    }
  }
  return props;
}

bool Matroska::File::setComplexProperties(const String &key, const List<VariantMap> &value)
{
  if(TagLib::File::setComplexProperties(key, value)) {
    return true;
  }

  if(key.upper() == "CHAPTERS") {
    chapters(true)->clear();
    for(const auto &ed : value) {
      List<Chapter> editionChapters;
      const auto chaps = ed.value("chapters").toList();
      for(const auto &chapVar : chaps) {
        auto chap = chapVar.toMap();
        const auto disps = chap.value("displays").toList();
        List<Chapter::Display> chapterDisplays;
        for(const auto &dispVar : disps) {
          auto disp = dispVar.toMap();
          chapterDisplays.append(Chapter::Display(
            disp.value("string").toString(),
            disp.value("language").toString()));
        }
        editionChapters.append(Chapter(
          chap.value("timeStart").toULongLong(),
          chap.value("timeEnd").toULongLong(),
          chapterDisplays,
          chap.value("uid", 0ULL).toULongLong(),
          chap.value("isHidden", false).toBool()));
      }
      d->chapters->addChapterEdition(ChapterEdition(
        editionChapters,
        ed.value("isDefault", false).toBool(),
        ed.value("isOrdered", false).toBool(),
        ed.value("uid", 0ULL).toULongLong()));
    }
    return true;
  }

  List<AttachedFile> &files = attachments(true)->attachedFiles();
  for(auto it = files.begin(); it != files.end();) {
    if(keyMatchesAttachedFile(key, *it)) {
      it = files.erase(it);
    }
    else {
      ++it;
    }
  }

  for(const auto &property : value) {
    if(property.isEmpty())
      continue;
    auto mimeType = property.value("mimeType").value<String>();
    auto data = property.value("data").value<ByteVector>();
    auto fileName = property.value("fileName").value<String>();
    auto uid = property.value("uid").value<unsigned long long>();
    bool ok;
    if(key.upper() == "PICTURE" && !mimeType.startsWith("image/")) {
      mimeType = data.startsWith("\x89PNG\x0d\x0a\x1a\x0a")
                ? "image/png" : "image/jpeg";
    }
    else if(mimeType.isEmpty() && key.find("/") != -1) {
      mimeType = key;
    }
    else if(fileName.isEmpty() && key.find(".") != -1) {
      fileName = key;
    }
    else if(unsigned long long uidKey;
            !uid && ((uidKey = key.toULongLong(&ok))) && ok) {
      uid = uidKey;
    }
    if(fileName.isEmpty() && !mimeType.isEmpty()) {
      const int slashPos = mimeType.rfind('/');
      String ext = mimeType.substr(slashPos + 1);
      if(ext == "jpeg") {
        ext = "jpg";
      }
      fileName = "attachment." + ext;
    }
    if(!mimeType.isEmpty() && !fileName.isEmpty()) {
      d->attachments->addAttachedFile(AttachedFile(
        data, fileName, mimeType, uid,
        property.value("description").value<String>()));
    }
  }
  return true;
}

Matroska::Attachments *Matroska::File::attachments(bool create) const
{
  if(!d->attachments && create)
    d->attachments = std::make_unique<Attachments>();
  loadAttachedFileData();
  return d->attachments.get();
}

Matroska::Chapters *Matroska::File::chapters(bool create) const
{
  if(!d->chapters && create)
    d->chapters = std::make_unique<Chapters>();
  return d->chapters.get();
}

void Matroska::File::loadAttachedFileData() const
{
  if(!d->attachments)
    return;

  // Check with the const list first, getting the mutable list would mark the
  // attachments as to be rendered again.
  const auto &files = d->attachments->attachedFileList();
  if(std::none_of(files.begin(), files.end(),
                  [](const AttachedFile &file) { return file.isDataDeferred(); }))
    return;

  bool positionSaved = false;
  offset_t position = 0;
  for(auto &attachedFile : d->attachments->attachedFiles()) {
    if(!attachedFile.isDataDeferred())
      continue;
    if(!positionSaved) {
      position = d->file->tell();
      positionSaved = true;
    }
    const auto dataSize = attachedFile.deferredDataSize();
    d->file->seek(attachedFile.deferredDataOffset());
    ByteVector data = d->file->readBlock(dataSize);
    if(static_cast<offset_t>(data.size()) != dataSize) {
      debug("Failed to read data of attached file");
    }
    // Mark the data as loaded even if it is incomplete, retrying would fail
    // just the same and the file position is no longer known afterwards.
    attachedFile.setLoadedData(data);
  }
  if(positionSaved) {
    d->file->seek(position);
  }
}

void Matroska::File::read(bool readProperties, Properties::ReadStyle readStyle)
{
  const offset_t fileLength = length();

  // Find the EBML Header
  auto headElement = EBML::Element::factory(*this, fileLength);
  if(!headElement || headElement->getId() != EBML::Element::Id::EBMLHeader) {
    debug("Failed to find EBML head");
    setValid(false);
    return;
  }
  const auto head = EBML::element_cast<EBML::Element::Id::EBMLHeader>(
    std::move(headElement));
  if(readProperties) {
    head->read(*this);
  }
  else {
    head->skipData(*this);
  }

  offset_t maxScanOffset = fileLength;
  if(readStyle == Properties::ReadStyle::Fast && maxScanOffset > FAST_SCAN_LIMIT) {
    maxScanOffset = FAST_SCAN_LIMIT;
  }

  // Find the Matroska segment in the file.
  const std::unique_ptr<EBML::MkSegment> segment(
    EBML::element_cast<EBML::Element::Id::MkSegment>(
      EBML::findElement(*this, EBML::Element::Id::MkSegment, fileLength, maxScanOffset)
    )
  );
  if(!segment) {
    debug("Failed to find Matroska segment");
    setValid(false);
    return;
  }

  // Read the segment into memory from file
  d->segment = segment->parseSegment();
  offset_t scanLimit = segment->getDataSize();
  if(readStyle == Properties::ReadStyle::Fast && scanLimit > FAST_SCAN_LIMIT) {
    scanLimit = FAST_SCAN_LIMIT;
  }
  if(!segment->readLimited(*this, scanLimit)) {
    debug("Failed to read segment");
    setValid(false);
    return;
  }

  // Parse the elements
  d->seekHead = segment->parseSeekHead();
  d->chainedSeekHeads = segment->parseChainedSeekHeads();
  d->cues = segment->parseCues();
  d->tag = segment->parseTag();
  d->attachments = segment->parseAttachments();
  d->chapters = segment->parseChapters();

  if(readProperties) {
    d->properties = std::make_unique<Properties>(this);

    for(const auto &element : *head) {
      if(const auto id = element->getId(); id == EBML::Element::Id::DocType) {
        d->properties->setDocType(
          EBML::element_cast<EBML::Element::Id::DocType>(element)->getValue());
      }
      else if(id == EBML::Element::Id::DocTypeVersion) {
        d->properties->setDocTypeVersion(static_cast<int>(
          EBML::element_cast<EBML::Element::Id::DocTypeVersion>(element)->getValue()));
      }
    }

    segment->parseInfo(d->properties.get());
    segment->parseTracks(d->properties.get());
    d->segmentTitle = d->properties->title();
  }
  else {
    // The Info element is already in memory, so this costs no additional I/O.
    d->segmentTitle = segment->parseSegmentTitle();
  }
  if(d->tag) {
    d->tag->setSegmentTitle(d->segmentTitle);
  }

  if(readStyle == AudioProperties::Accurate &&
     ((d->seekHead && !d->seekHead->isValid(*this)) ||
      std::any_of(d->chainedSeekHeads.cbegin(), d->chainedSeekHeads.cend(),
        [this](const auto &seekHead) { return !seekHead->isValid(*this); }) ||
      (d->cues && !d->cues->isValid(*this)))) {
    setValid(false);
    return;
  }
  setValid(true);
}

bool Matroska::File::save()
{
  return save(WriteStyle::Compact);
}

bool Matroska::File::save(WriteStyle writeStyle)
{
  if(readOnly()) {
    debug("Matroska::File::save() -- File is read only.");
    return false;
  }
  if(!isValid()) {
    debug("Matroska::File::save() -- File is not valid.");
    return false;
  }

  // The attachments are rendered from the attached files, so the data of
  // attached files which have not been requested has to be loaded now, before
  // the file is modified, otherwise it would be lost.
  loadAttachedFileData();

  List<Element *> renderList;
  List<Element *> newElements;

  // List of all possible elements we can write. Do not create new chapters,
  // attachments or tags and corresponding seek head entries if only empty
  // objects were created, or if they were removed by an earlier save. Such
  // objects are kept, because the caller can have a pointer to them.
  List<Element *> elements;
  if(d->chapters &&
     (d->chapters->size() > 0 || !d->chapters->chapterEditionList().isEmpty())) {
    elements.append(d->chapters.get());
  }
  if(d->attachments &&
     (d->attachments->size() > 0 || !d->attachments->attachedFileList().isEmpty())) {
    elements.append(d->attachments.get());
  }
  if(d->tag && (d->tag->size() > 0 || !d->tag->isEmpty())) {
    elements.append(d->tag.get());
  }

  /* Build render list. New elements will be added
   * to the end of the file. For new elements,
   * the order is from least likely to change,
   * to most likely to change:
   *   1. Chapters
   *   2. Attachments
   *   3. Tags
   */
  for(auto element : elements) {
    if(element->size())
      renderList.append(element);
    else {
      element->setOffset(length());
      newElements.append(element);
    }
  }
  if(renderList.isEmpty() && newElements.isEmpty())
    return true;

  List<SeekHead *> seekHeads;
  if(d->seekHead)
    seekHeads.append(d->seekHead.get());
  for(const auto &seekHead : d->chainedSeekHeads)
    seekHeads.append(seekHead.get());

  auto sortAscending = [](const auto a, const auto b) { return a->offset() < b->offset(); };
  renderList.sort(sortAscending);
  renderList.append(newElements);

  // Do not use the configuration of an earlier save.
  for(const auto element : renderList) {
    element->setWriteStyle(WriteStyle::Compact);
    element->setIsTrailingInSegment(false);
  }

  // Configure write style on each data element. Determines whether elements
  // may be padded (DoNotShrink/AvoidInsert) or moved to the end (AvoidInsert).
  // New elements (no prior size) are always written compactly.
  if(writeStyle != WriteStyle::Compact) {
    // Determine which existing data element has the highest file offset
    // (i.e., is "last" among the data elements, before cues/seekHead/segment).
    // New elements always go after existing ones and are treated as compact.
    const Element *lastDataElement = nullptr;
    for(const auto element : renderList) {
      if(element->size() > 0)
        lastDataElement = element;
    }

    // For AvoidInsert: an existing data element (Tags, Chapters, Attachments)
    // located before the LAST Cluster must not be grown in-place. Doing so
    // would shift later clusters and invalidate their cue positions. Such
    // elements are voided at their original position and appended at the
    // end of the segment instead. The boundary is the maximum cluster offset
    // (derived from cue-point cluster positions). If no cue points are
    // available, the Cues element offset is used as a safe upper bound
    // (Cues are always after the last Cluster). A value of 0 means
    // "no boundary" – any offset compares >= 0, so the boundary check is
    // a no-op in non-AvoidInsert modes.
    offset_t audioBoundary = 0;
    if(writeStyle == WriteStyle::AvoidInsert && d->cues) {
      const offset_t segDataOffset = d->segment->dataOffset();
      for(const auto &cp : d->cues->cuePointList()) {
        for(const auto &ct : cp->cueTrackList()) {
          audioBoundary = std::max(audioBoundary,
            segDataOffset + ct->getClusterPosition());
        }
      }
      if(audioBoundary == 0)
        audioBoundary = d->cues->offset();
    }

    for(const auto element : renderList) {
      if(element->size() > 0) {
        element->setWriteStyle(writeStyle);
        // An element is "last" only if it has the highest data-element
        // offset AND sits past the last cluster. The latter is always true
        // when audioBoundary == 0 (DoNotShrink, or AvoidInsert without cues).
        element->setIsLastElement(element == lastDataElement
                                  && element->offset() >= audioBoundary);
      }
    }

    // For AvoidInsert: identify the segment-trailing element (highest offset
    // among data elements, Cues, SeekHead). The trailing element may shrink
    // without padding -- there is nothing after it whose offset would shift,
    // so a trailing void would be wasted space.
    if(writeStyle == WriteStyle::AvoidInsert) {
      Element *trailing = nullptr;
      offset_t maxOffset = 0;
      const auto consider = [&](Element *e) {
        if(e && e->size() > 0 && e->offset() > maxOffset) {
          maxOffset = e->offset();
          trailing = e;
        }
      };
      for(const auto element : renderList)
        consider(element);
      consider(d->cues.get());
      for(const auto seekHead : seekHeads)
        consider(seekHead);
      if(trailing)
        trailing->setIsTrailingInSegment(true);
    }
  }

  // Add our new elements to the Seek Head (if the file has one)
  if(d->seekHead) {
    const auto segmentDataOffset = d->segment->dataOffset();
    for(const auto element : newElements)
      d->seekHead->addEntry(element->id(), element->offset() - segmentDataOffset);
    d->seekHead->sort();
  }

  // Keep an unknown size of the segment, because its clusters can have an
  // unknown size too. FFmpeg and Chrome can skip the first of them if the
  // segment has a known size and the seek head refers to an element behind
  // the clusters.
  seek(d->segment->offset());
  const auto [segmentSizeLength, segmentDataSize] = EBML::readVINT(*this);
  d->segment->setHasUnknownSize(EBML::isUnknownSize(segmentSizeLength, segmentDataSize));

  // Set up listeners, add seek head and segment length to the end
  for(auto it = renderList.begin(); it != renderList.end(); ++it) {
    (*it)->clearSizeListeners();
    for(auto it2 = std::next(it); it2 != renderList.end(); ++it2)
      (*it)->addSizeListener(*it2);
    if(d->cues)
      (*it)->addSizeListener(d->cues.get());
    for(const auto seekHead : seekHeads)
      (*it)->addSizeListener(seekHead);
    (*it)->addSizeListener(d->segment.get());
  }
  if(d->cues) {
    renderList.append(d->cues.get());
    d->cues->clearSizeListeners();
    d->cues->addSizeListeners(renderList);
    for(const auto seekHead : seekHeads)
      d->cues->addSizeListener(seekHead);
    d->cues->addSizeListener(d->segment.get());
  }
  for(const auto seekHead : seekHeads)
    renderList.append(seekHead);
  for(const auto seekHead : seekHeads) {
    seekHead->clearSizeListeners();
    seekHead->addSizeListeners(renderList);
    seekHead->addSizeListener(d->segment.get());
  }
  d->segment->clearSizeListeners();
  d->segment->addSizeListeners(renderList);
  renderList.append(d->segment.get());

  // Render the elements.
  // Because size changes of elements can cause segment offset updates and
  // size changes in other elements, we might need multiple rounds until no more
  // element needs rendering.
  int renderRound = 0;
  bool rendering = true;
  while(rendering && renderRound < 5) {
    rendering = false;
    // Initialize appendOffset for AvoidInsert elements at the start of each round.
    if(writeStyle == WriteStyle::AvoidInsert) {
      const offset_t appendOffset = d->segment->endOffset();
      for(const auto element : renderList)
        element->setAppendOffset(appendOffset);
    }
    for(const auto element : renderList) {
      if(element->needsRender()) {
        rendering = true;
        if(!element->render()) {
          return false;
        }
      }
    }
    ++renderRound;
  }

  // For AvoidInsert: elements that were moved during rendering may have
  // stale offsets if in-place elements grew after the move was computed.
  // Re-assign their offsets sequentially from the correct position.
  if(writeStyle == WriteStyle::AvoidInsert) {
    // Collect moved elements in render order (= ascending original-offset order
    // = order they appear in renderList before any re-sort).
    List<Element *> movedElements;
    offset_t totalMovedSize = 0;
    for(const auto element : renderList) {
      if(element->wasMoved()) {
        movedElements.append(element);
        totalMovedSize += static_cast<offset_t>(element->data().size());
      }
    }
    if(!movedElements.isEmpty()) {
      // The segment end includes in-place growths AND all moved and new
      // element sizes. New elements were placed at the old end before
      // rendering and may have been shifted past it by the size changes of
      // moved elements, so they are laid out again too: new elements first,
      // then the moved elements, right after all in-place content.
      offset_t totalNewSize = 0;
      for(const auto element : newElements)
        totalNewSize += static_cast<offset_t>(element->data().size());
      offset_t appendAt = d->segment->endOffset() - totalMovedSize - totalNewSize;
      for(const auto element : newElements) {
        element->setOffset(appendAt);
        appendAt += static_cast<offset_t>(element->data().size());
      }
      for(const auto element : movedElements) {
        element->setOffset(appendAt);
        appendAt += static_cast<offset_t>(element->data().size());
      }
    }
  }

  // For elements that were moved to the end by AvoidInsert, and new elements
  // laid out again with them, update their seek head entry to reflect the
  // new file position.
  if(writeStyle == WriteStyle::AvoidInsert && d->seekHead) {
    const offset_t segDataOffset = d->segment->dataOffset();
    for(const auto element : renderList) {
      if(element->wasMoved() || newElements.contains(element)) {
        for(const auto seekHead : seekHeads)
          seekHead->updateEntry(element->id(), element->offset() - segDataOffset);
      }
    }
    // Re-render the seek heads (and anything they affect) after updating
    // entries. A seek head can still grow if a position needs more bytes.
    for(const auto seekHead : seekHeads)
      seekHead->setNeedsRender(true);
    rendering = true;
    for(renderRound = 0; rendering && renderRound < 5; ++renderRound) {
      rendering = false;
      for(const auto element : renderList) {
        if(element->needsRender()) {
          rendering = true;
          if(!element->render())
            return false;
        }
      }
    }
  }

  // Write out to file
  renderList.sort(sortAscending);
  for(const auto element : renderList)
    element->write(*this);

  return true;
}
