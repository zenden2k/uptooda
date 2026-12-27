#include <cstring>
#include <memory>
#include "Core/Network/CurlShare.h"

#include <curl/curl.h>
#include <gtest/gtest.h>


class CurlTest : public ::testing::Test {
public:
    static bool arrayContains(const char* const* protocols, const char* str) {
        size_t i = 0;
        const char* protocol;
        while ((protocol = protocols[i++]) != nullptr) {
            if (!strcmp(protocol, str)) {
                return true;
            }
        }
        return false;
    }
};

TEST_F(CurlTest, CurlTest) {
    curl_version_info_data * data = curl_version_info(CURLVERSION_NOW);
    ASSERT_TRUE(data->protocols != nullptr);  
    ASSERT_TRUE(data->feature_names != nullptr);  
    EXPECT_TRUE(arrayContains(data->protocols, "sftp"));
    EXPECT_TRUE(arrayContains(data->protocols, "ftp"));
    EXPECT_TRUE(arrayContains(data->protocols, "http"));
    EXPECT_TRUE(arrayContains(data->protocols, "https"));

    EXPECT_NE(data->features & CURL_VERSION_SSL, 0);
#ifdef _WIN32
    EXPECT_NE(data->features & CURL_VERSION_UNICODE, 0);
#endif
    EXPECT_NE(data->features & CURL_VERSION_HTTPS_PROXY, 0);
    //EXPECT_NE(data->features & CURL_VERSION_IDN, 0);
    EXPECT_TRUE(data->ssl_version != nullptr);
    //EXPECT_NE(data->features & CURL_VERSION_HTTP2, 0);
}


TEST(CurlShareTest, MergeOverlappingRequests) {
    CurlShare share;
    using Handle = std::unique_ptr<CURL, decltype(&curl_easy_cleanup)>;
    Handle first(curl_easy_init(), curl_easy_cleanup);
    Handle second(curl_easy_init(), curl_easy_cleanup);
    ASSERT_TRUE(first && second);
    constexpr auto ORIGINAL = "example.org\tFALSE\t/\tFALSE\t0\tsid\told";
    constexpr auto UPDATED = "#HttpOnly_example.org\tFALSE\t/\tFALSE\t0\tsid\tnew";
    constexpr auto OTHER = "example.org\tFALSE\t/files\tFALSE\t0\tsid\tother";

    ASSERT_EQ(CURLE_OK, curl_easy_setopt(first.get(), CURLOPT_COOKIELIST, ORIGINAL));
    ASSERT_EQ(CURLE_OK, share.saveCookies(first.get(), { }));
    CurlShare::CookieSnapshot a, b;
    ASSERT_EQ(CURLE_OK, share.loadCookies(first.get(), a));
    ASSERT_EQ(CURLE_OK, share.loadCookies(second.get(), b));
    ASSERT_EQ(1u, b.size());
    EXPECT_EQ(ORIGINAL, b.begin()->second);

    ASSERT_EQ(CURLE_OK, curl_easy_setopt(first.get(), CURLOPT_COOKIELIST, UPDATED));
    ASSERT_EQ(CURLE_OK, curl_easy_setopt(second.get(), CURLOPT_COOKIELIST, OTHER));
    ASSERT_EQ(CURLE_OK, share.saveCookies(first.get(), a));
    ASSERT_EQ(CURLE_OK, share.saveCookies(second.get(), b));
    ASSERT_EQ(CURLE_OK, share.loadCookies(first.get(), a));
    ASSERT_EQ(CURLE_OK, share.loadCookies(second.get(), b));
    ASSERT_EQ(2u, a.size());
    EXPECT_EQ(UPDATED, a.at({ "example.org", "/", "sid" }));
    EXPECT_EQ(OTHER, a.at({ "example.org", "/files", "sid" }));

    ASSERT_EQ(CURLE_OK, curl_easy_setopt(first.get(), CURLOPT_COOKIELIST, "ALL"));
    ASSERT_EQ(CURLE_OK, share.saveCookies(first.get(), a));
    ASSERT_EQ(CURLE_OK, share.saveCookies(second.get(), b));
    ASSERT_EQ(CURLE_OK, share.loadCookies(second.get(), b));
    EXPECT_TRUE(b.empty());
    curl_slist* list = nullptr;
    ASSERT_EQ(CURLE_OK, curl_easy_getinfo(second.get(), CURLINFO_COOKIELIST, &list));
    EXPECT_EQ(nullptr, list);
    curl_slist_free_all(list);
}
