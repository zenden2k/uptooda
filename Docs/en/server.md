# Creating server XML files

## Contents

1. [Introduction](#introduction)
2. [Quick start](#quick-start)
3. [XML file structure](#xml-file-structure)
4. [Server element](#server-element)
5. [Info element](#info-element)
6. [Actions element](#actions-element)
7. [Result element](#result-element)
8. [Variable system](#variable-system)
9. [Regular expressions](#regular-expressions)
10. [Complete examples](#complete-examples)
11. [Debugging and testing](#debugging-and-testing)
12. [Writing scripts](#scripts)
13. [FAQ](#faq)

---

## Introduction

Uptooda can add support for new hosts through XML configuration files. This guide shows how to configure your own hosts for image and file uploads.

### Where to put the files

- **Portable version**: `Data\\Servers\\`
- **Installed version**: `%appdata%\\Uptooda\\Servers\\`

> ⚠️ **Important**: Updates overwrite `servers.xml`. Keep your custom settings in your own XML file.

---

## Quick start

### Minimal example

Create a file named `myserver.xml` with this basic structure:

```xml
<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Servers>
    <Server Name="My Server">
        <Actions>
            <Action Type="upload"
                    Url="https://api.example.com/upload"
                    PostParams="file=%filename%"
                    RegExp='"url":"([^"]+)"'
                    AssignVars="ImageUrl:0"/>
        </Actions>
        <Result ImageUrlTemplate="$(ImageUrl)"/>
    </Server>
</Servers>
```

### Configuration steps

1. **Read the API documentation** for the target host.
2. **Choose the host type** (images, files, or URLs).
3. **Define the upload actions**.
4. **Configure response handling**.
5. **Test** with `Debug="1"` or a debugging proxy.

---

## XML file structure

```xml
<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Servers>
    <Server Name="server_name" [attributes]>
        <Info>
            <SupportedFormats>
                <!-- Supported file formats -->
            </SupportedFormats>
        </Info>
        <Actions>
            <!-- Upload actions -->
        </Actions>
        <Result ImageUrlTemplate="..." ThumbUrlTemplate="..." DownloadUrlTemplate="..."/>
    </Server>
</Servers>
```

> 📝 **Note**: Save the file in UTF-8.

---

## Server element

### Required attributes

- `Name` — the name displayed for the host.

### Main attributes

| Attribute | Values | Description |
|----|----|----|
| `DisplayName` | Text | Display name of the host (version ≥ 1.4.6) |
| `Type` | `image`, `file`, `video`, `urlshortening`, `searchbyimage` | Host type |
| `FileHost` | `0`, `1` | 0 = image host, 1 = file host (deprecated, use `Type`) |
| `Type` | `file`, `image`, `urlshortening`, `video` | Host type |
| `Types` | `image file video urlshortening searchbyimage` | Space-separated list of types (version ≥ 1.3.2) |
| `Authorize` | `0`, `1`, `2` | 0 = authentication unavailable, 1 = supported, 2 = required |
| `MaxFileSize` | Number of bytes | Maximum file size (0 = unlimited) |
| `Debug` | `0`, `1` | Enable debug output |
| `MinVersion` | `x.x.x` or `x.x.x.xxxx` | Minimum app version (version ≥ 1.3.1) |

### Authentication attributes

| Attribute | Values | Description |
|----|----|----|
| `NeedPassword` | `0`, `1` | 1 = password required, 0 = password unnecessary |
| `LoginLabel` | Text | Login field label ("E-mail", "Login", "Username") |
| `PasswordLabel` | Text | Password field label ("Password", "API Key", "Token") |
| `RegistrationUrl` | URL | Link to the registration page |
| `WebsiteUrl` | URL | Host website address (version ≥ 1.4.1) |

### Technical attributes

| Attribute | Values | Description |
|----|----|----|
| `Plugin` | File name | Script file name without the `.nut` extension. Place the script in `Data\Scripts` and give the file the `.nut` extension. If this attribute has a value, the script handles all communication with the host and Uptooda ignores the contents of `<Actions>`. The `Actions` element is still required. |
| `Engine` | `MegaNz`, etc. | Built-in upload engine (version ≥ 1.3.2) |
| `UserAgent` | String | Custom User-Agent (version ≥ 1.3.2.4432) |
| `MaxThreads` | Number | Limit on concurrent connections (version ≥ 1.3.2) |
| `SupportsFolders` | `0`, `1` | The upload script supports albums |
| `DefaultForTypes` | `file image` | Types for which this host is the default (version ≥ 1.3.3) |
| `UploadToTempServer` | `0`, `1` | Upload to a temporary host for reverse image search (version ≥ 1.4.1) |

### Example with attributes

```xml
<Server Name="Imgur"
        Type="image"
        Authorize="1"
        MaxFileSize="10485760"
        RegistrationUrl="https://imgur.com/register"
        LoginLabel="Username"
        PasswordLabel="Password">
```

---

## Info element

### SupportedFormats element

Defines the supported file formats (version ≥ 1.4.1).

```xml
<SupportedFormats>
    <FormatGroup MaxFileSize="10485760" UserTypes="anon">
        <Format MimeType="image/jpeg,image/jpg">*.jpg,*.jpeg</Format>
        <Format MimeType="image/png">*.png</Format>
        <Format MimeType="image/gif">*.gif</Format>
    </FormatGroup>
    <FormatGroup MaxFileSize="52428800" UserTypes="reg">
        <Format MimeType="video/*">*.mp4,*.avi,*.mov</Format>
    </FormatGroup>
</SupportedFormats>
```

The `MimeType` attribute lists allowed MIME types, separated by commas. The element text lists file extensions, also separated by commas. Both lists accept wildcards. When a `Format` element specifies only MIME types or only extensions, Uptooda checks files against only that criterion.

### FormatGroup attributes

- `MaxFileSize` — maximum size of files in the group, in bytes.
- `MinFileSize` — minimum size of files in the group, in bytes.
- `UserTypes` — comma-separated list of user types. Wildcards are supported. When omitted, the group applies to all user types. The predefined types are `reg` for any registered user and `anon` for anonymous users.

### Example with conditions

```xml
<SupportedFormats>
    <!-- For all users -->
    <FormatGroup MaxFileSize="5242880">
        <Format MimeType="image/jpeg,image/jpg">*.jpg,*.jpeg</Format>
        <Format MimeType="image/png">*.png</Format>
        <Format MimeType="image/gif">*.gif</Format>
    </FormatGroup>

    <!-- For all authenticated users -->
    <FormatGroup MaxFileSize="52428800" UserTypes="reg">
        <Format MimeType="video/mp4">*.mp4</Format>
        <Format MimeType="video/avi">*.avi</Format>
        <Format MimeType="application/*">*.zip,*.rar</Format>
    </FormatGroup>

    <!-- For premium users only -->
    <FormatGroup MaxFileSize="1000000000" UserTypes="premium">
        <Format MimeType="video/mp4">*.mp4</Format>
        <Format MimeType="video/avi">*.avi</Format>
        <Format MimeType="application/*">*.zip,*.rar</Format>
    </FormatGroup>

</SupportedFormats>
```

### ForbiddenFormats element

Defines forbidden file formats (version ≥ 1.4.4). It uses the same structure as `SupportedFormats`.

---

## Actions element

Contains the sequence of actions needed to upload a file.

### Action element

#### Action types

| Type | Description | Use |
|----|----|----|
| `get` | HTTP GET request | Retrieve tokens or pages |
| `post` | HTTP POST request | Submit data |
| `put` | HTTP PUT / FTP | Upload directly |
| `patch` | HTTP PATCH request | Partially update a resource |
| `delete` | HTTP DELETE request | Delete a resource |
| `head` | HTTP HEAD request | Retrieve headers without the response body |
| `options` | HTTP OPTIONS request | Check available methods (CORS preflight) |
| `login` | POST request for authentication | Sign in |
| `upload` | POST request (multipart/form-data) | Upload files |
| `openurl` | Open a URL | Open a page in the default browser |

### Full list of Action attributes

| Attribute | Required | Description |
|----|----|----|
| `Url` | **Required** | HTTP, HTTPS, or FTP address. It can contain variables. |
| `Type` | **Required** | Request or action type (`get`, `post`, `login`, `upload`, `put`, `openurl`). See [Action types](#action-types) for the full list. |
| `PostParams` | Optional | POST parameters separated by `;` (`param1=value1;param2=value2`) |
| `RegExp` | Optional | PCRE regular expression |
| `AssignVars` | Optional | Variable assignments (`VarName:GroupNum;...`) |
| `OnlyOnce` | Optional | Run only once per session (`0` or `1`) |
| `Referer` | Optional | Referer header |
| `Description` | Optional | Action description to display |
| `CustomHeaders` | Optional | Additional headers (`Header1:Value1;Header2:Value2`) |

### Notes on attributes

**PostParams:**

- Separate parameters with `;`.
- Escape a semicolon as `\;`.
- The special value `%filename%` represents the file contents.
- Variables are supported, as in `file=%filename%;token=$(token)`.

**CustomHeaders (version ≥ 1.3.2.4432):**

- Use the format `Header1:Value1;Header2:Value2`.
- Supply an empty value to remove a default header.
- Variables are supported, as in `Authorization:Bearer $(token)`.

**RegExp:**

- Uses PCRE syntax.
- Capture groups are numbered starting at 0.
- If matching fails, Uptooda logs a warning and retries the request.

### Example action sequence

```xml
<Actions>
    <!-- 1. Retrieve the token -->
    <Action Type="get"
            Url="https://api.example.com/token"
            RegExp='"token":"([^"]+)"'
            AssignVars="token:0"
            OnlyOnce="1"
            Description="Retrieve the authentication token"/>

    <!-- 2. Upload the file -->
    <Action Type="upload"
            Url="https://api.example.com/upload"
            PostParams="file=%filename%;token=$(token)"
            RegExp='"url":"([^"]+)","thumb":"([^"]+)"'
            AssignVars="ImageUrl:0;ThumbUrl:1"
            Description="Upload the file"/>
</Actions>
```

### Child elements of Action

#### Body element (version ≥ 1.4.7)

The `Body` element contains the request body and can include [variables](#variable-system).

#### RegExp element

Additional regular expressions for processing the response:

```xml
<Action ...>
    <RegExp Pattern='"delete_url":"([^"]+)"' AssignVars="DeleteUrl:0" Required="1"/>
    <RegExp Pattern='"edit_url":"([^"]+)"' AssignVars="EditUrl:0" Data="$(CustomData)"/>
</Action>
```

**RegExp attributes:**

- `Pattern` — regular expression, equivalent to the `RegExp` attribute of `Action`.
- `AssignVars` — variable assignments.
- `Required` — raise an error if matching fails (default: 0).
- `Data` — text to search, which can contain variables (defaults to the server response).

#### Call element (version ≥ 1.4.0)

Calls built-in functions:

```xml
<Action ...>
    <Call Function="json" Arg1="data.files[0].url" AssignVars="ImageUrl:0" Required="1"/>
    <Call Function="regexp" Arg1='"url":"([^"]+)"' AssignVars="ImageUrl:0"/>
</Action>
```

**Call attributes:**

- `Function` — function name (`json` or `regexp`).
- `Arg0`, `Arg1`, `Arg2` — function arguments. `Arg0` defaults to the response body.
- `AssignVars` — variable assignments, as in `Action`.
- `Required` — raise an error if the call fails (default: 0).

**The json function:**

- Extracts data from JSON using a JSON Path expression.
- Example paths include `data.url`, `files[0].thumbnail`, and `response.data[0].link`.

**The regexp function:**

- Applies a regular expression to the input data.
- Works like the `RegExp` attribute of `Action`.

---

## Result element

Defines templates for generating links.

```xml
<Result ImageUrlTemplate="$(ImageUrl)"
        ThumbUrlTemplate="$(ThumbUrl)"
        DownloadUrlTemplate="$(ViewUrl)"
        DeleteUrl="$(DeleteUrl)"
        EditUrl="$(EditUrl)"/>
```

### Result attributes

| Attribute | Description |
|-----------------------|------------------------------|
| `ImageUrlTemplate` | Direct link to the file |
| `ThumbUrlTemplate` | Link to the thumbnail |
| `DownloadUrlTemplate` | Link to the viewing page |
| `DeleteUrl` | Link to delete the file |
| `EditUrl` | Link to edit the file |

> ⚠️ **Important**: Provide at least one of `ImageUrlTemplate` and `DownloadUrlTemplate`. Uptooda chooses between them based on the settings and which attributes are present. It prefers the direct link by default. When you use a script through the `Plugin` attribute of `Server`, all attributes still need non-empty values.

---

## Variable system

Variable names can contain letters (A–Z, a–z), digits (0–9), and underscores. Names are case-sensitive. If a name begins with an underscore, Uptooda keeps the variable after each file upload for the entire upload session. Its value can still be overwritten.

### Built-in variables

| Variable | Description | Example |
|----|----|----|
| `_FILENAME` | File name with extension | `photo.jpg` |
| `_FILENAMEWITHOUTEXT` | File name without extension | `photo` |
| `_FILEEXT` | File extension | `jpg` |
| `_FILESIZE` | File size in bytes (version ≥ 1.4.3) | `1048576` |
| `_THUMBWIDTH` | Thumbnail width | `150` |
| `_THUMBHEIGHT` | Thumbnail height | `150` |
| `_THUMBCREATE` | Create a thumbnail (version ≥ 1.4.2) | `0` or `1` |
| `_THUMBADDTEXT` | Add text to the thumbnail (version ≥ 1.4.2) | `0` or `1` |
| `_THUMBUSESERVER` | Use server-generated thumbnails (version ≥ 1.4.2) | `0` or `1` |
| `_RAND16BITS` | Random number generated once per file | `0-65535` |
| `_LOGIN` | User name | `user123` |
| `_PASSWORD` | User password | `secretpass` |
| `_THREADID` | Thread ID (version ≥ 1.3.2) | `1` |
| `_ORIGINALURL` | URL to shorten (only for `urlshortening`) | `https://example.com` |
| `_IMAGEURL` | Direct link to the image to search for (only for `searchbyimage`, version ≥ 1.4.1) | `https://temp.host/img.jpg` |

### Using variables

```xml
<!-- Substitute variables in a URL -->
<Action Url="https://api.example.com/upload?user=$(_LOGIN)&amp;file=$(_FILENAME)"/>

<!-- Substitute variables in parameters -->
<Action PostParams="filename=$(_FILENAME);size=$(_FILESIZE)"/>

<!-- Use variables in result templates -->
<Result ImageUrlTemplate="https://cdn.example.com/$(ImageId).$(_FILEEXT)"/>
```

### Custom variables

```xml
<!-- Define the variable -->
<Action RegExp='"id":(\d+)' AssignVars="ImageId:0"/>

<!-- Use the variable -->
<Action Url="https://api.example.com/info/$(ImageId)"/>
```

### Global variables

Variables whose names start with `_` persist for the entire session:

```xml
<Action RegExp='"session":"([^"]+)"' AssignVars="_session:0" OnlyOnce="1"/>
```

### Variable filters

| Filter | Description | Example |
|----|----|----|
| `urlencode` | URL percent-encoding | `$(_FILENAME|urlencode)` |
| `htmldecode` | Decode HTML entities (version ≥ 1.3.2) | `$(ImageUrl|htmldecode)` |
| `jsonescape` | Escape a string for JSON (version ≥ 1.4.7) | `$(FileName|jsonescape)` |

```xml
<!-- URL encoding -->
<Action Url="https://api.example.com/search?q=$(_FILENAME|urlencode)"/>

<!-- HTML decoding -->
<Result ImageUrlTemplate="$(ImageUrl|htmldecode)"/>
```

### Special values

| Value | Description |
|--------------|---------------------------------------------|
| `%filename%` | File being uploaded. `_FILENAME` contains only its name. |
| `\;` | Escaped semicolon in `PostParams` |

---

## Regular expressions

### Extracting data with RegExp

#### Extract a single value

```xml
<!-- Extract an ID from JSON -->
RegExp='"id":(\d+)'
AssignVars="ImageId:0"

<!-- Extract a URL -->
RegExp='"url":"([^"]+)"'
AssignVars="ImageUrl:0"
```

#### Extract multiple values

```xml
<!-- Extract several values -->
RegExp='"url":"([^"]+)","thumb":"([^"]+)","view":"([^"]+)"'
AssignVars="ImageUrl:0;ThumbUrl:1;ViewUrl:2"
```

#### Work with HTML

```xml
<!-- Extract an HTML attribute -->
RegExp='src="([^"]+)"[^>]+class="image"'
AssignVars="ImageUrl:0"

<!-- Extract text between tags -->
RegExp='&lt;title&gt;([^&lt;]+)&lt;/title&gt;'
AssignVars="Title:0"
```

### Common patterns

| Task | Pattern | Description |
|--------------------|-----------------------|--------------------------|
| Number | `(\d+)` | Any number |
| URL | `(https?://[^\s"']+)` | HTTP or HTTPS link |
| Quoted text | `"([^"]+)"` | Text between double quotes |
| Text between tags | `<tag>([^<]+)</tag>` | Tag contents |
| Optional text | `([^"]*)"` | The text can be empty |

> ⚠️ **Important**: In XML, escape `<` as `&lt;` and `>` as `&gt;` when they appear in patterns.

### RegExp tips

- **Test** expressions on a site such as regex101.com.
- **Use** non-capturing groups `(?:...)` to group expressions without capturing them.
- **Escape** special characters, as in `\.`, `\?`, and `\+`.
- **Use greedy quantifiers** such as `.*` with care.

---

## Complete examples

### Example 1: Simple image host

```xml
<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Servers>
    <Server Name="SimpleHost" Type="image">
        <Actions>
            <Action Type="upload" Url="https://simplehost.com/api/upload" PostParams="image=%filename%">
                <Call Function="json" Arg1="data.url" Arg2="data.delete_hash" AssignVars="ImageUrl:0;DeleteHash:1"/>
            </Action>
        </Actions>
        <Result ImageUrlTemplate="$(ImageUrl)" DeleteUrl="https://simplehost.com/delete/$(DeleteHash)"/>
    </Server>
</Servers>
```

### Example 2: Host with authentication

```xml
<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Servers>
    <Server Name="AuthHost" Type="image" Authorize="1"
            LoginLabel="Username" PasswordLabel="Password">
        <Actions>
            <!-- Sign in -->
            <Action Type="login"
                    Url="https://authhost.com/api/login"
                    PostParams="username=$(_LOGIN);password=$(_PASSWORD)"
                    RegExp='"token":"([^"]+)"'
                    AssignVars="_token:0"
                    OnlyOnce="1"
                    Description="Sign in"/>

            <!-- Upload -->
            <Action Type="upload"
                    Url="https://authhost.com/api/upload"
                    PostParams="file=%filename%;token=$(_token)"
                    CustomHeaders="Authorization:Bearer $(_token)"
                    RegExp='"url":"([^"]+)","thumb":"([^"]+)"'
                    AssignVars="ImageUrl:0;ThumbUrl:1"/>
        </Actions>
        <Result ImageUrlTemplate="$(ImageUrl)" ThumbUrlTemplate="$(ThumbUrl)"/>
    </Server>
</Servers>
```

### Example 3: File host

```xml
<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Servers>
    <Server Name="FileHost" Type="file" FileHost="1" MaxFileSize="104857600">
        <SupportedFormats>
            <FormatGroup>
                <Format MimeType="*/*">*.*</Format>
            </FormatGroup>
        </SupportedFormats>
        <Actions>
            <Action Type="upload"
                    Url="https://filehost.com/upload"
                    PostParams="file=%filename%;public=1"
                    RegExp='"file_url":"([^"]+)","download_url":"([^"]+)"'
                    AssignVars="FileUrl:0;DownloadUrl:1"/>
        </Actions>
        <Result ImageUrlTemplate="$(FileUrl)" DownloadUrlTemplate="$(DownloadUrl)"/>
    </Server>
</Servers>
```

### Example 4: URL shortening

```xml
<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Servers>
    <Server Name="ShortURL" Type="urlshortening">
        <Actions>
            <Action Type="post"
                    Url="https://short.ly/api/shorten"
                    PostParams="url=$(_ORIGINALURL)"
                    RegExp='"short_url":"([^"]+)"'
                    AssignVars="ShortUrl:0"/>
        </Actions>
        <Result DownloadUrlTemplate="$(ShortUrl)"/>
    </Server>
</Servers>
```

---

## Debugging and testing

### Enable debugging

```xml
<Server Name="TestServer" Debug="1">
```

When debugging is enabled, Uptooda shows:

- Outgoing requests
- Incoming responses
- RegExp results
- Variable values

### Test step by step

1. **Create a minimal XML file** with one action.
2. **Set `Debug="1"`**.
3. **Upload a test file**.
4. **Read the log** in the application window.
5. **Fix any errors** and try again.

### Common problems

| Problem | Cause | Solution |
|----|----|----|
| RegExp finds no match | Incorrect regular expression | Test the pattern against sample data |
| Variable is empty | Incorrect capture group number | Check the group numbers in `AssignVars` |
| File failed to upload | Incorrect POST parameters | Check the API documentation |
| Authentication error | Incorrect URL or parameters | Check the authentication flow |

### Debugging tools

- **[RegExr.com](https://regexr.com/)** — test regular expressions. Select **PCRE** from the drop-down menu.
- **Browser DevTools** — inspect browser network traffic.
- **[Fiddler Classic](https://www.telerik.com/fiddler/fiddler-classic)** — inspect network traffic through a proxy.
- **[HTTP Toolkit](https://httptoolkit.com/)** — inspect network traffic through a proxy.
- **[Postman](https://www.postman.com/downloads/)** — test API requests.

### Writing scripts (plugins) {#scripts}

For more advanced host integrations, Uptooda supports scripts written in [Squirrel 3](http://www.squirrel-lang.org/). Versions before 1.3.2 used Squirrel 2.

Save scripts as UTF-8 files with the `.nut` extension.

[Scripting API reference](scripting/index.md)

[Squirrel language documentation](http://www.squirrel-lang.org/doc/squirrel3.html)  
[Squirrel standard library documentation (PDF)](http://www.squirrel-lang.org/doc/sqstdlib3.pdf)

---

## FAQ {#faq}

### General questions

**Q: Where can I find the host's API documentation?** A: Look for an **API**, **Developers**, or **Documentation** section on the host's website.

**Q: How do I find out the request format?** A: Use browser developer tools to inspect requests while uploading through the web interface.

**Q: Can I use one XML file for multiple hosts?** A: Yes. One file can contain multiple `<Server>` elements.

**Q: Does Uptooda support HTTPS?** A: Yes, Uptooda fully supports HTTPS.

### Technical questions

**Q: How do I send a file in a POST request?** A: Use `%filename%` in `PostParams`:

```xml
PostParams="file=%filename%;key=value"
```

**Q: How do I handle cookies?** A: Uptooda automatically saves and passes cookies between requests in the same session.

**Q: Can I change the User-Agent?** A: Yes. Set the `UserAgent` attribute of the `Server` element.

**Q: How do I send additional headers?** A: Use the `CustomHeaders` attribute:

```xml
CustomHeaders="X-API-Key:mykey;Content-Type:application/json"
```

### Regular expression questions

**Q: How do I extract data from JSON?** A: Use `<Call Function="json">` (version ≥ 1.4.0) or RegExp:

```xml
<!-- Using Call -->
<Call Function="json" Arg1="data.url" AssignVars="ImageUrl:0"/>

<!-- Using RegExp -->
RegExp='"url":"([^"]+)"'
```

**Q: How do I handle multiline responses?** A: Use `[\s\S]*?` to capture newlines:

```xml
RegExp='&lt;script&gt;([\s\S]*?)&lt;/script&gt;'
```

**Q: Why does RegExp find no match?** A: Check the following:

- Make sure special characters are escaped correctly.
- Verify that the pattern fits the actual response.
- Try the pattern in a regular expression testing tool.

### Variable questions

**Q: Why does my variable disappear between requests?** A: Use the `_` prefix for global variables:

```xml
AssignVars="_token:0"
```

**Q: How do I use a variable in a URL?** A: Enclose it in `$()`:

```xml
Url="https://api.example.com/user/$(UserId)/upload"
```

**Q: Can I use variables in RegExp?** A: RegExp accepts fixed patterns only.

---

## Conclusion

Writing Uptooda XML files requires an understanding of the target host's API and the basics of HTTP. Follow this guide, test each step, and use debug output to inspect results.

For more help:

- Review existing XML files in the servers folder.
- Use debug mode to analyze requests.
- Consult the host's API documentation.

Good luck adding support for new hosts!
