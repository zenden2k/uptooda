# WebServer

**Since** 1.3.3

`WebServer` is a local HTTP server for scripts that need to receive a callback, such as a browser redirect during OAuth authorization. It binds to `127.0.0.1`.

| Method | Return type | Details |
| --- | --- | --- |
| `WebServer()` | `WebServer` | Creates a server instance. |
| `bind(port: integer)` | `integer` | Binds to the requested port. Pass `0` to let the OS choose a free port. Returns the actual port, or `0` on failure. |
| `start()` | `void` | Starts accepting requests after a successful `bind()`. Blocks the calling script until the server stops. |
| `stop()` | `void` | Stops the server. |
| `port()` | `integer` | Returns the configured port. When you call `bind(0)`, use its return value for the assigned port. |
| `resource(path: string, method: string, callback: function(request: table): table, context: any)` | `void` | Registers a handler for a path regular expression and an HTTP method such as `GET`. Pass `null` for the unused `context` parameter. |

## Request and response

The callback receives one table:

| Field | Type | Details |
| --- | --- | --- |
| `method` | `string` | HTTP method. |
| `path` | `string` | Request path. |
| `queryString` | `string` | Raw query string. |
| `httpVersion` | `string` | HTTP version from the request. |
| `queryParams` | `table` | Parsed query parameters with string keys and values. |

Return a table with `responseBody: string` and an optional `stopDelay: integer` in milliseconds. A positive `stopDelay` schedules shutdown and gives the server time to send the response. A value of `0` keeps the server running. Successful handlers send HTTP `200 OK` with `Content-Type: text/html; charset=utf-8`.

## Example

```squirrel
local server = WebServer();
server.resource("^/callback$", "GET", function(request) {
    return {
        responseBody = "<p>Callback received.</p>",
        stopDelay = 500
    };
}, null);

local port = server.bind(0);
if (port == 0) {
    throw "Could not bind the callback server";
}

if (ShellOpenUrl("http://127.0.0.1:" + port + "/callback")) {
    server.start();
} else {
    server.stop();
}
```
