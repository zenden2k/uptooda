# Processes and browser

## Process

**Since** 1.3.2

| Method | Return type | Details |
| --- | --- | --- |
| `Process()` | `Process` | Constructs an instance. |
| `Process(executable: string)` | `Process` | Sets the executable when constructing the instance. |
| `Process(executable: string, findInPath: bool)` | `Process` | Resolves the executable through the search path when `findInPath` is true. |
| `setProgram(program: string)` | `void` |  |
| `setArguments(arguments: array<string>)` | `void` | Arguments are read as strings when the process starts. |
| `findExecutableInPath(executable: string)` | `string` |  |
| `launchInShell(command: string)` | `bool` | Launches a shell-based command. |
| `readOutput()` | `string` |  |
| `setCaptureOutput(read: bool)` | `void` |  |
| `waitForExit()` | `integer` | Wait indefinitely for the associated process to exit. |
| `setHidden(hidden: bool)` | `void` | If set to true, process window is hidden (Windows only) |
| `start()` | `bool` |  |

## CWebBrowser

**Since** 1.3.1.4270

Available on Windows. The browser callbacks receive one event table. The `context` value is stored for compatibility but is currently unused when invoking the function. Bind the desired environment to the closure directly if needed.

| Method | Return type | Details |
| --- | --- | --- |
| `CWebBrowser()` | `CWebBrowser` | Constructs an instance. |
| `navigateToUrl(url: string)` | `bool` |  |
| `showModal()` | `bool` | Show the web browser window and wait until it is closed. |
| `setTitle(title: string)` | `void` |  |
| `exec()` | `bool` | Mostly the same as showModal but the window may be hidden and does not block parent window. |
| `show()` | `void` |  |
| `hide()` | `void` |  |
| `close()` | `void` | Close the window. After call to this function, showModal() or exec() stops execution and returns true. |
| `url()` | `string` | Returns current url. |
| `title()` | `string` | Returns current page title or url if title is empty. |
| `getDocumentContents()` | `string` | Returns current page contents. |
| `setHtml(html: string)` | `bool` |  |
| `runJavaScript(code: string)` | `string` | Runs JavaScript and returns the result as JSON text when available. |
| `addTrustedSite(domain: string)` | `void` |  |
| `getMajorVersion()` | `integer` |  |
| `callJavaScriptFunction(name: string, arguments: any)` | `string` | Compatibility stub. The current backend ignores both arguments and returns an empty string. Use `runJavaScript` to evaluate JavaScript. |
| `setOnUrlChangedCallback(callback: function(event: table): void, context: any)` | `void` | Receives `{ url: string, browser: CWebBrowser }` when the URL changes. |
| `setOnLoadFinishedCallback(callback: function(event: table): void, context: any)` | `void` | Receives `{ url: string, browser: CWebBrowser }` when loading finishes. |
| `setOnNavigateErrorCallback(callback: function(event: table): void, context: any)` | `void` | Receives `{ url: string, statusCode: integer, browser: CWebBrowser }` on a navigation error. |
