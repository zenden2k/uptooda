#pragma once

#include <list>
#include <unordered_map>
#include <vector>

#include "atlheaders.h"

class FileListItem;

// Owns the association between file identities and reusable image-list slots.
class ThumbnailCache {
public:
    explicit ThumbnailCache(CImageList& imageList);
    int get(const FileListItem* item);
    const FileListItem* put(const FileListItem* item, HBITMAP bitmap, size_t capacity);
    void remove(const FileListItem* item);
    void clear();

private:
    struct Entry {
        const FileListItem* Item;
        int ImageIndex;
    };
    CImageList& imageList_;
    std::list<Entry> entries_;
    std::unordered_map<const FileListItem*, std::list<Entry>::iterator> lookup_;
    std::vector<int> freeSlots_;
};
