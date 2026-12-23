#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    const int kToolbarHeightDlu = 34;

    // 창의 최소 크기(대화 상자 단위): 도구 모음이 가려지지 않는 크기
    const int kMinClientWidthDlu = 368;
    const int kMinClientHeightDlu = 120;

    // IDC_PALETTE_FIRST부터 순서대로 대응한다
    const COLORREF kPalette[] = {
        RGB(0, 0, 0),     RGB(127, 127, 127), RGB(237, 28, 36),  RGB(255, 127, 39),
        RGB(255, 242, 0), RGB(34, 177, 76),   RGB(0, 162, 232),  RGB(63, 72, 204),
        RGB(163, 73, 164), RGB(255, 255, 255)
    };
    static_assert(_countof(kPalette) == IDC_PALETTE_LAST - IDC_PALETTE_FIRST + 1,
                  "palette size mismatch");
}

BEGIN_MESSAGE_MAP(CMyPaintDlg, CDialog)
    ON_WM_CLOSE()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_HSCROLL()
    ON_WM_DRAWITEM()
    ON_CONTROL_RANGE(BN_CLICKED, IDC_TOOL_PEN, IDC_TOOL_ELLIPSE, &CMyPaintDlg::OnToolClicked)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_PALETTE_FIRST, IDC_PALETTE_LAST, &CMyPaintDlg::OnPaletteClicked)
    ON_BN_CLICKED(IDC_COLOR_CURRENT, &CMyPaintDlg::OnCurrentColorClicked)
END_MESSAGE_MAP()

CMyPaintDlg::CMyPaintDlg(CWnd* pParent) : CDialog(IDD_MYPAINT_DIALOG, pParent)
{
    m_hIcon = AfxGetApp()->LoadStandardIcon(IDI_APPLICATION);
}

void CMyPaintDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_WIDTH_SLIDER, m_widthSlider);
}

BOOL CMyPaintDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hIcon, FALSE);

    CRect minRect(0, 0, kMinClientWidthDlu, kMinClientHeightDlu);
    MapDialogRect(&minRect);
    ::AdjustWindowRectEx(&minRect, GetStyle(), FALSE, GetExStyle());    // 테두리와 제목 표시줄 포함
    m_minSize = minRect.Size();

    m_canvas.Create(this, IDC_CANVAS);
    LayoutCanvas();

    CheckRadioButton(IDC_TOOL_PEN, IDC_TOOL_ELLIPSE, IDC_TOOL_PEN);
    m_widthSlider.SetRange(1, 30);
    m_widthSlider.SetPos(3);
    UpdatePenWidth();
    SelectColor(RGB(0, 0, 0));

    return TRUE;
}

// Enter와 Esc로 창이 닫히지 않게 한다
void CMyPaintDlg::OnOK()
{
}

void CMyPaintDlg::OnCancel()
{
    m_canvas.CancelDrawing();    // Esc: 그리던 도형 취소
}

void CMyPaintDlg::OnClose()
{
    CDialog::OnCancel();
}

void CMyPaintDlg::LayoutCanvas()
{
    if (m_canvas.GetSafeHwnd() == nullptr)
        return;

    CRect toolbar(0, 0, 0, kToolbarHeightDlu);
    MapDialogRect(&toolbar);    // 대화 상자 단위를 픽셀로 바꾼다 (DPI 대응)

    CRect client;
    GetClientRect(&client);
    client.top = toolbar.bottom;
    m_canvas.MoveWindow(client);
}

void CMyPaintDlg::OnSize(UINT nType, int cx, int cy)
{
    CDialog::OnSize(nType, cx, cy);
    if (nType != SIZE_MINIMIZED)
        LayoutCanvas();
}

void CMyPaintDlg::OnGetMinMaxInfo(MINMAXINFO* lpMMI)
{
    if (m_minSize.cx > 0)
    {
        lpMMI->ptMinTrackSize.x = m_minSize.cx;
        lpMMI->ptMinTrackSize.y = m_minSize.cy;
    }
    CDialog::OnGetMinMaxInfo(lpMMI);
}

void CMyPaintDlg::OnToolClicked(UINT nID)
{
    static_assert(IDC_TOOL_ELLIPSE - IDC_TOOL_PEN == static_cast<int>(DrawTool::Ellipse),
                  "tool id order mismatch");
    m_canvas.SetTool(static_cast<DrawTool>(nID - IDC_TOOL_PEN));
}

void CMyPaintDlg::OnPaletteClicked(UINT nID)
{
    SelectColor(kPalette[nID - IDC_PALETTE_FIRST]);
}

void CMyPaintDlg::OnCurrentColorClicked()
{
    CColorDialog dlg(m_color, CC_FULLOPEN, this);
    if (dlg.DoModal() == IDOK)
        SelectColor(dlg.GetColor());
}

void CMyPaintDlg::SelectColor(COLORREF color)
{
    m_color = color;
    m_canvas.SetColor(color);
    GetDlgItem(IDC_COLOR_CURRENT)->Invalidate();
}

// 색상 버튼은 해당 색으로 직접 칠한다
void CMyPaintDlg::OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct)
{
    COLORREF color;
    if (nIDCtl == IDC_COLOR_CURRENT)
        color = m_color;
    else if (nIDCtl >= IDC_PALETTE_FIRST && nIDCtl <= IDC_PALETTE_LAST)
        color = kPalette[nIDCtl - IDC_PALETTE_FIRST];
    else
    {
        CDialog::OnDrawItem(nIDCtl, lpDrawItemStruct);
        return;
    }

    CDC* pDC = CDC::FromHandle(lpDrawItemStruct->hDC);
    CRect rect(lpDrawItemStruct->rcItem);
    pDC->FillSolidRect(rect, color);
    pDC->Draw3dRect(rect, RGB(80, 80, 80), RGB(80, 80, 80));
}

void CMyPaintDlg::OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
    if (pScrollBar != nullptr && pScrollBar->GetSafeHwnd() == m_widthSlider.GetSafeHwnd())
        UpdatePenWidth();
    CDialog::OnHScroll(nSBCode, nPos, pScrollBar);
}

void CMyPaintDlg::UpdatePenWidth()
{
    const int width = m_widthSlider.GetPos();
    m_canvas.SetPenWidth(width);

    CString text;
    text.Format(_T("굵기: %d"), width);
    SetDlgItemText(IDC_WIDTH_LABEL, text);
}
