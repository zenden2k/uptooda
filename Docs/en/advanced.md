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

[Read more about creating XML for hosting service](scripting/index.md)

## Writing scripts (plugins)

For more advanced host integrations, Uptooda supports scripts written in [Squirrel 3](http://www.squirrel-lang.org/). Versions before 1.3.2 used Squirrel 2.

Save scripts as UTF-8 files with the `.nut` extension.

[Scripting API reference](scripting/index.md)

[Squirrel language documentation](http://www.squirrel-lang.org/doc/squirrel3.html)  
[Squirrel standard library documentation (PDF)](http://www.squirrel-lang.org/doc/sqstdlib3.pdf)
