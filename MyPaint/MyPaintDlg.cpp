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
    const TCHAR* const kOpenFilter =
        _T("그림 파일 (*.png;*.jpg;*.jpeg;*.bmp)|*.png;*.jpg;*.jpeg;*.bmp|모든 파일 (*.*)|*.*||");
    const TCHAR* const kSaveFilter =
        _T("PNG (*.png)|*.png|JPEG (*.jpg;*.jpeg)|*.jpg;*.jpeg|BMP (*.bmp)|*.bmp||");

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
    ON_COMMAND(ID_FILE_NEW, &CMyPaintDlg::OnFileNew)
    ON_COMMAND(ID_FILE_OPEN, &CMyPaintDlg::OnFileOpen)
    ON_COMMAND(ID_FILE_SAVE, &CMyPaintDlg::OnFileSave)
    ON_COMMAND(ID_FILE_SAVE_AS, &CMyPaintDlg::OnFileSaveAs)
    ON_COMMAND(ID_APP_EXIT, &CMyPaintDlg::OnClose)
    ON_COMMAND(ID_EDIT_UNDO, &CMyPaintDlg::OnEditUndo)
    ON_COMMAND(ID_EDIT_REDO, &CMyPaintDlg::OnEditRedo)
    ON_COMMAND(ID_VIEW_REPLAY, &CMyPaintDlg::OnViewReplay)
    ON_WM_INITMENUPOPUP()
    ON_MESSAGE(WM_APP_CANVAS_CHANGED, &CMyPaintDlg::OnCanvasChanged)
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
    ::AdjustWindowRectEx(&minRect, GetStyle(), TRUE, GetExStyle());    // 테두리와 제목 표시줄 포함
    m_minSize = minRect.Size();

    m_canvas.Create(this, IDC_CANVAS);
    LayoutCanvas();

    CheckRadioButton(IDC_TOOL_PEN, IDC_TOOL_ELLIPSE, IDC_TOOL_PEN);
    m_widthSlider.SetRange(1, 30);
    m_widthSlider.SetPos(3);
    UpdatePenWidth();
    SelectColor(RGB(0, 0, 0));
    m_hAccel = ::LoadAccelerators(AfxGetResourceHandle(), MAKEINTRESOURCE(IDR_ACCEL));
    UpdateTitle();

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
    if (ConfirmSave())
        CDialog::OnCancel();
}

// 단축키(Ctrl+S 등)를 처리한다
BOOL CMyPaintDlg::PreTranslateMessage(MSG* pMsg)
{
    if (m_hAccel != nullptr && ::TranslateAccelerator(m_hWnd, m_hAccel, pMsg))
        return TRUE;
    return CDialog::PreTranslateMessage(pMsg);
}

void CMyPaintDlg::OnFileNew()
{
    if (!ConfirmSave())
        return;
    m_path.Empty();
    m_canvas.NewImage();
}

void CMyPaintDlg::OnFileOpen()
{
    m_canvas.CancelDrawing();
    if (!ConfirmSave())
        return;

    CFileDialog dlg(TRUE, nullptr, nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY, kOpenFilter, this);
    if (dlg.DoModal() != IDOK)
        return;

    const CString previous = m_path;
    m_path = dlg.GetPathName();
    if (!m_canvas.LoadImageFile(m_path))
    {
        m_path = previous;
        AfxMessageBox(_T("그림 파일을 열 수 없습니다."), MB_ICONWARNING);
    }
}

void CMyPaintDlg::OnFileSave()
{
    SaveDocument(m_path.IsEmpty());
}

void CMyPaintDlg::OnFileSaveAs()
{
    SaveDocument(true);
}

bool CMyPaintDlg::SaveDocument(bool askPath)
{
    m_canvas.CancelDrawing();
    CString path = m_path;
    const CString currentExt = path.Mid(path.ReverseFind(_T('.')) + 1).MakeLower();
    if (currentExt != _T("png") && currentExt != _T("jpg") && currentExt != _T("jpeg") && currentExt != _T("bmp"))
        askPath = true;    // 지원하지 않는 형식으로 연 파일

    if (askPath)
    {
        CFileDialog dlg(FALSE, _T("png"), _T("제목 없음"), OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY,
                        kSaveFilter, this);
        if (dlg.DoModal() != IDOK)
            return false;
        path = dlg.GetPathName();
    }

    if (!m_canvas.SaveImageFile(path))
    {
        AfxMessageBox(_T("저장하지 못했습니다. 파일 이름과 저장 위치를 확인해 주세요."), MB_ICONWARNING);
        return false;
    }
    m_path = path;
    UpdateTitle();
    return true;
}

bool CMyPaintDlg::ConfirmSave()
{
    if (!m_canvas.IsModified())
        return true;

    const int answer = AfxMessageBox(_T("변경 내용을 저장하시겠습니까?"), MB_YESNOCANCEL | MB_ICONQUESTION);
    if (answer == IDYES)
        return SaveDocument(m_path.IsEmpty());
    return answer == IDNO;
}

void CMyPaintDlg::OnEditUndo()
{
    m_canvas.Undo();
}

void CMyPaintDlg::OnEditRedo()
{
    m_canvas.Redo();
}

// F5: 다시 보기 시작, 재생 중이면 중지
void CMyPaintDlg::OnViewReplay()
{
    if (m_canvas.IsReplaying())
        m_canvas.StopReplay();
    else
        m_canvas.StartReplay();
}

void CMyPaintDlg::OnInitMenuPopup(CMenu* pPopupMenu, UINT nIndex, BOOL bSysMenu)
{
    CDialog::OnInitMenuPopup(pPopupMenu, nIndex, bSysMenu);
    if (bSysMenu)
        return;
    pPopupMenu->EnableMenuItem(ID_EDIT_UNDO, m_canvas.CanUndo() ? MF_ENABLED : MF_GRAYED);
    pPopupMenu->EnableMenuItem(ID_EDIT_REDO, m_canvas.CanRedo() ? MF_ENABLED : MF_GRAYED);
    pPopupMenu->EnableMenuItem(ID_VIEW_REPLAY, m_canvas.CanReplay() ? MF_ENABLED : MF_GRAYED);
}

LRESULT CMyPaintDlg::OnCanvasChanged(WPARAM /*wParam*/, LPARAM /*lParam*/)
{
    UpdateTitle();
    return 0;
}

// 제목: *파일이름 - MyPaint (*는 저장하지 않은 변경)
void CMyPaintDlg::UpdateTitle()
{
    const CString name = m_path.IsEmpty() ? CString(_T("제목 없음")) : m_path.Mid(m_path.ReverseFind(_T('\\')) + 1);
    CString title;
    title.Format(_T("%s%s - MyPaint"), m_canvas.IsModified() ? _T("*") : _T(""), name.GetString());
    SetWindowText(title);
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
