#pragma once

#include "Canvas.h"

class CMyPaintDlg : public CDialog
{
public:
    explicit CMyPaintDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_MYPAINT_DIALOG };
#endif

protected:
    void DoDataExchange(CDataExchange* pDX) override;

    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;
    BOOL PreTranslateMessage(MSG* pMsg) override;

    afx_msg void OnClose();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct);
    afx_msg void OnToolClicked(UINT nID);
    afx_msg void OnPaletteClicked(UINT nID);
    afx_msg void OnCurrentColorClicked();
    afx_msg void OnFileNew();
    afx_msg void OnFileOpen();
    afx_msg void OnFileSave();
    afx_msg void OnFileSaveAs();
    afx_msg void OnEditUndo();
    afx_msg void OnEditRedo();
    afx_msg void OnViewReplay();
    afx_msg void OnInitMenuPopup(CMenu* pPopupMenu, UINT nIndex, BOOL bSysMenu);
    afx_msg LRESULT OnCanvasChanged(WPARAM wParam, LPARAM lParam);
    DECLARE_MESSAGE_MAP()

private:
    void LayoutCanvas();
    void SelectColor(COLORREF color);
    void UpdatePenWidth();
    void UpdateTitle();
    bool ConfirmSave();    // 계속 진행해도 되면 true
    bool SaveDocument(bool askPath);

    HICON m_hIcon = nullptr;
    CCanvas m_canvas;
    CSliderCtrl m_widthSlider;
    COLORREF m_color = RGB(0, 0, 0);
    CSize m_minSize;
    HACCEL m_hAccel = nullptr;
    CString m_path;        // 열었거나 저장한 파일. 새 그림이면 비어 있다
};
