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

    afx_msg void OnClose();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct);
    afx_msg void OnToolClicked(UINT nID);
    afx_msg void OnPaletteClicked(UINT nID);
    afx_msg void OnCurrentColorClicked();
    DECLARE_MESSAGE_MAP()

private:
    void LayoutCanvas();
    void SelectColor(COLORREF color);
    void UpdatePenWidth();

    HICON m_hIcon = nullptr;
    CCanvas m_canvas;
    CSliderCtrl m_widthSlider;
    COLORREF m_color = RGB(0, 0, 0);
    CSize m_minSize;
};
