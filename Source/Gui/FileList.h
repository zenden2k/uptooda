#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Core/IFileList.h"
#include "atlheaders.h"

class FileListItem : public IFileListItem {
public:
    CString FileName;
    CString VirtualFileName;
    size_t ThumbnailRevision = 0;
    bool ThumbnailRequested = false;
    std::string getFileName() const override;
    std::string getMimeType() const override;
    void setMimeType(const std::string& mimeType) override;
    bool isImage() const override;
    void setSkipped(bool enable) override;
    bool isSkipped() const override;

private:
    friend class FileList;
    size_t index_ = 0;
    std::string mimeType_;
    bool skipped_ = false;
};

class FileList : public IFileList {
public:
    size_t getFileCount() const override;
    IFileListItem* getFile(size_t index) override;
    FileListItem& operator[](size_t index);
    const FileListItem& operator[](size_t index) const;
    std::shared_ptr<FileListItem> getItem(size_t index) const;
    int indexOf(const FileListItem* item) const;
    void add(LPCTSTR fileName, LPCTSTR title);
    void removeItems(const std::vector<int>& indices);
    void clear();
    // Indices must be sorted and unique. Position refers to the original order.
    size_t moveItems(const std::vector<int>& indices, size_t position);

private:
    void updateIndices();
    std::vector<std::shared_ptr<FileListItem>> items_;
};
