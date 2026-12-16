# Squirrel Scripting API

Uptooda loads [Squirrel 3](https://www.squirrel-lang.org/) scripts from `Data/Scripts`. Save each script as UTF-8 with a `.nut` extension. For a hosting integration, set the server’s `Plugin` attribute to the script filename without the extension. See [Adding a host](../server.md) for the XML configuration.

The signatures in this reference use `name: type` for parameters and list the return type separately. Strings are UTF-8 unless a function works with another encoding or with binary data. Pass every parameter in the listed Squirrel signature. Each supported overload has its own signature.

| Area | Contents |
| --- | --- |
| [Plugin callbacks](callbacks.md) | Uploads, URL shortening, image search, authentication, albums, localization, and upload filters |
| [Global functions](globals.md) | JSON, files, encoding, hashing, diagnostics, and localization |
| [Network client](network.md) | HTTP and FTP operations through `nm` |
| [Uploads, albums, and settings](tasks.md) | Upload parameters, task wrappers, result URLs, folders, and shared settings |
| [Parsing and regular expressions](parsing.md) | XML, CSS selectors, and PCRE |
| [Processes and browser](desktop.md) | Starting processes and using the embedded browser on Windows |
| [WebServer](webserver.md) | Receiving HTTP callbacks on the loopback interface |
| [Examples](examples.md) | Complete `.nut` scripts |

Scripts have access to `nm: NetworkClient` and [`Sync: ServerSync`](tasks.md#serversync), which inherits the [`ThreadSync` methods](tasks.md#threadsync). Hosting scripts also receive `ServerParams: ServerSettingsStruct`.
The [language reference](https://www.squirrel-lang.org/doc/squirrel3.html) and the [standard library manual](https://www.squirrel-lang.org/doc/sqstdlib3.pdf) describe the facilities supplied by Squirrel itself.
