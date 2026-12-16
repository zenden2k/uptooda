# Advanced

## Command-line options

Run the application from the command line as follows:

`"Uptooda.exe" [options] file1 file2 ... folder1 folder2 ...`

Supported options:

- `/func=addimages` — open the Add Images dialog.
- `/func=addfiles` — open the Add Files dialog.
- `/func=fullscreenshot` — capture the entire screen.
- `/func=windowscreenshot` — capture the active window.
- `/func=windowhandlescreenshot` — select and capture any window, including a child window.
- `/func=topwindowscreenshot` — select and capture a top-level window (version ≥ 1.4.0).
- `/func=freeformscreenshot` — capture a freeform screen region.
- `/func=screenshotdlg` — open the screenshot dialog.
- `/func=downloadimages` — open the image downloader dialog.
- `/func=addfolder` — open the Add Folder dialog.
- `/func=fromclipboard`, `/func=paste` — paste from the clipboard.
- `/func=settings` — open Settings.
- `/func=reuploadimages` — open the image reupload dialog.
- `/func=shortenurl` — open the URL shortening dialog.
- `/func=mediainfo` — choose a media file and view its technical information.
- `/func=importvideo` — choose a video file to extract frames from.
- `/func=screenrecordingdlg` — open the screen recording dialog.
- `/func=screenrecording` — start screen recording.
- `/quickshot` — capture a rectangular region.
- `/quick` and `/noquick` — enable or disable quick upload mode, which skips wizard pages.
- `/importvideo` — extract frames from the first video file on the command line (version ≥ 1.4.4).
- `/mediainfo` — display technical information for the first video file on the command line.
- `/imageeditor` — open a file in the image editor (version ≥ 1.3.1.4276).
- `/fromcontextmenu` — use the server configured for uploads from the File Explorer context menu.
- `/imagesonly` — add image files only.
- `/serverprofile=<ServerProfileId>` — upload with the settings profile identified by `ServerProfileId`. Find this attribute in the `ServerProfiles` element of `settings.xml`. A profile includes the server name, user name, remote folder or album, image processing profile, thumbnail settings, and other options. This command-line option is intended for custom context menu entries.
- `/tray` — start minimized when the tray icon is enabled.
- `/uninstall` — remove all Uptooda entries from the Windows registry.
- `/debuglog` — show the error log at startup (version ≥ 1.3.2).
- `/serverschecker` — launch the tool for checking whether hosts work (version ≥ 1.4.0).
- `/log_dir=<FOLDER>` — log to files in an existing folder and disable output to stderr (version ≥ 1.4.7).

## Adding and editing hosts {#servers}

Uptooda has no built-in editor for the host list. It reads `servers.xml` from the `Data` subfolder of the installation or from the current user's `%appdata%\Uptooda` folder. Uptooda opens this file read-only, and the next update overwrites edits. Add your own hosts in XML files with the same structure under `Data\Servers\` in the portable version, or `%appdata%\Uptooda\Servers\` in the installed version.

The file follows the [XML standard](https://en.wikipedia.org/wiki/XML) and must be saved in UTF-8.

Use the following structure for **servers.xml**:

```xml
<?xml version="1.0" encoding="utf-8" standalone="yes"?>
<Servers>
  <Server>
      ...
  </Server>
  <Server>
      ...
  </Server>
  ...
</Servers>
```

Uptooda sorts hosts alphabetically, regardless of their order in this file.

Each `<Server>` element has this structure:

```xml
<Server Name="server_name" [attributes] >
  <SupportedFormats>
    ...
  </SupportedFormats> 
  <Actions>
    <Action [attributes] />
    <Action [attributes] />
    ...
  </Actions>
  <Result ImageUrlTemplate="..." ThumbUrlTemplate="..." DownloadUrlTemplate="..."/>
</Server>
```

The `<Server>` element accepts these optional attributes:

`Authorize` — controls whether the host supports accounts.  
Use *0* (default) for no authentication, *1* when authentication is supported, or *2* when it is required.

`FileHost` — specifies whether the host accepts any type of file, including images.  
Use *0* (default) for an image host (equivalent to `Type="image"`) or *1* for a file host (equivalent to `Type="file"`).

`Type` — host type (version ≥ 1.2.8). If set, Uptooda ignores `FileHost`.  
Use *image* (default) for an image host, *file* for a file host (also specify `FileHost="1"`), or *urlshortening* for a URL shortening service (use `<Server2>` in place of `<Server>`).  
Use *searchbyimage* for a reverse image search service.

`Types` - (ver ≥ 1.3.2 )  
Space-separated list of types, for example `file image urlshortening`.

`NeedPassword` — specifies whether authentication requires a password (version ≥ 1.2.9 build 4186). This attribute is needed for hosts that authenticate through OAuth 2.0.  
Use *1* (default) to require a password, or *0* to disable the password field.

`Debug` — enables testing and troubleshooting for the host. A value of *1* displays the requests sent and data received during uploads.

`MaxFileSize` — maximum file size the host accepts, in bytes. The default is 0, meaning unlimited.

`MinVersion` — minimum Uptooda version supported by this host (version ≥ 1.3.1). Set it when you use features absent from earlier versions. Use the format `x.x.x` or `x.x.x.xxxx` and use the `<Server3>` element in place of `<Server>`.

`Plugin` — file name of the upload plugin without the `.nut` extension. Place a `.nut` script in `Data\Scripts`. When this attribute has a value, Uptooda ignores the `<Actions>` element and the script handles all communication with the host. You can still supply `Actions` for compatibility with versions earlier than 1.2.5.  
[More about writing plugins](#scripts)

`Engine` — name of a built-in upload engine (version ≥ 1.3.2 build 4551). Leave it empty to use the standard engine. Another possible value is `MegaNz`.

`SupportsFolders` — indicates that the upload script supports albums. Use it with `Plugin`.

`WebsiteUrl` — website address (version ≥ 1.4.1).

`RegistrationUrl` — address where users can create an account on the host.

`LoginLabel` — label shown in front of the login field (version ≥ 1.3.2.4616), such as "E-mail" or "Login". Long labels are truncated.

`PasswordLabel` — label shown in front of the password field (version ≥ 1.3.2.4616), such as "Password" or "API Key". Long labels are truncated.

`UserAgent` --- (ver ≥ 1.3.2.4432 ) --- custom http header "User-Agent"

`MaxThreads` — limit on concurrent connections (threads) to this host (version ≥ 1.3.2). Some hosts rate-limit or block parallel requests. Setting `MaxThreads=1` also preserves the order of images in an album. The default allows any number of threads.

`DefaultForTypes` - (ver ≥ 1.3.3 )  
Space-separated list of types, for example `file image`, for which this host is the default. When several hosts in `servers.xml` set `DefaultForTypes` for the same type, the last one in the file becomes the default.

`UploadToTempServer` — specifies whether to upload an image to a temporary host (version ≥ 1.4.1). It applies to reverse image search services and is useful when the service cannot search by an uploaded file.

### SupportedFormats element {#servers_supported_formats}

Optional element, supported since version 1.4.1. It must contain `FormatGroup` child elements.

Optional attributes of `FormatGroup`:

- *MaxFileSize* — maximum file size in the group, in bytes.
- *Authorized* — a value of 1 applies this group of formats only to authenticated users.

`FormatGroup` contains `Format` child elements:

```xml
<Format MimeType="image/jpeg">*.jpg,*.jpeg</Format>
```

The `MimeType` attribute lists allowed MIME types, separated by commas. The element text lists file extensions, also separated by commas. Both lists accept wildcards. When a `Format` specifies only MIME types or only extensions, Uptooda checks files against only that criterion.

### Actions element {#servers_actions}

The attribute-free `<Actions>` element contains `Action` child elements. Each represents one action, usually a request to the server. Uptooda executes requests in the order in which they appear in the file, from top to bottom.

```xml
<Action Type="get" Url="http://example.com/" RegExp="id(\d+)" AssignVars="VariableName:0"
    [additional attributes]/>
```

Each `<Action>` element accepts the following attributes:

`Url` — required. Supply an HTTP, HTTPS, or FTP address. It can contain [variables](#vars).

`Type` — the type of request or other action.  
Supported values:

- *get* — HTTP GET request.
- *post* — HTTP POST request.
- *login* — POST request used only for authentication.
- *upload* — multipart/form-data POST request, the usual method for file uploads.
- *put* — upload a file with HTTP PUT or FTP. Only some hosts support this method.
- *openurl* — open the URL in the default application (version ≥ 1.4.1).

`PostParams` — semicolon-separated parameters to send in a POST request (`Type=post` or `Type=upload`).  
Use the format `ParameterName1=Value1;ParameterName2=Value2;...`  
Uptooda substitutes variables in the values before sending the request. The special value `%filename%` inserts the contents of the uploaded file. The `_FILENAME` variable contains the file name. Escape literal semicolons in values as `\;`.

`RegExp` — a [PCRE](http://www.php.ru/manual/reference.pcre.pattern.syntax.html) regular expression. It extracts links, identifiers, or other information from the response text, often an HTML page. If matching fails, Uptooda logs a warning and retries the request.

`AssignVars` — names the variables to create and maps them to regular expression capture groups. Use the format `VariableName:GroupNumber;...`. A capture group is the portion in parentheses. Group numbering starts at 0. Variable names can contain letters, digits, and underscores. See [Variables in servers.xml](#vars).

`OnlyOnce` — set to *1* to run the request only once per upload session, typically for signing in to the host. A value of *0* runs it for every file.

`Referer` — optional address of the page from which the request originated. Use it if the host restricts requests originating on other sites. Uptooda uses the preceding URL by default.

`Description` — optional description of the current action to show in the application window.

`CustomHeaders` — semicolon-separated additional header fields (version ≥ 1.3.2.4432). Use the format `HeaderName1:Value1;HeaderName2:Value2;...`  
To remove default field, pass an empty value.

Child elements (version ≥ 1.3.2)  
`RegExp`

```xml
<Action Type="upload" Url="http://imgur.com/api/upload.xml" PostParams="image=%filename%;key=2dd16e2e19119996855ae9312b7a1305;" RegExp='&lt;original_image&gt;(.*?)&lt;\/original_image&gt;([\s\S]*?)&lt;small_thumbnail&gt;(.*?)&lt;\/small_thumbnail&gt;' AssignVars="Image:0;Thumb:2">
    <RegExp Pattern="&lt;delete_page&gt;(.*?)&lt;\/delete_page&gt;" AssignVars="DeleteUrl:0;"/>
</Action>
```

- `Pattern` — equivalent to the `RegExp` attribute on `Action`.
- `AssignVars` — equivalent to the `AssignVars` attribute on `Action`.
- `Required` — raise an error if matching fails (default: 0).
- `Data` — text to search, which can contain variables (defaults to the server response).

`Call` — function call (version ≥ 1.4.0).

```xml
<Call Function="json" Arg1="files[0].url" AssignVars="DownloadUrl:0;"/>
```

- `Function` — function name. Currently, only *json* and *regexp* are available. See the [JSON path syntax examples](https://open-source-parsers.github.io/jsoncpp-docs/doxygen/class_json_1_1_path.html).
- `Arg[n]` (`Arg0`, `Arg1`, `Arg2`) — arguments, which can contain variables. `Arg0` defaults to the response body.
- `AssignVars` — equivalent to the `AssignVars` attribute on `Action`.
- `Required` — raise an error if the function fails (default: 0).



### Result element {#servers_result}

A typical `Result` element:

```xml
<Result ImageUrlTemplate="$(Image)" ThumbUrlTemplate="$(Thumb)" DownloadUrlTemplate="$(View)"/>
```

Attributes of `Result`:

- `ImageUrlTemplate` — template for the direct link to the image or file.
- `ThumbUrlTemplate` — template for the direct link to the thumbnail. If omitted, Uptooda generates its own thumbnails even when server thumbnails are enabled. Uptooda can generate thumbnails only when `ImageUrlTemplate` is set and non-empty.
- `DownloadUrlTemplate` — template for a link to a page for viewing, downloading, or a similar action.
- `DeleteUrl` — link for deleting the file (version ≥ 1.3.2).
- `EditUrl` — link for editing the file (version ≥ 1.3.2).

Each attribute can contain [variables](#vars).

Provide at least one of `ImageUrlTemplate` and `DownloadUrlTemplate`. Uptooda chooses between them based on the settings and which attributes are present. It prefers the direct link by default. When you use a script through the `Plugin` attribute of `Server`, all attributes still need non-empty values.

<a id="vars"></a>

### Variables in strings and attributes

Variables available to attributes on `Action` and `Result` are either defined in `AssignVars` or built into Uptooda.

Variable names can contain letters (A–Z, a–z), digits (0–9), and underscores. Names are case-sensitive. If a name begins with an underscore, Uptooda keeps the variable after each file upload for the entire upload session. Its value can still be overwritten.

Built-in variables:

- `_FILENAME` — uploaded file name, without the path.
- `_FILENAMEWITHOUTEXT` — uploaded file name without the extension.
- `_FILEEXT` — file extension.
- `_THUMBWIDTH` — thumbnail width.
- `_THUMBHEIGHT` — thumbnail height.
- `_THUMBCREATE` — create a thumbnail (0 or 1, version ≥ 1.4.2).
- `_THUMBADDTEXT` — add text to the thumbnail (0 or 1, version ≥ 1.4.2).
- `_THUMBUSESERVER` — use server-generated thumbnails (0 or 1, version ≥ 1.4.2).
- `_RAND16BITS` — random number from 0 to 65535, generated once per uploaded file.
- `_THREADID` — ID of the current thread (version > 1.3.2).
- `_LOGIN` — user name, set if authentication is enabled in the settings.
- `_PASSWORD` — user password.
- `_ORIGINALURL` — URL to shorten, only for URL shortening hosts.
- `_IMAGEURL` — direct link to the image to search for, which may be on a temporary image host (version > 1.4.1). It applies only to a `Server` element with `Type="searchbyimage"`.

Use syntax such as `$(VariableName)` to insert values into string parameters. You can substitute any number of variables. Undefined variables produce an empty string.

Example:

```xml
<Server Name="slil.ru" FileHost="1">
        <Actions>
             <Action Type="upload" Url="http://zalil.ru/upload/" PostParams="file=%filename%;submit=Send" 
        RegExp="http://slil.ru/(\d*)" AssignVars="File:0"/>
        </Actions>
        <Result DownloadUrlTemplate="http://slil.ru/$(File)"/>
</Server>
```

`AssignVars="File:0"` creates the variable `File` and assigns it the number from the first capture group, for example `File=12345`. Substituting it into `DownloadUrlTemplate="http://slil.ru/$(File)"` yields `http://slil.ru/12345`, which Uptooda shows in the application window.

**Transforming variables with filters (version ≥ 1.2.9)**

Filters transform a variable when its value is substituted. For example, use `$(Variable|FilterName)`.

Available filters:

`urlencode` — percent-encoding. Example: `Url="http://example.com?filename=$(_FILENAME|urlencode)"`  
`htmldecode` - (version ≥ 1.3.2) decode HTML entities

<a id="scripts"></a>

## Writing scripts (plugins)

For more advanced host integrations, Uptooda supports scripts written in [Squirrel 3](http://www.squirrel-lang.org/). Versions before 1.3.2 used Squirrel 2.

Save scripts as UTF-8 files with the `.nut` extension.

[Scripting API reference](scripting/index.md)

[Squirrel language documentation](http://www.squirrel-lang.org/doc/squirrel3.html)  
[Squirrel standard library documentation (PDF)](http://www.squirrel-lang.org/doc/sqstdlib3.pdf)
