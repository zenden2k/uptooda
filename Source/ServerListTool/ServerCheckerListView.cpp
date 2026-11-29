#include "ServerCheckerListView.h"

#include <algorithm>
#include <numeric>
#include <strsafe.h>

#include "Core/Utils/CoreUtils.h"
#include "Core/i18n/Translator.h"
#include "ServersCheckerModel.h"

namespace ServersListTool {

CServerCheckerListView::CServerCheckerListView(ServersCheckerModel* model) : model_(model){
    using namespace std::placeholders;
    model_->setOnRowChangedCallback([this](auto index) {
        onRowChanged(index);
    });
}

void CServerCheckerListView::Init() {
    SetItemCount(static_cast<int>(model_->getCount()));

    AddColumn(_T("N"), 0);
    AddColumn(_T("Server"), 1);
    AddColumn(TR("Account"), 2, -1, LVCF_FMT | LVCF_WIDTH | LVCF_TEXT | LVCF_SUBITEM, LVCFMT_CENTER);
    AddColumn(_T("Status"), 3);
    AddColumn(_T("Direct URL"), 4);
    AddColumn(_T("Thumb URL"), 5);
    AddColumn(_T("View URL"), 6);
    AddColumn(_T("Time"), 7);

    CClientDC dc(m_hWnd);
    int dpiX = dc.GetDeviceCaps(LOGPIXELSX);
    constexpr int COLUMN_WIDTHS[] = { 32, 130, 130, 95, 160, 160, 160, 40 };
    constexpr int TOTAL_COLUMN_WIDTH = std::accumulate(std::begin(COLUMN_WIDTHS), std::end(COLUMN_WIDTHS), 0);
    CRect clientRect;
    GetClientRect(&clientRect);
    const int availableWidth = clientRect.Width() - GetSystemMetrics(SM_CXVSCROLL);
    for (int column = 0; column < std::size(COLUMN_WIDTHS); ++column) {
        const int preferredWidth = MulDiv(COLUMN_WIDTHS[column], dpiX, USER_DEFAULT_SCREEN_DPI);
        SetColumnWidth(column, std::min(preferredWidth, availableWidth * COLUMN_WIDTHS[column] / TOTAL_COLUMN_WIDTH));
    }
}

LRESULT CServerCheckerListView::OnGetDispInfo(int idCtrl, LPNMHDR pnmh, BOOL& bHandled) {
    auto* pDispInfo = reinterpret_cast<LV_DISPINFO*>(pnmh);
    LV_ITEM* pItem = &pDispInfo->item;

    if (pItem->mask & LVIF_TEXT)  {
        std::string str = model_->getItemText(pItem->iItem, pItem->iSubItem);
        std::wstring wstr = IuCoreUtils::Utf8ToWstring(str);
        StringCchCopy(pItem->pszText, pItem->cchTextMax, wstr.c_str());
    }

    return 0;
}

LRESULT CServerCheckerListView::OnListViewNMCustomDraw(int idCtrl, LPNMHDR pnmh, BOOL& bHandled)
{
    auto* lplvcd = reinterpret_cast<LPNMLVCUSTOMDRAW>(pnmh);

    switch (lplvcd->nmcd.dwDrawStage) {
    case CDDS_PREPAINT:
        return CDRF_NOTIFYITEMDRAW;

    case CDDS_ITEMPREPAINT:
    {
        auto color = model_->getItemColor(lplvcd->nmcd.dwItemSpec);

        if (color) {
            lplvcd->clrTextBk = color;
            return CDRF_NEWFONT;
        }
    }
    break;
    case CDDS_SUBITEM | CDDS_ITEMPREPAINT:
        lplvcd->clrText = RGB(255, 0, 0);
        return CDRF_NEWFONT;
    }
    return 0;
}

void CServerCheckerListView::onRowChanged(size_t index) {
    PostMessage(LVM_REDRAWITEMS, index, static_cast<LPARAM>(index));
}
}
