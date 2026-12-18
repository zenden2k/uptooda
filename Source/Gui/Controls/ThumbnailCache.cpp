#include "ThumbnailCache.h"

ThumbnailCache::ThumbnailCache(CImageList& imageList) : imageList_(imageList) {
}

int ThumbnailCache::get(const FileListItem* item) {
    auto it = lookup_.find(item);
    if (it == lookup_.end()) {
        return 0;
    }
    entries_.splice(entries_.begin(), entries_, it->second);
    return it->second->ImageIndex;
}

const FileListItem* ThumbnailCache::put(const FileListItem* item, HBITMAP bitmap, size_t capacity) {
    int slot = get(item);
    if (slot) {
        if (!imageList_.Replace(slot, bitmap, nullptr)) {
            remove(item);
        }
        return nullptr;
    }

    const FileListItem* evicted = nullptr;
    if (entries_.size() >= capacity && !entries_.empty()) {
        const auto& entry = entries_.back();
        evicted = entry.Item;
        slot = entry.ImageIndex;
        lookup_.erase(evicted);
        entries_.pop_back();
    } else if (!freeSlots_.empty()) {
        slot = freeSlots_.back();
        freeSlots_.pop_back();
    }

    if (slot) {
        if (!imageList_.Replace(slot, bitmap, nullptr)) {
            freeSlots_.push_back(slot);
            return evicted;
        }
    } else {
        slot = imageList_.Add(bitmap, static_cast<COLORREF>(0));
    }
    if (slot > 0) {
        entries_.push_front({ item, slot });
        lookup_.emplace(item, entries_.begin());
    }
    return evicted;
}

void ThumbnailCache::remove(const FileListItem* item) {
    auto it = lookup_.find(item);
    if (it != lookup_.end()) {
        freeSlots_.push_back(it->second->ImageIndex);
        entries_.erase(it->second);
        lookup_.erase(it);
    }
}

void ThumbnailCache::clear() {
    entries_.clear();
    lookup_.clear();
    freeSlots_.clear();
}
