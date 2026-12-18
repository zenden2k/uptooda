/*

    Uptooda - free application for uploading images/files to the Internet

    Copyright 2007-2025 Sergey Svistunov (zenden2k@gmail.com)

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.

*/

#ifndef IU_CORE_UTILS_STRINGUTILS_H
#define IU_CORE_UTILS_STRINGUTILS_H

#include <string>
#include <string_view>
#include <vector>
#include <boost/format.hpp>
#include "CoreTypes.h"

namespace IuStringUtils
{
    std::string Trim(const std::string& str);
    std::string_view TrimSV(std::string_view str);
    std::string Replace(const std::string& text, const std::string& s, const std::string& d);
    void Split(const std::string& str, const std::string& delimiters, std::vector<std::string>& tokens, int maxCount = -1);
    std::vector<std::string_view> SplitSV(std::string_view strv, std::string_view delims, int maxCount = -1);

    template <typename T, typename = void>
    struct has_push_back : std::false_type {};

    template <typename T>
    struct has_push_back<T, std::void_t<decltype(std::declval<T>().push_back(std::declval<typename T::value_type>()))>>
        : std::true_type {};

    template <typename OutputIterator>
    void SplitTo(const std::string& str, const std::string& delimiters,
        OutputIterator output, int maxCount = -1) {
        // Skip delimiters at beginning
        std::string::size_type lastPos = str.find_first_not_of(delimiters, 0);
        // Find first "non-delimiter"
        std::string::size_type pos = str.find_first_of(delimiters, lastPos);
        int counter = 0;

        while (std::string::npos != pos || std::string::npos != lastPos) {
            counter++;
            if (maxCount > 0 && counter == maxCount) {
                *output++ = str.substr(lastPos, str.length());
                break;
            } else {
                // Found a token, add it via iterator
                *output++ = str.substr(lastPos, pos - lastPos);
            }
            // Skip delimiters. Note the "not_of"
            lastPos = str.find_first_not_of(delimiters, pos);
            // Find next "non-delimiter"
            pos = str.find_first_of(delimiters, lastPos);
        }
    }

    // Version for containers with push_back (vector, list, deque...)
    template <typename Container,
              typename std::enable_if<has_push_back<Container>::value, int>::type = 0>
    void Split(const std::string& str, const std::string& delimiters, Container& result) {
        SplitTo(str, delimiters, std::back_inserter(result));
    }

    // Version for containers without push_back (set, unordered_set, map...)
    template <typename Container,
              typename std::enable_if<!has_push_back<Container>::value, int>::type = 0>
    void Split(const std::string& str, const std::string& delimiters, Container& result) {
        SplitTo(str, delimiters, std::inserter(result, result.end()));
    }

    template <typename Container>
    std::string Join(const Container& container, const std::string& delim) {
        std::ostringstream result;
        auto it = container.begin();

        if (it != container.end()) {
            result << *it; 
            ++it;
            for (; it != container.end(); ++it) {
                result << delim << *it; 
            }
        }
        return result.str();
    }

    std::string Tail(std::string const& source, size_t length);

    // Current version of ToLower and ToUpper works only with ASCII strings
    std::string ToLower(const std::string& str);
    std::string ToUpper(const std::string& str);

    int StrCaseInsensitiveCompare(const std::string& s1, const std::string& s2);
    std::string ConvertUnixLineEndingsToWindows(const std::string& text);
    size_t LengthOfUtf8String(const std::string &utf8_string);
    // Throws std::invalid_argument with a localized message if the UTF-8 file name is invalid.
    void CheckFileName(const std::string& fileName);
    boost::format Format(const char* str);
    boost::format Format(const std::string& str);
    boost::wformat FormatWide(const wchar_t* str);
    boost::wformat FormatWide(const std::wstring& str);

    constexpr auto NoMatch = 1;
    constexpr auto FileName = 0x1;
    constexpr auto NoEscape = 0x2;
    constexpr auto Period = 0x4;
    constexpr auto LeadingDir = 0x8;
    constexpr auto FoldCase = 0x10;

    int PatternMatch(std::string_view pat, std::string_view str, int opts);

    inline bool Match(std::string_view needle, std::string_view haystack) {
        return PatternMatch(needle, haystack, 0) == 0;
    }

    std::string RandomString(std::size_t length);

    int StringToInt(const std::string& str);
    int64_t StringToInt64(const std::string& str);
};

#endif
