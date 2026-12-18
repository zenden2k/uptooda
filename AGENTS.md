# Uptooda development instructions

## Project overview

- Uptooda is a C++20 application for uploading images, screenshots, and other files to multiple file-hosting services.
- It can capture screenshots, record screen video, and edit images using its integrated image editor.
- The UI stack consists of Qt 5 (qimageuploader project) and a legacy WTL UI (GUI project), the minimum supported Windows version is Windows 7 SP1.
- All C++ source code is located under `Source/`.
- Dependencies are managed with Conan 2. The main recipe is `Source/conanfile.py`.
- The project is configured and built with CMake.

## Formatting

- Format all new or modified C/C++ code according to `Source/.clang-format`.
- When practical, run `clang-format` on each modified C/C++ source or header file before considering a change complete.
- You are explicitly allowed to run `clang-format` on an entire C/C++ source or header file that you modify, even when this reformats lines outside the immediate functional change.
- Avoid unrelated formatting changes only in files that are otherwise untouched by the task.
- All the comments in the code should be in English language. If you come across Russian comments while performing your task, 
  translate them into English.1

## Naming conventions

Apply these conventions to new code. Do not rename existing legacy symbols solely to make them conform.

| Symbol kind | Convention                                       |
| --- |--------------------------------------------------|
| Classes and structs | `UpperCamelCase`                                 |
| Concepts | `all_lower`                                      |
| Enums | `UpperCamelCase_UnderscoreTolerant`              |
| Unions | `UpperCamelCase_UnderscoreTolerant`              |
| Template parameters | `UpperCamelCase`                                 |
| Parameters | `lowerCamelCase`                                 |
| Local variables | `lowerCamelCase`                                 |
| Global variables | `UpperCamelCase_UnderscoreTolerant`              |
| Lambdas | `lowerCamelCase`                                 |
| Global functions | `UpperCamelCase_UnderscoreTolerant`              |
| Class and struct methods | `lowerCamelCase`                                 |
| Class and struct fields | `lowerCamelCase_`   (should end with underscore) |
| Class and struct public fields | `UpperCamelCase_UnderscoreTolerant`              |
| Union members | `UpperCamelCase_UnderscoreTolerant`              |
| Enumerators | `ALL_UPPER`                                      |
| Other constants | `ALL_UPPER`                                      |
| Global constants | `ALL_UPPER`                                      |
| Namespaces | `UpperCamelCase_UnderscoreTolerant`              |
| Typedefs | `UpperCamelCase_UnderscoreTolerant`              |
| Macros | `ALL_UPPER`                                      |
| Properties | `UpperCamelCase`                                 |
| Events | `UpperCamelCase`                                 |

`UnderscoreTolerant` means that underscores are permitted where needed while the named segments otherwise follow the stated casing style.

## Squirrel Scripting API

- When changing an export to Squirrel, its parameters, or its return values, update the [Squirrel API documentation](Docs/en/scripting/index.md) in the same change.
- Mark public bindings with a Javadoc-style `/** @squirrel ExportedName */` comment next to the registration. Use the actual Squirrel name, including aliases and the class name for methods.
- Document parameter and return types as seen from Squirrel. For raw VM functions, `Sqrat::Object`, and other generic wrappers, read the implementation and its consumers to identify the accepted types, returned variants, table fields, array elements, and callback signatures.

## Adding a hosting service

- Read the [server configuration guide](Docs/ru/server.md) and the [Scripting API reference](Docs/en/scripting/index.md) before implementing unfamiliar request or response handling.
- Inspect similar entries in `Data/servers.xml` and similar plugins in `Data/Scripts/`. Preserve the existing XML style and line endings.
- If the user provides a ShareX `.sxcu` file, use it as the source of truth for the request method, endpoint, parameters, body type, response fields, result URL, and deletion URL. Do not expose credentials or tokens from private configurations.
- Add the service to `Data/servers.xml`. Set `Name`, `WebsiteUrl`, the supported `Type` or `Types`, `FileHost`, `Plugin`, `MaxFileSize`, authorization fields, supported formats, storage time, and result templates only when supported by the service or established by its documentation/configuration. Do not invent limits or authentication requirements.
- Prefer declarative `<Actions>` for straightforward multipart or form-based uploads supported by the default engine. Use a Squirrel plugin in `Data/Scripts/<plugin-name>.nut` when the service needs raw binary uploads, custom HTTP methods or headers, multi-step requests, non-trivial JSON parsing, or other custom behavior.
- In a Squirrel upload plugin, use the task display name for the remote filename, URL-encode query parameters, check both the network call and HTTP response code, validate required JSON fields before accessing them, log actionable errors with the hosting name, populate the appropriate direct/view/delete URLs, and return `ResultCode.Success` or `ResultCode.Failure`.
- Keep the `Plugin` value in `servers.xml` identical to the `.nut` filename without the extension. Use lower-case domain-based names where practical, for example `example.com` and `Data/Scripts/example.com.nut`.
- Add a favicon as `Data/Favicons/<lower-case Server Name>.ico`. If that file name cannot match the server name, the icon loader also falls back to the lower-case plugin name. Prefer the official site icon and include common ICO sizes such as 16, 32, 48, and 256 pixels.
- Treat uploading a test file as an external side effect. Do it only when necessary, use harmless temporary content, and remove the uploaded object afterward when the service supports deletion.
- Validate `Data/servers.xml` against `Data/servers.xsd`, check the `.nut` syntax using available project tooling, and inspect the final diff.
- When working from WSL, do not launch Windows executables or builds unless the user explicitly asks. Report any checks that were intentionally skipped.
- Do not modify fixtures such as `Source/Tests/TestData/servers.xml` unless the change specifically requires a fixture or test update.

## Localization

You can update .pot file and .po files using WSL in directory Lang with script "generate_pot.sh".
The script "generate_mo.sh" generates .mo files.
Squirrel scripts are localized differently: using JSON files in the "Data/Scripts/Lang" directory.
Use CString/TCHAR* <-> std::string(utf-8) conversion macros from CommonDefs.h in Windows-specific code.

## CMake configuration and build

- Run MSVC builds (`cmake --build`) outside the Codex sandbox. In the shell tool, set `sandbox_permissions` to `require_escalated`. The sandbox causes MSVC PDB writes through `mspdbsrv.exe` to fail with `C1902` when `/FS` is active.
- Use `Build/Build-VS2022-CLion-Static-Debug` as the build directory for the documented Debug configuration.
- Configure from the repository root with:

```powershell
cmake -S Source -B Build/Build-VS2022-CLion-Static-Debug `
  -G "Visual Studio 17 2022" `
  "-DCMAKE_BUILD_TYPE=Debug" `
  "-DCMAKE_CONFIGURATION_TYPES=Debug" `
  "-DCMAKE_PROJECT_TOP_LEVEL_INCLUDES=conan_provider.cmake" `
  "-DCONAN_HOST_PROFILE=d:/Develop/uptooda-legacy/uptooda/Conan/Profiles/windows_vs2022_x64_debug" `
  "-DIU_BUILD_QIMAGEUPLOADER=Off" `
  "-DIU_BUILD_WTLIMAGEUPLOADER=On" `
  "-DIU_ENABLE_ASAN=On" `
  "-DCONAN_BUILD_PROFILE=default"
```

- Keep each complete `-D<name>=<value>` argument quoted when invoking CMake from PowerShell. In particular, an unquoted `-DCMAKE_PROJECT_TOP_LEVEL_INCLUDES=conan_provider.cmake` may be split incorrectly, preventing the Conan provider from loading and causing misleading missing-package errors such as a missing `Boost::program_options`.
- CMake configure must be able to read the user's Conan 2 configuration and package cache under `%USERPROFILE%\.conan2`. A denied-access error for that directory is an execution-environment restriction rather than a project configuration error.
- Conan warnings about deprecated Conan 1.x recipe properties are currently non-fatal. Qt messages about missing optional wrapper packages such as `WrapOpenXR`, `ODBC`, `WrapPNG`, and similar packages are also non-fatal when Qt reports that it is using a bundled or alternative implementation and configure finishes successfully.
- Treat configure as successful only when it ends with both `Configuring done` and `Generating done` and reports that build files were written to the expected build directory.

- Build the Debug configuration with:

```powershell
cmake --build Build/Build-VS2022-CLion-Static-Debug --config Debug
```
