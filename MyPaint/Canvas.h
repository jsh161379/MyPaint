#pragma once

// 그리기 도구
enum class DrawTool { Pen, Eraser, Line, Rectangle, Ellipse };

// 그림을 담고 마우스 입력으로 그리는 영역
class CCanvas : public CWnd
{
public:
    BOOL Create(CWnd* pParent, UINT nID);

    void SetTool(DrawTool tool) { m_tool = tool; }
    void SetColor(COLORREF color) { m_color = color; }
    void SetPenWidth(int width) { m_width = width; }
    void CancelDrawing();

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnCaptureChanged(CWnd* pWnd);
    DECLARE_MESSAGE_MAP()

private:
    bool IsFreehand() const { return m_tool == DrawTool::Pen || m_tool == DrawTool::Eraser; }
    void EnsureImageSize(int cx, int cy);
    void DrawStroke(CPoint from, CPoint to);
    void DrawShape(CDC& dc, CPoint from, CPoint to) const;

    CImage m_image;                      // 확정된 그림
    DrawTool m_tool = DrawTool::Pen;
    COLORREF m_color = RGB(0, 0, 0);
    int m_width = 3;
    bool m_drawing = false;
    CPoint m_start;                      // 도형의 시작점
    CPoint m_last;                       // 마지막 마우스 위치
};
