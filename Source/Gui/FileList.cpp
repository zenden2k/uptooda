#include "FileList.h"

#include <algorithm>
#include <iterator>

#include "Core/Images/ImageLoader.h"
#include "Core/Utils/CoreUtils.h"
#include "Func/IuCommonFunctions.h"

std::string FileListItem::getFileName() const {
    return W2U(FileName);
}

std::string FileListItem::getMimeType() const {
    return mimeType_;
}

void FileListItem::setMimeType(const std::string& mimeType) {
    mimeType_ = mimeType;
}

bool FileListItem::isImage() const {
    return ImageLoader::IsImage(FileName);
}

void FileListItem::setSkipped(bool enable) {
    skipped_ = enable;
}

bool FileListItem::isSkipped() const {
    return skipped_;
}

size_t FileList::getFileCount() const {
    return items_.size();
}

IFileListItem* FileList::getFile(size_t index) {
    return getItem(index).get();
}

FileListItem& FileList::operator[](size_t index) {
    return *items_[index];
}

const FileListItem& FileList::operator[](size_t index) const {
    return *items_[index];
}

std::shared_ptr<FileListItem> FileList::getItem(size_t index) const {
    return index < items_.size() ? items_[index] : nullptr;
}

int FileList::indexOf(const FileListItem* item) const {
    if (!item || item->index_ >= items_.size() || items_[item->index_].get() != item) {
        return -1;
    }
    return static_cast<int>(item->index_);
}

void FileList::add(LPCTSTR fileName, LPCTSTR title) {
    auto item = std::make_shared<FileListItem>();
    item->FileName = fileName;
    item->VirtualFileName = title;
    item->index_ = items_.size();
    items_.push_back(std::move(item));
}

void FileList::removeItems(const std::vector<int>& indices) {
    auto selected = indices.begin();
    std::erase_if(items_, [&](const auto& item) {
        if (selected == indices.end() || item->index_ != static_cast<size_t>(*selected)) {
            return false;
        }
        ++selected;
        return true;
    });
    updateIndices();
}

void FileList::clear() {
    items_.clear();
}

size_t FileList::moveItems(const std::vector<int>& indices, size_t position) {
    std::vector<std::shared_ptr<FileListItem>> moved, remaining;
    moved.reserve(indices.size());
    remaining.reserve(items_.size());
    size_t insertionIndex = 0;
    auto selected = indices.begin();
    for (size_t i = 0; i < items_.size(); ++i) {
        if (selected != indices.end() && i == static_cast<size_t>(*selected)) {
            moved.push_back(std::move(items_[i]));
            ++selected;
        } else {
            if (i < position) {
                ++insertionIndex;
            }
            remaining.push_back(std::move(items_[i]));
        }
    }
    remaining.insert(remaining.begin() + insertionIndex, std::make_move_iterator(moved.begin()),
                     std::make_move_iterator(moved.end()));
    items_ = std::move(remaining);
    updateIndices();
    return insertionIndex;
}

void FileList::updateIndices() {
    for (size_t i = 0; i < items_.size(); ++i) {
        items_[i]->index_ = i;
    }
}
