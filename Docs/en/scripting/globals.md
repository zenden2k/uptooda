# Global functions

`JsonValue` means `null`, `integer`, `float`, `bool`, `string`, an array of JSON values, or a table with string keys and JSON values. `void` means the function returns no value.

## Data and strings

| Function | Return type | Details |
| --- | --- | --- |
| `AnsiToUtf8(str: string, codepage: integer)` | `string` | Decodes bytes from the specified Windows code page into UTF-8. See [Windows code pages](#windows-code-pages). |
| `Utf8ToAnsi(str: string, codepage: integer)` | `string` | Encodes UTF-8 text as bytes in the specified Windows code page. See [Windows code pages](#windows-code-pages). |
| `JsonEscapeString(src: string)` | `string` | Escapes a string for use in JSON. Returns a string with quotes. |
| `ParseJSON(json: string)` | `JsonValue` | Recursively maps JSON to Squirrel values. Invalid input returns `null`, the same result as a valid JSON null.<br>**Since** 1.3.0 |
| `ToJSON(value: JsonValue)` | `string` | Serializes JSON-compatible values recursively. Unsupported Squirrel objects are serialized as JSON null. Table keys are used as strings. |
| `RandomString(length: integer)` | `string` | Generates random string of given length<br>**Since** 1.4.1 |
| `StrReplace(text: string, s: string, d: string)` | `string` | Replaces every non-overlapping occurrence of the literal string `s` with `d`. An empty `s` leaves the text unchanged. |
| `HtmlEntitiesDecode(src: string)` | `string` | Decodes named and numeric HTML character references into UTF-8. For example, `&amp;` becomes `&`. |
| `UrlEncode(value: string)` | `string` | URL-encodes string. This function is convenient when encoding a string to be used in a query part of a URL.<br>**Since** 1.4.0 |
| `CRegExp(expression: string, flags: string)` | `RegularExpression` | Compiles the expression with the supplied PCRE flags. Pass an empty string for no flags. |

## Files and paths

| Function | Return type | Details |
| --- | --- | --- |
| `GetScriptsDirectory()` | `string` | Returns path to squirrel scripts directory.<br>**Since** 1.3.1 |
| `ExtractFileName(path: string)` | `string` | Returns the part after the last path separator, including the extension. Accepts both forward slashes and backslashes. |
| `GetFileExtension(path: string)` | `string` | Returns the suffix after the last dot in the filename, without the dot. Returns an empty string when there is no extension. |
| `GetFileMimeType(filename: string)` | `string` | Returns the MIME file type (for example, "text/html"), analyzing the contents of the file. File must exist. (in Windows, the FindMimeFromData function is used. In unix, the command 'file -b –mime-type' is used.). |
| `GetFileContents(filename: string)` | `string` | Reads the file as bytes. On a read error it logs an error and returns an empty string.<br>**Since** 1.3.0 |
| `GetFileContentsEx(filename: string, offset: integer, size: integer, allowPartialRead: bool)` | `string` | Reads a byte range. Set `allowPartialRead` to accept fewer bytes at the end of the file.<br>**Since** 1.4.3 |
| `GetTempDirectory()` | `string` | Returns the directory for temporary files<br>**Since** 1.3.0 |
| `ExtractFileNameNoExt(fileName: string)` | `string` | Extract the file name without extension from the path.<br>**Since** 1.3.0 |
| `ExtractFilePath(fileName: string)` | `string` | Extract directory name from path.<br>**Since** 1.3.0 |
| `GenerateRandomFilename(path: string, suffixLen: integer)` | `string` | Generates file path with alphanumeric suffix<br>**Since** 1.4.1 |
| `CopyFile(src: string, dest: string, overwrite: bool)` | `bool` | Copies the source file to the destination. Set `overwrite` to `true` to replace an existing destination file. Returns `false` on a filesystem error. |
| `CreateDirectory(path: string, mode: integer)` | `bool` | Creates a directory (recursively). The `mode` parameter is ignored in Windows. |
| `FileExists(fileName: string)` | `bool` | Checks if a file exists.<br>**Since** 1.3.0 |
| `MoveFileOrFolder(from: string, to: string)` | `bool` | Renames/moves a file or folder.<br>**Since** 1.3.0 |
| `PutFileContents(filename: string, content: string)` | `bool` | Write data to a file<br>**Since** 1.3.0 |
| `DeleteFile(utf8Filename: string)` | `bool` | Removes the file at the UTF-8 path. Returns `true` if the file was removed or the path was already absent, and `false` on a filesystem error. |
| `GetFileSize(filename: string)` | `integer` | Returns the size of the file in bytes.<br>**Since** 1.3.0 |
| `GetFileSizeDouble(filename: string)` | `integer` | Compatibility alias for `GetFileSize`. It returns an integer despite its name.<br>**Since** 1.3.0 |
| `GetImageInfo(filename: string)` | `table` | Returns `{ Width: integer, Height: integer }`. The current non-Windows implementation returns zero dimensions.<br>**Since** 1.3.2.4616 |

## Cryptography and encoding

| Function | Return type | Details |
| --- | --- | --- |
| `Md5(data: string)` | `string` | Calculates the md5 hash of a string.<br>**Since** 1.4.0 |
| `Md5Crypt(password: string, salt: string)` | `string` | Calculates the hash using MD5-Crypt algorythm. Similar to the 'openssl passwd -1 -salt [salt] [password]' command.<br>**Since** 1.4.3 |
| `Md5FromFile(filename: string)` | `string` | Calculates the md5 hash of a given file.<br>**Since** 1.4.0 |
| `Sha1(data: string)` | `string` | Calculates the sha1-hash of a given string<br>**Since** 1.4.0 |
| `Sha1FromFile(filename: string)` | `string` | Calculates the sha1-hash of a given file<br>**Since** 1.4.0 |
| `Sha1FromFileWithPrefix(filename: string, prefix: string, postfix: string)` | `string` | Calculates the sha1-hash of a given file, prepeding file with prefix and adding postfix at the end while calculating hash<br>**Since** 1.4.0 |
| `HmacSha1(key: string, data: string, base64: bool)` | `string` | Generate a keyed hash value using the HMAC method and sha1 hashing algorythm<br>**Since** 1.4.0 |
| `Sha256(data: string)` | `string` | Calculates the sha256-hash of a given string<br>**Since** 1.4.0 |
| `Sha256FromFile(filename: string, offset: integer, chunkSize: integer)` | `string` | Calculates the sha256-hash of a given file<br>**Since** 1.4.0 |
| `Sha512(data: string)` | `string` | Calculates the sha512-hash of a given string<br>**Since** 1.4.3 |
| `Sha512FromFile(filename: string, offset: integer, chunkSize: integer)` | `string` | Calculates the sha512-hash of a given file<br>**Since** 1.4.3 |
| `XXH64(data: string)` | `string` | Hashes the input bytes with xxHash64 using seed `0` and returns 16 lowercase hexadecimal digits. |
| `XXH64FromFile(path: string, offset: integer, chunkSize: integer)` | `string` | Hashes the entire file with xxHash64 and returns 16 lowercase hexadecimal digits. Pass `0` for `offset` and `chunkSize`, which are currently ignored. Returns an empty string if the file cannot be opened. |
| `Base64Decode(data: string)` | `string` | Decodes standard Base64 text into the original bytes. The result can contain binary data. |
| `Base64Encode(data: string)` | `string` | Encodes the input bytes as standard Base64 text. |
| `CryptographicRandomBytes(length: integer)` | `string` | Returns the requested number of cryptographically secure random bytes. |
| `EncryptRfc8188(data: string, key: string)` | `string` | Encrypts data using RFC 8188 aes128gcm content coding. The key must contain exactly 16 raw bytes. |

## Application and scripting

| Function | Return type | Details                                                                                                                                                                        |
| --- | --- |--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| `GetAppLanguageFile()` | `string` | Returns name of the application's current language file (without .lng extension). For example: "English", "Russian".<br>**Since** 1.3.1                                        |
| `include(filename: string)` | `function` | Compiles and immediately runs the UTF-8 file. Returns its compiled script closure. Relative paths resolve from the calling script’s directory. Missing or invalid files throw. |
| `Translate(key: string, originalText: string)` | `string` | Looks up a translation by key and falls back to the supplied text. See [localization](callbacks.md#localization).                                                              |
| `GetAppVersion()` | `table` | Returns `{ Major: integer, Minor: integer, Release: integer, Build: integer, Gui: bool }`. Only `Gui` is set when version information is unavailable.<br>**Since** 1.3.1       |
| `Random()` | `integer` | Returns a random number.<br>**Since** 1.4.0                                                                                                                                    |
| `Sleep(msec: integer)` | `void` | The script falls asleep for the specified number of milliseconds.<br>**Since** 1.4.0                                                                                           |
| `AskUserCaptcha(nm: NetworkClient, url: string)` | `string` | Shows the captcha input dialog. url - address of the CAPTCHA image. It return the text entered by the user.                                                                    |
| `InputDialog(text: string, defaultValue: string)` | `string` | Displays a prompt in a dialog box, waits for the user to input text or click a button, and returns a String containing the contents of the text box.                           |
| `ShellOpenUrl(url: string)` | `bool` | Opens a URL/file in a standard browser/associated application.<br>**Since** 1.2.9.4185                                                                                         |
| `GetAppLanguage()` | `string` | Returns application's current language. For example : "en", "ru".                                                                                                              |
| `GetAppLocale()` | `string` | Returns application's current locale. For example : "en_US", "ru_RU".                                                                                                          |
| `WriteLog(level: string, message: string)` | `void` | Pass `error` or `info` to select the log level. Other values log a warning.                                                                                                    |
| `GetCurrentScriptFileName()` | `string` | Returns the file name registered for the current VM.                                                                                                                           |
| `GetCurrentThreadId()` | `string` | Returns a string identifying the current thread.                                                                                                                               |
| `MessageBox(message: string, title: string, buttons: string, type: string)` | `string` | Displays a message and waits for a response. Returns the [selected button code](#messagebox-options).                                                                          |
| `GetDeviceId()` | `string` | Returns the device ID from the app settings, or an empty string when settings are unavailable.                                                                                 |
| `GetDeviceName()` | `string` | Returns a name derived from the operating system and, on Windows, the computer name when available.                                                                            |
| `GetEnvDecode(name: string)` | `string` | Reads an application environment value by name. Wrapped values are decoded by Uptooda.                                                                                         |
| `DebugMessage(msg: string, isResponseBody: bool)` | `void` | Shows a dialog box with a diagnostic message.                                                                                                                                  |
| `tr(key: string, originalText: string)` | `string` | Alias for `Translate`, registered after the script loads if the script did not define it.<br>**Since** 1.3.1                                                                   |

## Windows code pages

Both functions take a numeric Windows code-page identifier. For example, use `1251` for Windows Cyrillic, `1252` for Windows Western European, or `65001` for UTF-8. See the [code-page table used by Uptooda](https://github.com/zenden2k/uptooda/blob/master/Source/Core/3rdpart/CodePages.cpp).

- For `AnsiToUtf8`, `codepage` describes the source bytes. On Windows, an identifier absent from Uptooda's table leaves the bytes unchanged.
- For `Utf8ToAnsi`, `codepage` selects the output encoding and is passed directly to Windows.
- On other platforms, both functions log a warning and return the input unchanged.

## MessageBox options

Pass the text in `message` and the window caption in `title`. Use the uppercase values below for `buttons` and `type`.

| `buttons` | Possible button codes |
| --- | --- |
| `OK` | `OK` |
| `YES_NO` | `YES`, `NO` |
| `YES_NO_CANCEL` | `YES`, `NO`, `CANCEL` |
| `ABORT_RETRY_IGNORE` | `ABORT`, `TRY`, `IGNORE` |
| `CANCEL_TRY_CONTINUE` | `CANCEL`, `TRY`, `CONTINUE` |
| `OK_CANCEL` | `OK`, `CANCEL` |
| `RETRY_CANCEL` | `TRY`, `CANCEL` |

The `type` argument selects the icon. Use `EXCLAMATION`, `WARNING`, `INFORMATION`, `QUESTION`, or `ERROR`. Pass an empty string to omit the icon.

The table gives the Windows GUI results. The Qt GUI uses `IGNORE` in place of `CONTINUE` for `CANCEL_TRY_CONTINUE`. Both GUIs return `TRY` for Retry and an empty string when there is no recognized result. The CLI ignores the icon, prints the prompt, and returns the selected token from `buttons`, so Retry returns `RETRY`.
