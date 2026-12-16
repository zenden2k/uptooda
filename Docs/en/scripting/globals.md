# Global functions

`JsonValue` means `null`, `integer`, `float`, `bool`, `string`, an array of JSON values, or a table with string keys and JSON values. `void` means the function returns no value.

## Data and strings

| Function | Return type | Details |
| --- | --- | --- |
| `AnsiToUtf8(str: string, codepage: integer)` | `string` | Converts from the specified Windows code page to UTF-8. On other platforms it returns the input unchanged. |
| `Utf8ToAnsi(str: string, codepage: integer)` | `string` | Converts UTF-8 to the specified Windows code page. On other platforms it returns the input unchanged. |
| `JsonEscapeString(src: string)` | `string` | Escapes a string for use in JSON. Returns a string with quotes. |
| `ParseJSON(json: string)` | `JsonValue` | Recursively maps JSON to Squirrel values. Invalid input returns `null`, the same result as a valid JSON null. |
| `ToJSON(value: JsonValue)` | `string` | Serializes JSON-compatible values recursively. Unsupported Squirrel objects are serialized as JSON null. Table keys are used as strings. |
| `RandomString(length: integer)` | `string` | Generates random string of given length |
| `StrReplace(text: string, s: string, d: string)` | `string` |  |
| `HtmlEntitiesDecode(src: string)` | `string` |  |
| `url_encode(value: string)` | `string` | URL-encodes string. This function is convenient when encoding a string to be used in a query part of a URL. |
| `UrlEncode(value: string)` | `string` | URL-encodes string. This function is convenient when encoding a string to be used in a query part of a URL. |
| `CRegExp(expression: string, flags: string)` | `RegularExpression` | Compiles the expression with the supplied PCRE flags. Pass an empty string for no flags. |

## Files and paths

| Function | Return type | Details |
| --- | --- | --- |
| `GetScriptsDirectory()` | `string` | Returns path to squirrel scripts directory. |
| `ExtractFileName(path: string)` | `string` |  |
| `GetFileExtension(path: string)` | `string` |  |
| `GetFileMimeType(filename: string)` | `string` | Returns the MIME file type (for example, "text / html"), analyzing the contents of the file. File must exist. (in Windows, the FindMimeFromData function is used. In unix, the command 'file -b –mime-type' is used.). |
| `GetFileContents(filename: string)` | `string` | Reads the file as bytes. On a read error it logs an error and returns an empty string. |
| `GetFileContentsEx(filename: string, offset: integer, size: integer, allowPartialRead: bool)` | `string` | Reads a byte range. Set `allowPartialRead` to accept fewer bytes at the end of the file. |
| `GetTempDirectory()` | `string` | Returns the directory for temporary files |
| `ExtractFileNameNoExt(fileName: string)` | `string` | Extract the file name without extension from the path. |
| `ExtractFilePath(fileName: string)` | `string` | Extract directory name from path. |
| `GenerateRandomFilename(path: string, suffixLen: integer)` | `string` | Generates file path with alphanumeric suffix |
| `CopyFile(src: string, dest: string, overwrite: bool)` | `bool` |  |
| `CreateDirectory(path: string, mode: integer)` | `bool` | Creates a directory (recursively). The mode parameter is ignored in Windows. |
| `FileExists(fileName: string)` | `bool` | Checks if a file exists. |
| `MoveFileOrFolder(from: string, to: string)` | `bool` | Renames/moves a file or folder. |
| `PutFileContents(filename: string, content: string)` | `bool` | Write data to a file |
| `DeleteFile(utf8Filename: string)` | `bool` |  |
| `GetFileSize(filename: string)` | `integer` | Returns the size of the file in bytes. |
| `GetFileSizeDouble(filename: string)` | `integer` | Compatibility alias for `GetFileSize`. It returns an integer despite its name. |
| `GetImageInfo(filename: string)` | `table` | Returns `{ Width: integer, Height: integer }`. The current non-Windows implementation returns zero dimensions. |

## Cryptography and encoding

| Function | Return type | Details |
| --- | --- | --- |
| `md5(data: string)` | `string` | Calculates the md5 hash of a string. |
| `Md5(data: string)` | `string` | Calculates the md5 hash of a string. |
| `Md5Crypt(password: string, salt: string)` | `string` | Calculates the hash using MD5-Crypt algorythm. Similar to the 'openssl passwd -1 -salt [salt] [password]' command. |
| `md5_file(filename: string)` | `string` | Calculates the md5 hash of a given file. |
| `Md5FromFile(filename: string)` | `string` | Calculates the md5 hash of a given file. |
| `sha1(data: string)` | `string` | Calculates the sha1-hash of a given string |
| `Sha1(data: string)` | `string` | Calculates the sha1-hash of a given string |
| `sha1_file(filename: string)` | `string` | Calculates the sha1-hash of a given file |
| `Sha1FromFile(filename: string)` | `string` | Calculates the sha1-hash of a given file |
| `sha1_file_prefix(filename: string, prefix: string, postfix: string)` | `string` | Calculates the sha1-hash of a given file, prepeding file with prefix and adding postfix at the end while calculating hash |
| `Sha1FromFileWithPrefix(filename: string, prefix: string, postfix: string)` | `string` | Calculates the sha1-hash of a given file, prepeding file with prefix and adding postfix at the end while calculating hash |
| `hmac_sha1(key: string, data: string, base64: bool)` | `string` | Generate a keyed hash value using the HMAC method and sha1 hashing algorythm |
| `HmacSha1(key: string, data: string, base64: bool)` | `string` | Generate a keyed hash value using the HMAC method and sha1 hashing algorythm |
| `Sha256(data: string)` | `string` | Calculates the sha256-hash of a given string |
| `Sha256FromFile(filename: string, offset: integer, chunkSize: integer)` | `string` | Calculates the sha256-hash of a given file |
| `Sha512(data: string)` | `string` | Calculates the sha512-hash of a given string |
| `Sha512FromFile(filename: string, offset: integer, chunkSize: integer)` | `string` | Calculates the sha512-hash of a given file |
| `XXH64(data: string)` | `string` |  |
| `XXH64FromFile(path: string, offset: integer, chunkSize: integer)` | `string` |  |
| `Base64Decode(data: string)` | `string` |  |
| `Base64Encode(data: string)` | `string` |  |
| `CryptographicRandomBytes(length: integer)` | `string` | Returns the requested number of cryptographically secure random bytes. |
| `EncryptRfc8188(data: string, key: string)` | `string` | Encrypts data using RFC 8188 aes128gcm content coding. The key must contain exactly 16 raw bytes. |

## Application and scripting

| Function | Return type | Details |
| --- | --- | --- |
| `GetAppLanguageFile()` | `string` | Returns name of the application's current language file (without .lng extension). For example: "English", "Russian". |
| `include(filename: string)` | `function` | Compiles and immediately runs the UTF-8 file. Returns its compiled script closure. Relative paths resolve from the calling script’s directory. Missing or invalid files throw. |
| `Translate(key: string, originalText: string)` | `string` | Looks up a translation by key and falls back to the supplied text. See [localization](callbacks.md#localization). |
| `GetAppVersion()` | `table` | Returns `{ Major: integer, Minor: integer, Release: integer, Build: integer, Gui: bool }`. Only `Gui` is set when version information is unavailable. |
| `random()` | `integer` | Returns a random number. |
| `Random()` | `integer` | Returns a random number. |
| `sleep(msec: integer)` | `void` | The script falls asleep for the specified number of milliseconds. |
| `Sleep(msec: integer)` | `void` | The script falls asleep for the specified number of milliseconds. |
| `AskUserCaptcha(nm: NetworkClient, url: string)` | `string` | Shows the captcha input dialog. |
| `InputDialog(text: string, defaultValue: string)` | `string` | Displays a prompt in a dialog box, waits for the user to input text or click a button, and returns a String containing the contents of the text box. |
| `ShellOpenUrl(url: string)` | `bool` | Opens a URL/file in a standard browser/associated application. |
| `GetAppLanguage()` | `string` | Returns application's current language. For example : "en", "ru". |
| `GetAppLocale()` | `string` | Returns application's current locale. For example : "en_US", "ru_RU". |
| `WriteLog(level: string, message: string)` | `void` | Pass `error` or `info` to select the log level. Other values log a warning. |
| `GetCurrentScriptFileName()` | `string` | Returns the file name registered for the current VM. |
| `GetCurrentThreadId()` | `string` | Returns a string identifying the current thread. |
| `MessageBox(message: string, title: string, buttons: string, type: string)` | `string` | Shows a dialog box with a message |
| `GetDeviceId()` | `string` | Returns the device ID from the app settings, or an empty string when settings are unavailable. |
| `GetDeviceName()` | `string` | Returns a name derived from the operating system and, on Windows, the computer name when available. |
| `GetEnvDecode(name: string)` | `string` | Reads an application environment value by name. Wrapped values are decoded by Uptooda. |
| `DebugMessage(msg: string, isResponseBody: bool)` | `void` |  |
| `tr(key: string, originalText: string)` | `string` | Alias for `Translate`, registered after the script loads if the script did not define it. |
