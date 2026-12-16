# Plugin callbacks

Uptooda calls these functions by name. Implement the callbacks for the capabilities of your host. See the [complete hosting example](examples.md).

## Upload and search

An `OperationResult` is an `integer` status or a `table` with an integer `status` field. For uploads, write result links through the [`CIUUploadParams`](tasks.md#ciuuploadparams) argument.

| Callback | Return type | When to implement it |
| --- | --- | --- |
| `UploadFile(pathToFile: string, params: CIUUploadParams)` | `OperationResult` | File and image hosting. Set the direct or viewing URL and any available thumbnail, deletion, or editing URLs. |
| `ShortenUrl(url: string, params: CIUUploadParams)` | `OperationResult` | URL shortening. Set the shortened URL with `params.setDirectUrl()`. |
| `SearchByImage(pathToFile: string, params: CIUUploadParams)` | `OperationResult` | Reverse image search. |
| `TestConnection()` | `table` | Optional connection test. Return `{ status: integer, message: string }` to report the result. |

`ResultCode` is available to scripts as a table of integer constants.

| Constant | Value | Meaning |
| --- | --- | --- |
| `ResultCode.Success` | `1` | Success |
| `ResultCode.Failure` | `0` | Failure |
| `ResultCode.FatalServerError` | `-1` | Stop uploads to this server |
| `ResultCode.TryAgain` | `-2` | Retry |
| `ResultCode.FatalError` | `-3` | Abort the current task |

## Authentication

| Callback | Return type | Contract |
| --- | --- | --- |
| `Authenticate()` | `OperationResult` | Sign in or authorize the host. A status of `1` marks authorization as successful. |
| `DoLogin()` | `OperationResult` | Legacy sign-in callback used when `Authenticate` is absent. |
| `IsAuthenticated()` | `integer` | Report the current authentication state. Return `1` for authenticated or `0` otherwise. |
| `RefreshToken()` | `OperationResult` | Optional callback to renew an authorization token.<br>**Since** 1.3.3 |
| `DoLogout()` | `OperationResult` | Sign out or clear the saved authorization. |

The host login and password are available as `ServerParams.getParam("Login")` and `ServerParams.getParam("Password")`. See the [OAuth example](examples.md#hosting-and-authentication).

## Albums and settings

| Callback | Return type | Contract |
| --- | --- | --- |
| `GetFolderList(folderList: CFolderList)` | `OperationResult` | Populate the supplied list. Read `folderList.parentFolder()` to identify the parent. |
| `CreateFolder(parent: CFolderItem, folder: CFolderItem)` | `OperationResult` | Create the folder under the supplied parent. Update `folder` with the server ID and other returned fields. |
| `ModifyFolder(folder: CFolderItem)` | `OperationResult` | Apply changes to the given folder. |
| `GetFolderAccessTypeList()` | `array<string>` | Return ordered labels such as `["Private", "Public"]`. Folder access types use integer indices into this list. |
| `GetServerParamList()` | `table` | Map each setting name to a string label or a parameter descriptor. |

A descriptor contains a required `title: string` and may have `type: string` and `required: bool`. Supported types are `text`, `boolean`, `choice`, and `filename`. Text is the default. A choice can supply `items: array<table>` with `id: string` and `label: string` in each item. A filename can supply `directory: bool` to request a directory picker.

```squirrel
function GetServerParamList() {
    return {
        apiToken = "API token",
        notify = { title = "Email notification", type = "boolean" },
        expiration = {
            title = "Expiration",
            type = "choice",
            items = [
                { id = "", label = "Never" },
                { id = "PT15M", label = "15 minutes" }
            ]
        },
        privateKeyPath = { title = "Private key path", type = "filename" }
    };
}
```

## Upload filters

**Since** 1.3.2

Filter callbacks run for upload tasks and their child tasks, such as thumbnails and URL shortening. The reserved argument is currently `0`.

| Callback | Return type | Contract |
| --- | --- | --- |
| `PreUpload(task: UploadTaskUnion, reserved: integer)` | `bool` | Called before uploading. Return `false` to abort the upload. |
| `PostUpload(task: UploadTaskUnion, reserved: integer)` | `bool` | Called after the task uploads, possibly while child tasks are still running. Return `true` for success. |

See the [upload filter example](examples.md#hosting-and-authentication).

## Localization

Use `Translate(key: string, originalText: string): string` for user-visible text. The key starts with the script's filename without `.nut`. The built-in `tr` shorthand is installed after the script loads if the script has not defined its own `tr`.

For example, use `Translate("example.hello_world", "Hello world!")` in `Data/Scripts/example.nut`. In `Data/Scripts/Lang/es.json`, provide:

```json
{
  "example": {
    "hello_world": "¡Hola, mundo!"
  }
}
```
