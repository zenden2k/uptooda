# Uploads, albums, and settings

## CIUUploadParams

Passed to upload, URL shortening, and image search callbacks. Use its setters to supply result URLs.

| Method | Return type | Details |
| --- | --- | --- |
| `CIUUploadParams()` | `CIUUploadParams` | Constructs an instance. |
| `getFolderID()` | `string` |  |
| `getFolder()` | `CFolderItem` |  |
| `setDirectUrl(url: string)` | `void` |  |
| `getDirectUrl()` | `string` | **Since** 1.3.2 |
| `setThumbUrl(url: string)` | `void` |  |
| `getThumbUrl()` | `string` | **Since** 1.3.2 |
| `setViewUrl(url: string)` | `void` |  |
| `getViewUrl()` | `string` | **Since** 1.3.2 |
| `setDeleteUrl(url: string)` | `void` | **Since** 1.3.2 |
| `getDeleteUrl()` | `string` | **Since** 1.3.2 |
| `setEditUrl(url: string)` | `void` | **Since** 1.3.2 |
| `getEditUrl()` | `string` | **Since** 1.3.2 |
| `getServerFileName()` | `string` |  |
| `getTask()` | `UploadTaskUnion` |  |
| `getParam(name: string)` | `string` | Reads an upload parameter such as `THUMBWIDTH`, `THUMBHEIGHT`, `THUMBCREATE`, `THUMBADDTEXT`, or `THUMBUSESERVER`. |

## UploadTaskUnion

Select the appropriate task wrapper for the current task. An empty instance has no task. The getters for specific task kinds return empty wrappers on a type mismatch.

| Method | Return type | Details |
| --- | --- | --- |
| `UploadTaskUnion()` | `UploadTaskUnion` | Constructs an instance. |
| `type()` | `string` |  |
| `getTask()` | `UploadTaskWrapper` |  |
| `getFileTask()` | `FileUploadTaskWrapper` |  |
| `getUrlShorteningTask()` | `UrlShorteningTaskWrapper` |  |

## UploadTaskWrapper

Use `isNull()` before calling methods on a wrapper that may be empty. File and URL shortening wrappers inherit these methods.

| Method | Return type | Details |
| --- | --- | --- |
| `UploadTaskWrapper()` | `UploadTaskWrapper` | Constructs an instance. |
| `role()` | `string` |  |
| `type()` | `string` |  |
| `setRole(role: string)` | `void` |  |
| `getMimeType()` | `string` |  |
| `getDataLength()` | `integer` |  |
| `parentTask()` | `UploadTaskWrapper` | Returns the parent as a wrapper. Check `isNull()` for a task with no parent. |
| `addTempFile(fileName: string)` | `void` |  |
| `addChildTask(child: UploadTaskWrapper)` | `void` | Attaches the supplied task as a child of the current task. |
| `serverName()` | `string` |  |
| `profileName()` | `string` |  |
| `serverProfile()` | `ServerProfile` |  |
| `isNull()` | `bool` |  |
| `setStatusText(status: string)` | `void` |  |
| `uploadResult()` | `UploadResult or null` | Returns the task’s result object, or `null` if it has no result. |

## FileUploadTaskWrapper

Inherits [UploadTaskWrapper](#uploadtaskwrapper).

| Method | Return type | Details |
| --- | --- | --- |
| `FileUploadTaskWrapper()` | `FileUploadTaskWrapper` | Exposes a constructor slot with no native file task. Use the two-argument constructor for a usable task. |
| `FileUploadTaskWrapper(fileName: string, displayName: string)` | `FileUploadTaskWrapper` | Creates a file upload task for the path and display name. |
| `getFileName()` | `string` |  |
| `getFileSize()` | `integer` |  |
| `setFileName(fileName: string)` | `void` |  |
| `getDisplayName()` | `string` |  |
| `setDisplayName(name: string)` | `void` | Sets the file name presented to the host. |
| `originalFileName()` | `string` | Returns the file path before processing or replacement. |
| `isVideo()` | `bool` |  |
| `isImage()` | `bool` |  |

## UrlShorteningTaskWrapper

Inherits [UploadTaskWrapper](#uploadtaskwrapper).

| Method | Return type | Details |
| --- | --- | --- |
| `getUrl()` | `string` |  |
| `setParentUrlType(type: string)` | `void` | Possible values: DirectUrl, DownloadUrl |
| `parentUrlType()` | `string` |  |

## UploadResult

| Method | Return type | Details |
| --- | --- | --- |
| `UploadResult()` | `UploadResult` | Constructs an instance. |
| `getDirectUrl()` | `string` |  |
| `setDirectUrl(basicString: string)` | `void` |  |
| `getDirectUrlShortened()` | `string` |  |
| `setDirectUrlShortened(basicString: string)` | `void` |  |
| `getThumbUrl()` | `string` |  |
| `setThumbUrl(basicString: string)` | `void` |  |
| `getDownloadUrl()` | `string` |  |
| `setDownloadUrl(basicString: string)` | `void` |  |
| `getDownloadUrlShortened()` | `string` |  |
| `setDownloadUrlShortened(basicString: string)` | `void` |  |
| `getServerName()` | `string` |  |
| `setServerName(basicString: string)` | `void` |  |

## CFolderList

| Method | Return type | Details |
| --- | --- | --- |
| `CFolderList()` | `CFolderList` | Constructs an instance. |
| `AddFolder(title: string, summary: string, id: string, parentId: string, accessType: integer)` | `void` |  |
| `AddFolderItem(item: CFolderItem)` | `void` |  |
| `GetCount()` | `integer` | **Since** 1.3.2 |
| `setParentFolder(parent: CFolderItem)` | `void` |  |
| `parentFolder()` | `CFolderItem` |  |

## CFolderItem

| Method | Return type | Details |
| --- | --- | --- |
| `CFolderItem()` | `CFolderItem` | Constructs an instance. |
| `getId()` | `string` |  |
| `getParentId()` | `string` |  |
| `getSummary()` | `string` |  |
| `getTitle()` | `string` |  |
| `setId(str: string)` | `void` |  |
| `setParentId(str: string)` | `void` |  |
| `setSummary(str: string)` | `void` |  |
| `setTitle(str: string)` | `void` |  |
| `getAccessType()` | `integer` |  |
| `setAccessType(type: integer)` | `void` |  |
| `setItemCount(count: integer)` | `void` |  |
| `setViewUrl(str: string)` | `void` |  |
| `getItemCount()` | `integer` |  |

## ServerProfile

An opaque profile value returned by `UploadTaskWrapper.serverProfile()`.

| Method | Return type | Details |
| --- | --- | --- |
| `ServerProfile()` | `ServerProfile` | Constructs an instance. |

## ServerSettingsStruct

Available as `ServerParams` in hosting scripts. Named settings are stored as strings.

| Method | Return type | Details |
| --- | --- | --- |
| `ServerSettingsStruct()` | `ServerSettingsStruct` | Constructs an instance. |
| `setParam(name: string, value: string)` | `void` |  |
| `getParam(name: string)` | `string` | Reads a named setting, including the predefined `Login` and `Password` settings. |

## ThreadSync

`ThreadSync` is the base class that provides the shared string store. Call its methods on the `Sync` object provided by Uptooda or on a `ServerSync` instance. Squirrel exposes the constructor as `ServerSync()`.

| Method | Return type | Details |
| --- | --- | --- |
| `setValue(name: string, value: string)` | `void` | Stores a string under `name`, replacing any previous value. |
| `getValue(name: string)` | `string` | Reads the string stored under `name`. A missing key returns an empty string. |

Workers that share the same `Sync` object see the same values. Each read or write is protected by a mutex.

## ServerSync

Available as `Sync`. Inherits [`ThreadSync`](#threadsync) for sharing string values and adds methods for coordinating authentication for the same host.

| Method | Return type | Details |
| --- | --- | --- |
| `ServerSync()` | `ServerSync` | Constructs an instance. |
| `beginAuth()` | `bool` | Acquires the authentication lock. Raises an error if authentication was attempted and failed. |
| `endAuth()` | `bool` | Releases the authentication lock acquired by `beginAuth()`. |
| `isAuthPerformed()` | `bool` |  |
| `setAuthPerformed(success: bool)` | `void` |  |
| `isAuthPerformedSuccess()` | `bool` |  |
