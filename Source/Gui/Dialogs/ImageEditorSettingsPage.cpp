/*

    Uptooda - free application for uploading images/files to the Internet

    Copyright 2007-2025 Sergey Svistunov (zenden2k@gmail.com)

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.

*/

#include "ImageEditorSettingsPage.h"

#include "Core/Settings/WtlGuiSettings.h"
#include "Gui/GuiTools.h"

LRESULT CImageEditorSettingsPage::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    auto settings = ServiceLocator::instance()->settings<WtlGuiSettings>();

    TRC(IDC_ALLOWALTTABINIMAGEEDITOR, "Allow Alt+Tab in the full-screen editor");
    TRC(IDC_ALLOWFULLSCREENEDITORCHECK, "Allow opening existing images in full-screen mode");
    TRC(IDC_CLOSEIMAGEEDITORONCOPY, "Close the window after completing screenshot actions");
    TRC(IDC_SHOWMAGNIFIER, "Show magnifier");
    TRC(IDC_MAGNIFIERFOLLOWCURSOR, "Magnifier follows the cursor");
    TRC(IDC_DISABLESHADOWS, "Disable shadows");

    GuiTools::SetCheck(m_hWnd, IDC_ALLOWALTTABINIMAGEEDITOR, settings->ImageEditorSettings.AllowAltTab);
    GuiTools::SetCheck(m_hWnd, IDC_ALLOWFULLSCREENEDITORCHECK, settings->ImageEditorSettings.AllowEditingInFullscreen);
    GuiTools::SetCheck(m_hWnd, IDC_CLOSEIMAGEEDITORONCOPY,
                       settings->ImageEditorSettings.CloseWindowAfterActionInFullScreen);
    GuiTools::SetCheck(m_hWnd, IDC_SHOWMAGNIFIER, settings->ImageEditorSettings.ShowMagnifier);

    GuiTools::SetCheck(m_hWnd, IDC_MAGNIFIERFOLLOWCURSOR, settings->ImageEditorSettings.MagnifierFollowsCursor);
    GetDlgItem(IDC_MAGNIFIERFOLLOWCURSOR).EnableWindow(settings->ImageEditorSettings.ShowMagnifier);
    GuiTools::SetCheck(m_hWnd, IDC_DISABLESHADOWS, settings->ImageEditorSettings.DisableShadows);
    return 1; // Let the system set the focus
}

LRESULT CImageEditorSettingsPage::onShowMagnifier(WORD, WORD, HWND, BOOL&) {
    GetDlgItem(IDC_MAGNIFIERFOLLOWCURSOR).EnableWindow(GuiTools::GetCheck(m_hWnd, IDC_SHOWMAGNIFIER));
    return 0;
}

bool CImageEditorSettingsPage::apply() {
    auto settings = ServiceLocator::instance()->settings<WtlGuiSettings>();

    settings->ImageEditorSettings.AllowAltTab = GuiTools::GetCheck(m_hWnd, IDC_ALLOWALTTABINIMAGEEDITOR);
    settings->ImageEditorSettings.AllowEditingInFullscreen = GuiTools::GetCheck(m_hWnd, IDC_ALLOWFULLSCREENEDITORCHECK);
    settings->ImageEditorSettings.CloseWindowAfterActionInFullScreen
        = GuiTools::GetCheck(m_hWnd, IDC_CLOSEIMAGEEDITORONCOPY);
    settings->ImageEditorSettings.ShowMagnifier = GuiTools::GetCheck(m_hWnd, IDC_SHOWMAGNIFIER);
    settings->ImageEditorSettings.MagnifierFollowsCursor = GuiTools::GetCheck(m_hWnd, IDC_MAGNIFIERFOLLOWCURSOR);
    settings->ImageEditorSettings.DisableShadows = GuiTools::GetCheck(m_hWnd, IDC_DISABLESHADOWS);

    return true;
}
