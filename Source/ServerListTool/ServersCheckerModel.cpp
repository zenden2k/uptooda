#include "ServersCheckerModel.h"

#include <tuple>

#include "Core/Settings/BasicSettings.h"
#include "Func/MyEngineList.h"

namespace ServersListTool {

ServersCheckerModel::ServersCheckerModel(CMyEngineList* engineList) : engineList_(engineList) {
}

void ServersCheckerModel::refreshRows(BasicSettings& settings) {
    std::map<std::tuple<std::string, int, std::string>, std::unique_ptr<ServerData>> previousRows;
    for (auto& row : items_) {
        auto key = std::make_tuple(row->ued->Name, row->serverType, row->ProfileName);
        previousRows.emplace(std::move(key), std::move(row));
    }
    items_.clear();

    std::lock_guard lock(settings.serverSettingsMutex_);
    auto builtInScripts = CUploadEngineListBase::builtInScripts();
    int serverNumber = 0;

    for (int i = 0; i < engineList_->count(); i++) {
        const CUploadEngineData* ued = engineList_->byIndex(i);
        if (std::find(builtInScripts.begin(), builtInScripts.end(), ued->PluginName) != builtInScripts.end()) {
            continue;
        }

        const auto accounts = settings.ServersSettings.find(ued->Name);
        const bool requiresAccount = ued->NeedAuthorization == CUploadEngineData::naObligatory;
        auto addServer = [&](int serverType) {
            ++serverNumber;
            const size_t firstRow = items_.size();
            auto addRow = [&](const std::string& profileName) {
                auto previous = previousRows.find({ ued->Name, serverType, profileName });
                auto row
                    = previous == previousRows.end() ? std::make_unique<ServerData>() : std::move(previous->second);
                row->ued = ued;
                row->serverType = serverType;
                row->ServerNumber = serverNumber;
                row->ProfileName = profileName;
                row->IsAccountRow = requiresAccount || !profileName.empty();
                row->IsChildRow = items_.size() != firstRow;
                row->IsLastChild = false;
                items_.push_back(std::move(row));
            };

            if (!requiresAccount) {
                addRow({ });
            }
            if (ued->NeedAuthorization != CUploadEngineData::naNotAvailable
                && accounts != settings.ServersSettings.end()) {
                for (const auto& [profileName, accountSettings] : accounts->second) {
                    if (!profileName.empty()) {
                        addRow(profileName);
                    }
                }
            }
            if (items_.size() == firstRow) {
                addRow({ });
            }
            items_.back()->IsLastChild = items_.back()->IsChildRow;
        };

        if (ued->hasType(CUploadEngineData::TypeFileServer)) {
            addServer(CUploadEngineData::TypeFileServer);
        } else if (ued->hasType(CUploadEngineData::TypeImageServer)) {
            addServer(CUploadEngineData::TypeImageServer);
        }

        if (ued->hasType(CUploadEngineData::TypeUrlShorteningServer)) {
            addServer(CUploadEngineData::TypeUrlShorteningServer);
        }
    }
}

std::string ServersCheckerModel::getItemText(int row, int column) const {
    const auto* item = getDataByIndex(row);
    if (!item) {
        return { };
    }
    const ServerData& serverData = *item;
    if (column == 0) {
        if (serverData.IsChildRow) {
            return serverData.IsLastChild ? "\xE2\x94\x94" : "\xE2\x94\x9C"; // UTF-8 tree branches
        }
        return std::to_string(serverData.ServerNumber);
    } else if (column == 1) {
        if (serverData.IsChildRow) {
            return { };
        }
        std::string name = serverData.ued->Name;
        if (serverData.serverType == CUploadEngineData::TypeUrlShorteningServer) {
            name += "  [URL Shortener]";
        }
        return name;
    } else if (column == 2) {
        if (!serverData.ProfileName.empty()) {
            return serverData.ProfileName;
        }
        if (serverData.IsAccountRow) {
            return "required";
        }
        return serverData.ued->NeedAuthorization == CUploadEngineData::naAvailable ? "+" : "-";
    } else if (column == 3) {
        if (serverData.finished) {
            return serverData.strMark();
        } if (serverData.skip) {
            return "<SKIP>";
        } else {
            return serverData.statusText();
        }
    } else if (column == 4) {
        std::string directUrlCellText = serverData.directUrl();
        std::string directUrlInfo = serverData.directUrlInfo();
        if (!directUrlInfo.empty()) {
            directUrlCellText = directUrlInfo + " [" + directUrlCellText + "]";
        }
        return directUrlCellText;
    } else if (column == 5) {
        std::string thumbUrlCellText = serverData.thumbUrl();
        std::string thumbUrlInfo = serverData.thumbUrlInfo();
        if (!thumbUrlInfo.empty()) {
            thumbUrlCellText = thumbUrlInfo + " [" + thumbUrlCellText + "]";
        }
        return thumbUrlCellText;
    } else if (column == 6) {
        std::string viewUrlCellText = serverData.viewurl();
        std::string viewUrlInfo = serverData.viewUrlInfo();
        if (!viewUrlInfo.empty()) {
            viewUrlCellText = viewUrlInfo + " [" + viewUrlCellText + "]";
        }
        return viewUrlCellText;
    } else if (column == 7) {
        return serverData.timeStr();
    }
    return {};
}

uint32_t ServersCheckerModel::getItemColor(size_t row) const {
    const auto* item = getDataByIndex(row);
    return item ? item->color : 0;
}

size_t ServersCheckerModel::getCount() const {
    return items_.size();
}

void ServersCheckerModel::notifyRowChanged(size_t row) {
    if (row < items_.size() && rowChangedCallback_) {
        rowChangedCallback_(row);
    }
}

ServerData* ServersCheckerModel::getDataByIndex(size_t row) const {
    if (row >= items_.size()) {
        return nullptr;
    }
    return items_[row].get();
}

void ServersCheckerModel::setOnRowChangedCallback(std::function<void(size_t)> callback) {
    rowChangedCallback_ = std::move(callback);
}

void ServersCheckerModel::resetData() {
    for (auto& it : items_) {
        it->clearInfo();
    }
}

}
