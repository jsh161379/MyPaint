#pragma once

#include <deque>
#include <memory>
#include <vector>

// 그림이 바뀌면 부모 창에 알리는 메시지
const UINT WM_APP_CANVAS_CHANGED = WM_APP + 1;

// 그리기 도구
enum class DrawTool { Pen, Eraser, Line, Rectangle, Ellipse };

// 한 번의 그리기 동작. 다시 보기는 이 기록을 순서대로 다시 그린다.
struct Stroke
{
    DrawTool tool;
    COLORREF color;
    int width;
    std::vector<CPoint> points;    // 펜/지우개: 마우스가 지나간 점들, 도형: 시작점과 끝점
};

// 그림을 담고 마우스 입력으로 그리는 영역
class CCanvas : public CWnd
{
public:
    BOOL Create(CWnd* pParent, UINT nID);

    void SetTool(DrawTool tool) { m_tool = tool; }
    void SetColor(COLORREF color) { m_color = color; }
    void SetPenWidth(int width) { m_width = width; }
    void CancelDrawing();

    void NewImage();
    bool LoadImageFile(const CString& path);
    bool SaveImageFile(const CString& path);
    bool IsModified() const { return m_stateId != m_savedId; }

    bool CanUndo() const { return !m_undo.empty(); }
    bool CanRedo() const { return !m_redo.empty(); }
    void Undo();
    void Redo();

    bool CanReplay() const { return !m_strokes.empty(); }
    bool IsReplaying() const { return m_replayImage != nullptr; }
    void StartReplay();
    void StopReplay();

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnCaptureChanged(CWnd* pWnd);
    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnVScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    DECLARE_MESSAGE_MAP()

private:
    // 실행 취소용 사본. id로 저장 시점과 같은 상태인지 구분한다.
    struct Snapshot
    {
        std::unique_ptr<CImage> image;
        int id;
    };

    bool IsFreehand() const { return m_tool == DrawTool::Pen || m_tool == DrawTool::Eraser; }
    void EnsureImageSize(int cx, int cy);
    CSize GetViewSize() const;
    void UpdateScrollBars();
    void ScrollTo(int x, int y);
    void PushUndo();
    void Restore(std::deque<Snapshot>& from, std::deque<Snapshot>& to);
    void ResetHistory();
    void NotifyChanged();
    Stroke MakeStroke(CPoint start) const;
    static void DrawSegment(CDC& dc, const Stroke& stroke, CPoint from, CPoint to);
    static void DrawShape(CDC& dc, const Stroke& stroke, CPoint from, CPoint to);
    void DrawOnImage(CImage& image, const Stroke& stroke, CPoint from, CPoint to) const;
    int CountSteps(const Stroke& stroke) const;
    void ReplayStep();

    std::unique_ptr<CImage> m_image;     // 확정된 그림
    std::deque<Snapshot> m_undo;
    std::deque<Snapshot> m_redo;
    int m_stateId = 0;                   // 현재 그림 상태
    int m_savedId = 0;                   // 마지막으로 저장한 상태
    int m_nextId = 1;
    bool m_autoGrow = true;              // 새 그림은 창을 따라 커지고, 파일은 원래 크기를 유지한다
    bool m_updatingScroll = false;
    CPoint m_scroll;                     // 화면 왼쪽 위에 보이는 그림 좌표

    std::vector<Stroke> m_strokes;       // 현재 그림을 만든 동작들
    std::vector<Stroke> m_redoStrokes;   // 실행 취소한 동작들
    std::unique_ptr<CImage> m_baseImage;   // 파일에서 연 원본. 새 그림이면 없다(흰 바탕)
    std::unique_ptr<CImage> m_replayImage; // 다시 보기 중에만 존재한다
    size_t m_replayStroke = 0;           // 재생 중인 동작
    int m_replayStep = 0;                // 그 동작 안에서의 진행 단계
    int m_stepsPerTick = 1;
    DrawTool m_tool = DrawTool::Pen;
    COLORREF m_color = RGB(0, 0, 0);
    int m_width = 3;
    bool m_drawing = false;
    CPoint m_start;                      // 도형의 시작점 (그림 좌표)
    CPoint m_last;                       // 마지막 마우스 위치 (그림 좌표)
};
