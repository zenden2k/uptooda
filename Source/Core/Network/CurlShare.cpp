#include "CurlShare.h"
#include "Core/Logging.h"

#include <ctime>
#include <memory>
#include <sstream>
#include <string_view>

namespace {
CURLcode ReadCookies(CURL* handle, CurlShare::CookieSnapshot& cookies) {
    curl_slist* list = nullptr;
    auto result = curl_easy_getinfo(handle, CURLINFO_COOKIELIST, &list);
    if (result != CURLE_OK) {
        return result;
    }
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> owner(list, curl_slist_free_all);
    const auto now = std::time(nullptr);
    for (auto item = list; item; item = item->next) {
        // Netscape format: domain, subdomains, path, secure, expiry, name, value.
        std::istringstream row(item->data);
        std::string domain, subdomains, path, secure, name;
        long long expiry;
        if (!std::getline(row, domain, '\t') || !std::getline(row, subdomains, '\t') || !std::getline(row, path, '\t')
            || !std::getline(row, secure, '\t') || !(row >> expiry) || row.get() != '\t'
            || !std::getline(row, name, '\t')) {
            continue;
        }
        if (expiry != 0 && expiry <= now) {
            continue;
        }
        constexpr std::string_view HTTP_ONLY = "#HttpOnly_";
        if (domain.starts_with(HTTP_ONLY)) {
            domain.erase(0, HTTP_ONLY.size());
        }
        cookies[{ domain, path, name }] = item->data;
    }
    return CURLE_OK;
}
}

CURLcode CurlShare::loadCookies(CURL* handle, CookieSnapshot& before) {
    auto result = curl_easy_setopt(handle, CURLOPT_COOKIELIST, "ALL");
    if (result != CURLE_OK) {
        return result;
    }
    {
        std::lock_guard lock(cookieMutex_);
        before = cookies_;
    }
    for (const auto& [key, line] : before) {
        result = curl_easy_setopt(handle, CURLOPT_COOKIELIST, line.c_str());
        if (result != CURLE_OK) {
            return result;
        }
    }
    return CURLE_OK;
}

CURLcode CurlShare::saveCookies(CURL* handle, const CookieSnapshot& before) {
    CookieSnapshot after;
    auto result = ReadCookies(handle, after);
    if (result != CURLE_OK) {
        return result;
    }

    // Merge only this request's changes, preserving concurrent updates.
    std::lock_guard lock(cookieMutex_);
    for (const auto& [key, line] : before) {
        auto current = cookies_.find(key);
        if (!after.contains(key) && current != cookies_.end() && current->second == line) {
            cookies_.erase(current);
        }
    }
    for (const auto& [key, line] : after) {
        auto previous = before.find(key);
        if (previous == before.end() || previous->second != line) {
            cookies_[key] = line;
        }
    }
    return CURLE_OK;
}

CurlShare::CurlShare() {
    share_ = curl_share_init();
    CURLSHcode shareError;
    curl_share_setopt(share_, CURLSHOPT_USERDATA, this);

    shareError = curl_share_setopt(share_, CURLSHOPT_LOCKFUNC, lockData);
    if (shareError) {
        LOG(ERROR) << "share set opt wrong";
        return;
    }
    shareError = curl_share_setopt(share_, CURLSHOPT_UNLOCKFUNC, unlockData);
    if (shareError) {
        LOG(ERROR) << "share set opt wrong";
        return;
    }
    shareError = curl_share_setopt(share_, CURLSHOPT_SHARE, CURL_LOCK_DATA_DNS);
    if (shareError) {
        LOG(ERROR) << "share set opt wrong";
        return;
    }
    shareError = curl_share_setopt(share_, CURLSHOPT_SHARE, CURL_LOCK_DATA_SSL_SESSION);
    if (shareError) {
        LOG(ERROR) << "share set opt wrong";
        return;
    }
}

CurlShare::~CurlShare() {
    curl_share_cleanup(share_);
}

CURLSH* CurlShare::getHandle() const {
    return share_;
}

void CurlShare::lockData(CURL* handle, curl_lock_data data, curl_lock_access, void* useptr) {
    auto pthis = static_cast<CurlShare*>(useptr);
    pthis->mutexes_[data].lock();
}
/* unlock callback */
void CurlShare::unlockData(CURL* handle, curl_lock_data data, void* useptr) {
    auto pthis = static_cast<CurlShare*>(useptr);
    pthis->mutexes_[data].unlock();
}
