#ifndef IU_CORE_SETTINGS_WTLSETTINGS_H
#define IU_CORE_SETTINGS_WTLSETTINGS_H

#pragma once

#include "3rdpart/GdiPlusH.h"
#include "CommonGuiSettings.h"
#include "Core/Images/Utils.h"
#include "Core/SearchByImage.h"
#include "Func/WinUtils.h"
#include "Gui/Models/HotkeyList.h"
#include "atlheaders.h"

#define TRAY_SCREENSHOT_UPLOAD 0
#define TRAY_SCREENSHOT_CLIPBOARD 1
#define TRAY_SCREENSHOT_SHOWWIZARD 2
#define TRAY_SCREENSHOT_ADDTOWIZARD 3
#define TRAY_SCREENSHOT_OPENINEDITOR 4

namespace ImageEditor {
class OptionCollection;
}

class CFloatingWindow;

struct ImageReuploaderSettingsStruct {
    bool PasteHtmlOnCtrlV;
};

struct ImageEditorSettingsStruct {
    std::shared_ptr<ImageEditor::OptionCollection> Options;
    int OptionsPanelMode = 0;
    Gdiplus::Color ForegroundColor, BackgroundColor;
    // Used to seed per-tool options when reading older settings files.
    Gdiplus::Color TextColor;
    int PenSize;
    int RoundingRadius;
    float BlurRadius;
    LOGFONT Font;
    bool AllowAltTab;
    bool ShowMagnifier = true;
    bool MagnifierFollowsCursor = false;
    bool DisableShadows = false;
    bool AllowEditingInFullscreen;
    bool FillTextBackground = false;
    bool InvertSelection = false;
    bool DrawBorder = true;
    int ArrowType;
    int SpeechBalloonShape = 0;
    bool CloseWindowAfterActionInFullScreen = false; // Close after copying or searching

    void bindCanvasSettings(SettingsNode& node);
};

struct TrayIconSettingsStruct {
    CString LeftDoubleClickCommandStr, LeftClickCommandStr, RightClickCommandStr, MiddleClickCommandStr;
    int TrayScreenshotAction;
    bool DontLaunchCopy;
};

struct ScreenshotSettingsStruct {
    int Format;
    int Quality, Delay;
    int WindowHidingDelay;
    bool ShowForeground;
    bool CopyToClipboard;
    COLORREF BrushColor;
    CString FilenameTemplate;
    CString Folder;
    bool RemoveCorners;
    bool AddShadow;
    bool RemoveBackground;
    bool OpenInEditor; // only from screenshot dlg
    bool UseOldRegionScreenshotMethod;
    bool CaptureCursor;
    int MonitorMode;
};

inline std::string myToString(const CHotkeyList& value) {
    return IuCoreUtils::WstringToUtf8((LPCTSTR)value.toString());
}

inline void myFromString(const std::string& text, CHotkeyList& value) {
    value.deserialize(IuCoreUtils::Utf8ToWstring(text).c_str());
}

/* LOGFONT serialization support */
inline std::string myToString(const LOGFONT& value) {
    CString res;
    WinUtils::FontToString(&value, res);
    return IuCoreUtils::WstringToUtf8((LPCTSTR)res);
}

inline void myFromString(const std::string& text, LOGFONT& value) {
    CString wide_text = IuCoreUtils::Utf8ToWstring(text).c_str();
    LOGFONT font;
    WinUtils::StringToFont(wide_text, &font);
    value = font;
}

template <>
inline std::string myToString(const Gdiplus::Color& value) {
    char buffer[30];
    sprintf(buffer, "rgba(%d,%d,%d,%1.4f)", (int)value.GetR(), (int)value.GetG(), (int)value.GetB(),
            (float)(value.GetA() / 255.0));
    return buffer;
}

template <>
inline void myFromString(const std::string& text, Gdiplus::Color& value) {
    value = ImageUtils::StringToColor(text);
}

inline void ImageEditorSettingsStruct::bindCanvasSettings(SettingsNode& node) {
    node["ForegroundColor"].bind(ForegroundColor);
    node["BackgroundColor"].bind(BackgroundColor);
    node["OptionsPanelMode"].bind(OptionsPanelMode);
}

class WtlGuiSettings : public CommonGuiSettings {
public:
    WtlGuiSettings();
    ~WtlGuiSettings() override;

    void setFloatWnd(CFloatingWindow* floatWnd);
    ImageEditorSettingsStruct ImageEditorSettings;

    bool RememberImageServer;
    bool RememberFileServer;
    ScreenshotSettingsStruct ScreenshotSettings;
    ImageReuploaderSettingsStruct ImageReuploaderSettings;
    TrayIconSettingsStruct TrayIconSettings;
    CString ImageEditorPath;

    bool ExplorerContextMenu;
    bool ExplorerContextMenu_changed;
    bool ExplorerVideoContextMenu;
    bool DropVideoFilesToTheList;
    bool ConfirmOnExit;
    bool AutomaticallyCheckUpdates;
    bool EnableToastNotifications;
    enum TrayResult { trJustURL, trLastCodeType };
    int TrayResult;
    bool AutoCopyToClipboard;
    bool WatchClipboard;
    bool ParseSubDirs;
    bool ExplorerCascadedMenu;
    bool CheckFileTypesBeforeUpload;
    bool ShowPreviewForVideoFiles;

    CHotkeyList Hotkeys;
    bool Hotkeys_changed;

    bool QuickUpload;
    bool UseTxtTemplate;
    bool GroupByFilename;

    bool SendToContextMenu;
    bool SendToContextMenu_changed;

    std::string testFileName, testUrl;


    CString getServerName();
    CString getQuickServerName();
    CString getFileServerName();
    CString getSettingsFileName() const;

    static CString getShellExtensionFileName();

    void ApplyRegSettingsRightNow();
    void Uninstall();

    ServerSettingsStruct& ServerByName(CString name);
    ServerSettingsStruct& ServerByUtf8Name(const std::string& name);
    void FindDataFolder();
    void fixInvalidServers();

protected:
    void EnableAutostartup(bool enable);
    bool LoadConvertProfiles(SimpleXmlNode root);
    bool LoadConvertProfile(const CString& name, SimpleXmlNode profileNode);
    bool SaveConvertProfiles(SimpleXmlNode root);
    void BindConvertProfile(SettingsNode& mgr, ImageConvertingParams& params);

    bool PostLoadSettings(SimpleXml& xml) override;
    bool PostSaveSettings(SimpleXml& xml) override;
    void RegisterShellExtension(bool Register);

    void PostLoadServerProfile(ServerProfile& profile) override;

    void BindToManager();
    void disableWindowsPrintScreenKeyInterception();

private:
    TCHAR m_Directory[MAX_PATH];
    CFloatingWindow* floatWnd_;
};
#endif
