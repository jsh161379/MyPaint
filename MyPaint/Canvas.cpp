#include "pch.h"
#include "Canvas.h"

#include <cmath>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    const COLORREF kBackground = RGB(255, 255, 255);
    const size_t kMaxHistory = 30;
    const size_t kMaxHistoryBytes = 256 * 1024 * 1024;
    const int kScrollLine = 30;
    const UINT_PTR kReplayTimer = 1;
    const UINT kReplayIntervalMs = 15;
    const int kReplayMaxTicks = 600;    // 그림이 복잡하면 속도를 높여 약 10초 안에 끝낸다
    const int kShapeSteps = 20;         // 도형 하나가 커지는 과정을 나누는 단계 수

    // 흰 바탕의 24비트 그림을 만든다. 실패하면 nullptr
    std::unique_ptr<CImage> CreateBlankImage(int width, int height)
    {
        std::unique_ptr<CImage> image(new CImage);
        if (!image->Create(width, height, 24))
            return nullptr;

        CDC* pDC = CDC::FromHandle(image->GetDC());
        pDC->FillSolidRect(0, 0, width, height, kBackground);
        image->ReleaseDC();
        return image;
    }

    std::unique_ptr<CImage> CloneImage(const CImage& source)
    {
        std::unique_ptr<CImage> copy = CreateBlankImage(source.GetWidth(), source.GetHeight());
        if (copy)
        {
            source.BitBlt(copy->GetDC(), 0, 0, SRCCOPY);
            copy->ReleaseDC();
        }
        return copy;
    }
}

BEGIN_MESSAGE_MAP(CCanvas, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_LBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_CAPTURECHANGED()
    ON_WM_HSCROLL()
    ON_WM_VSCROLL()
    ON_WM_MOUSEWHEEL()
    ON_WM_TIMER()
END_MESSAGE_MAP()

BOOL CCanvas::Create(CWnd* pParent, UINT nID)
{
    const CString className = AfxRegisterWndClass(0, ::LoadCursor(nullptr, IDC_CROSS));
    return CWnd::CreateEx(WS_EX_CLIENTEDGE, className, _T(""), WS_CHILD | WS_VISIBLE,
                          CRect(0, 0, 0, 0), pParent, nID);
}

// 창이 커지면 그림도 넓힌다. 작아질 때는 줄이지 않아 그림이 잘려 사라지지 않는다.
void CCanvas::EnsureImageSize(int cx, int cy)
{
    const int oldW = m_image ? m_image->GetWidth() : 0;
    const int oldH = m_image ? m_image->GetHeight() : 0;
    if (cx <= oldW && cy <= oldH)
        return;

    std::unique_ptr<CImage> bigger = CreateBlankImage(max(cx, oldW), max(cy, oldH));
    if (!bigger)
        return;

    if (m_image)
    {
        m_image->BitBlt(bigger->GetDC(), 0, 0, SRCCOPY);
        bigger->ReleaseDC();
    }
    m_image = std::move(bigger);
}

// 스크롤바를 뺀 영역이 아니라 스크롤바를 포함한 전체 표시 영역의 크기
CSize CCanvas::GetViewSize() const
{
    CRect client;
    GetClientRect(&client);
    CSize view = client.Size();
    if (GetStyle() & WS_VSCROLL)
        view.cx += ::GetSystemMetrics(SM_CXVSCROLL);
    if (GetStyle() & WS_HSCROLL)
        view.cy += ::GetSystemMetrics(SM_CYHSCROLL);
    return view;
}

// 그림이 화면보다 클 때만 스크롤바를 보여준다.
void CCanvas::UpdateScrollBars()
{
    if (!m_image || m_updatingScroll)
        return;
    m_updatingScroll = true;    // ShowScrollBar가 다시 OnSize를 부른다

    const CSize view = GetViewSize();
    const int width = m_image->GetWidth();
    const int height = m_image->GetHeight();
    bool needH = width > view.cx;
    bool needV = height > view.cy;
    if (needH && !needV)
        needV = height > view.cy - ::GetSystemMetrics(SM_CYHSCROLL);
    if (needV && !needH)
        needH = width > view.cx - ::GetSystemMetrics(SM_CXVSCROLL);

    ShowScrollBar(SB_HORZ, needH);
    ShowScrollBar(SB_VERT, needV);

    CRect client;
    GetClientRect(&client);
    m_scroll.x = max(0, min(m_scroll.x, width - client.Width()));
    m_scroll.y = max(0, min(m_scroll.y, height - client.Height()));

    SCROLLINFO info = { sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS };
    info.nMax = width - 1;
    info.nPage = client.Width();
    info.nPos = m_scroll.x;
    if (needH)
        SetScrollInfo(SB_HORZ, &info);
    info.nMax = height - 1;
    info.nPage = client.Height();
    info.nPos = m_scroll.y;
    if (needV)
        SetScrollInfo(SB_VERT, &info);

    m_updatingScroll = false;
}

void CCanvas::ScrollTo(int x, int y)
{
    CRect client;
    GetClientRect(&client);
    m_scroll.x = max(0, min(x, m_image->GetWidth() - client.Width()));
    m_scroll.y = max(0, min(y, m_image->GetHeight() - client.Height()));
    SetScrollPos(SB_HORZ, m_scroll.x);
    SetScrollPos(SB_VERT, m_scroll.y);
    Invalidate(FALSE);
}

void CCanvas::OnHScroll(UINT nSBCode, UINT /*nPos*/, CScrollBar* /*pScrollBar*/)
{
    CRect client;
    GetClientRect(&client);
    SCROLLINFO info = { sizeof(SCROLLINFO), SIF_TRACKPOS };
    GetScrollInfo(SB_HORZ, &info, SIF_TRACKPOS);

    int x = m_scroll.x;
    switch (nSBCode)
    {
    case SB_LINELEFT:   x -= kScrollLine; break;
    case SB_LINERIGHT:  x += kScrollLine; break;
    case SB_PAGELEFT:   x -= client.Width(); break;
    case SB_PAGERIGHT:  x += client.Width(); break;
    case SB_THUMBTRACK: x = info.nTrackPos; break;
    default: return;
    }
    ScrollTo(x, m_scroll.y);
}

void CCanvas::OnVScroll(UINT nSBCode, UINT /*nPos*/, CScrollBar* /*pScrollBar*/)
{
    CRect client;
    GetClientRect(&client);
    SCROLLINFO info = { sizeof(SCROLLINFO), SIF_TRACKPOS };
    GetScrollInfo(SB_VERT, &info, SIF_TRACKPOS);

    int y = m_scroll.y;
    switch (nSBCode)
    {
    case SB_LINEUP:     y -= kScrollLine; break;
    case SB_LINEDOWN:   y += kScrollLine; break;
    case SB_PAGEUP:     y -= client.Height(); break;
    case SB_PAGEDOWN:   y += client.Height(); break;
    case SB_THUMBTRACK: y = info.nTrackPos; break;
    default: return;
    }
    ScrollTo(m_scroll.x, y);
}

BOOL CCanvas::OnMouseWheel(UINT /*nFlags*/, short zDelta, CPoint /*pt*/)
{
    if (m_image && !m_drawing)
        ScrollTo(m_scroll.x, m_scroll.y - zDelta / WHEEL_DELTA * kScrollLine * 3);
    return TRUE;
}

// 바꾸기 직전의 그림을 보관한다.
void CCanvas::PushUndo()
{
    if (!m_image)
        return;

    std::unique_ptr<CImage> copy = CloneImage(*m_image);
    if (copy)
        m_undo.push_back({ std::move(copy), m_stateId });
    else
        m_undo.clear();    // 사본을 만들 수 없으면 이전 기록도 순서가 맞지 않는다

    // 큰 그림에서 메모리를 과하게 쓰지 않도록 개수를 제한한다
    const size_t bytes = static_cast<size_t>(m_image->GetWidth()) * m_image->GetHeight() * 3;
    const size_t limit = max(static_cast<size_t>(1), min(kMaxHistory, kMaxHistoryBytes / bytes));
    while (m_undo.size() > limit)
        m_undo.pop_front();

    m_redo.clear();
    m_redoStrokes.clear();
    m_stateId = m_nextId++;
}

void CCanvas::Restore(std::deque<Snapshot>& from, std::deque<Snapshot>& to)
{
    CancelDrawing();
    if (from.empty())
        return;

    to.push_back({ std::move(m_image), m_stateId });
    m_image = std::move(from.back().image);
    m_stateId = from.back().id;
    from.pop_back();

    if (m_autoGrow)
    {
        const CSize view = GetViewSize();
        EnsureImageSize(view.cx, view.cy);
    }
    UpdateScrollBars();
    Invalidate(FALSE);
    NotifyChanged();
}

void CCanvas::Undo()
{
    if (!CanUndo())
        return;
    Restore(m_undo, m_redo);    // 진행 중인 작업을 먼저 멈춘다
    if (!m_strokes.empty())
    {
        m_redoStrokes.push_back(std::move(m_strokes.back()));
        m_strokes.pop_back();
    }
}

void CCanvas::Redo()
{
    if (!CanRedo())
        return;
    Restore(m_redo, m_undo);
    if (!m_redoStrokes.empty())
    {
        m_strokes.push_back(std::move(m_redoStrokes.back()));
        m_redoStrokes.pop_back();
    }
}

void CCanvas::ResetHistory()
{
    m_undo.clear();
    m_redo.clear();
    m_strokes.clear();
    m_redoStrokes.clear();
    m_baseImage.reset();
    m_stateId = m_savedId = m_nextId++;
    m_scroll = CPoint(0, 0);
}

void CCanvas::NotifyChanged()
{
    GetParent()->SendMessage(WM_APP_CANVAS_CHANGED);
}

void CCanvas::NewImage()
{
    CancelDrawing();
    m_image.reset();
    m_autoGrow = true;
    ResetHistory();

    const CSize view = GetViewSize();
    EnsureImageSize(view.cx, view.cy);
    UpdateScrollBars();
    Invalidate(FALSE);
    NotifyChanged();
}

// PNG, JPG, BMP를 읽는다. 투명한 부분은 흰색이 된다.
bool CCanvas::LoadImageFile(const CString& path)
{
    CancelDrawing();

    Gdiplus::Bitmap source(path);
    if (source.GetLastStatus() != Gdiplus::Ok)
        return false;

    const int width = static_cast<int>(source.GetWidth());
    const int height = static_cast<int>(source.GetHeight());
    std::unique_ptr<CImage> image = CreateBlankImage(width, height);
    if (!image)
        return false;

    Gdiplus::Status status;
    {
        Gdiplus::Graphics graphics(image->GetDC());
        status = graphics.DrawImage(&source, 0, 0, width, height);    // 크기를 지정해 DPI 확대를 막는다
    }
    image->ReleaseDC();
    if (status != Gdiplus::Ok)
        return false;

    m_image = std::move(image);
    m_autoGrow = false;
    ResetHistory();
    m_baseImage = CloneImage(*m_image);    // 다시 보기의 시작 화면
    UpdateScrollBars();
    Invalidate(FALSE);
    NotifyChanged();
    return true;
}

// 확장자에 맞는 형식으로 저장한다.
bool CCanvas::SaveImageFile(const CString& path)
{
    CancelDrawing();
    if (!m_image || FAILED(m_image->Save(path)))
        return false;

    m_savedId = m_stateId;
    NotifyChanged();
    return true;
}

Stroke CCanvas::MakeStroke(CPoint start) const
{
    return Stroke{ m_tool, m_color, m_width, { start } };
}

// 펜과 지우개: 직전 위치와 현재 위치를 잇는다. 그릴 때와 다시 볼 때 같이 사용한다.
void CCanvas::DrawSegment(CDC& dc, const Stroke& stroke, CPoint from, CPoint to)
{
    const bool eraser = stroke.tool == DrawTool::Eraser;
    const COLORREF color = eraser ? kBackground : stroke.color;
    const int width = eraser ? stroke.width * 3 : stroke.width;

    CPen pen(PS_SOLID, width, color);    // 굵은 펜은 끝이 둥글게 그려진다
    CPen* pOldPen = dc.SelectObject(&pen);
    dc.MoveTo(from);
    dc.LineTo(to);
    if (width == 1)
        dc.SetPixel(to, color);          // LineTo는 끝점을 그리지 않는다
    dc.SelectObject(pOldPen);
}

// 선, 사각형, 타원: 미리보기, 확정, 다시 보기에 같은 함수를 사용한다.
void CCanvas::DrawShape(CDC& dc, const Stroke& stroke, CPoint from, CPoint to)
{
    LOGBRUSH brush = { BS_SOLID, stroke.color, 0 };
    CPen pen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_MITER, stroke.width, &brush);
    CPen* pOldPen = dc.SelectObject(&pen);
    CGdiObject* pOldBrush = dc.SelectStockObject(NULL_BRUSH);

    CRect rect(from, to);
    rect.NormalizeRect();

    switch (stroke.tool)
    {
    case DrawTool::Line:
        dc.MoveTo(from);
        dc.LineTo(to);
        break;
    case DrawTool::Rectangle:
        dc.Rectangle(rect);
        break;
    case DrawTool::Ellipse:
        dc.Ellipse(rect);
        break;
    default:
        break;
    }

    dc.SelectObject(pOldBrush);
    dc.SelectObject(pOldPen);
}

void CCanvas::DrawOnImage(CImage& image, const Stroke& stroke, CPoint from, CPoint to) const
{
    CDC* pDC = CDC::FromHandle(image.GetDC());
    if (stroke.tool == DrawTool::Pen || stroke.tool == DrawTool::Eraser)
        DrawSegment(*pDC, stroke, from, to);
    else
        DrawShape(*pDC, stroke, from, to);
    image.ReleaseDC();
}

// 펜/지우개는 점 하나가 한 단계, 도형은 정해진 단계에 걸쳐 커진다.
int CCanvas::CountSteps(const Stroke& stroke) const
{
    if (stroke.tool == DrawTool::Pen || stroke.tool == DrawTool::Eraser)
        return static_cast<int>(stroke.points.size());
    return kShapeSteps;
}

// 처음 상태의 그림을 따로 만들고, 타이머로 조금씩 다시 그린다.
void CCanvas::StartReplay()
{
    CancelDrawing();
    if (!m_image || m_strokes.empty())
        return;

    m_replayImage = CreateBlankImage(m_image->GetWidth(), m_image->GetHeight());
    if (!m_replayImage)
        return;
    if (m_baseImage)
    {
        m_baseImage->BitBlt(m_replayImage->GetDC(), 0, 0, SRCCOPY);
        m_replayImage->ReleaseDC();
    }

    int total = 0;
    for (const Stroke& stroke : m_strokes)
        total += CountSteps(stroke);
    m_stepsPerTick = max(1, (total + kReplayMaxTicks - 1) / kReplayMaxTicks);    // 올림
    m_replayStroke = 0;
    m_replayStep = 0;

    SetFocus();
    SetTimer(kReplayTimer, kReplayIntervalMs, nullptr);
    Invalidate(FALSE);
}

void CCanvas::StopReplay()
{
    if (!IsReplaying())
        return;

    KillTimer(kReplayTimer);
    m_replayImage.reset();    // 원래 그림(m_image)은 바뀌지 않았다
    Invalidate(FALSE);
}

// 다음 한 단계를 다시 보기용 그림에 그린다.
void CCanvas::ReplayStep()
{
    const Stroke& stroke = m_strokes[m_replayStroke];
    const int steps = CountSteps(stroke);

    if (stroke.tool == DrawTool::Pen || stroke.tool == DrawTool::Eraser)
    {
        const CPoint from = stroke.points[max(0, m_replayStep - 1)];
        DrawOnImage(*m_replayImage, stroke, from, stroke.points[m_replayStep]);
    }
    else if (m_replayStep == steps - 1)
    {
        DrawOnImage(*m_replayImage, stroke, stroke.points.front(), stroke.points.back());
    }

    if (++m_replayStep >= steps)
    {
        m_replayStep = 0;
        ++m_replayStroke;
    }
}

void CCanvas::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent != kReplayTimer || !IsReplaying())
    {
        CWnd::OnTimer(nIDEvent);
        return;
    }

    for (int i = 0; i < m_stepsPerTick && m_replayStroke < m_strokes.size(); ++i)
        ReplayStep();

    if (m_replayStroke >= m_strokes.size())
        StopReplay();
    else
        Invalidate(FALSE);
}

// 깜빡임을 막기 위해 메모리 DC에 모두 그린 뒤 한 번에 옮긴다.
void CCanvas::OnPaint()
{
    CPaintDC dc(this);
    CRect client;
    GetClientRect(&client);
    if (client.IsRectEmpty() || !m_image)
        return;

    CDC memDC;
    memDC.CreateCompatibleDC(&dc);
    CBitmap buffer;
    buffer.CreateCompatibleBitmap(&dc, client.Width(), client.Height());
    CBitmap* pOldBitmap = memDC.SelectObject(&buffer);

    memDC.FillSolidRect(client, ::GetSysColor(COLOR_APPWORKSPACE));    // 그림 바깥
    const CImage& shown = IsReplaying() ? *m_replayImage : *m_image;
    shown.BitBlt(memDC.GetSafeHdc(), -m_scroll.x, -m_scroll.y, SRCCOPY);
    // 마우스를 놓기 전의 도형, 또는 다시 보기에서 커지는 중인 도형
    const Stroke* preview = nullptr;
    Stroke dragging;
    CPoint from, to;
    if (m_drawing && !IsFreehand())
    {
        dragging = MakeStroke(m_start);
        preview = &dragging;
        from = m_start;
        to = m_last;
    }
    else if (IsReplaying() && m_replayStep > 0)
    {
        const Stroke& stroke = m_strokes[m_replayStroke];
        if (stroke.tool != DrawTool::Pen && stroke.tool != DrawTool::Eraser)
        {
            preview = &stroke;
            from = stroke.points.front();
            const CSize full = stroke.points.back() - from;
            to = from + CSize(full.cx * m_replayStep / kShapeSteps, full.cy * m_replayStep / kShapeSteps);
        }
    }
    if (preview != nullptr)
    {
        const int saved = memDC.SaveDC();
        memDC.IntersectClipRect(-m_scroll.x, -m_scroll.y,
                                m_image->GetWidth() - m_scroll.x, m_image->GetHeight() - m_scroll.y);
        memDC.SetViewportOrg(-m_scroll.x, -m_scroll.y);
        DrawShape(memDC, *preview, from, to);
        memDC.RestoreDC(saved);
    }

    dc.BitBlt(0, 0, client.Width(), client.Height(), &memDC, 0, 0, SRCCOPY);
    memDC.SelectObject(pOldBitmap);
}

BOOL CCanvas::OnEraseBkgnd(CDC* /*pDC*/)
{
    return TRUE;    // OnPaint에서 전체를 그린다
}

void CCanvas::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    if (m_autoGrow && !m_updatingScroll)
    {
        const CSize view = GetViewSize();
        EnsureImageSize(view.cx, view.cy);
    }
    UpdateScrollBars();
    Invalidate(FALSE);
}

void CCanvas::OnLButtonDown(UINT /*nFlags*/, CPoint point)
{
    SetFocus();
    if (IsReplaying())
    {
        StopReplay();    // 다시 보기 중 클릭하면 멈추기만 한다
        return;
    }
    const CPoint pos = point + m_scroll;
    if (!m_image || pos.x >= m_image->GetWidth() || pos.y >= m_image->GetHeight())
        return;    // 그림 바깥

    SetCapture();   // 영역 밖으로 나가도 마우스 입력을 계속 받는다
    m_drawing = true;
    m_start = m_last = pos;

    if (IsFreehand())
    {
        PushUndo();
        m_strokes.push_back(MakeStroke(pos));
        DrawOnImage(*m_image, m_strokes.back(), pos, pos);    // 클릭만 해도 점이 찍히게 한다
        Invalidate(FALSE);
        NotifyChanged();
    }
}

void CCanvas::OnMouseMove(UINT /*nFlags*/, CPoint point)
{
    if (!m_drawing)
        return;

    const CPoint pos = point + m_scroll;
    if (IsFreehand())
    {
        m_strokes.back().points.push_back(pos);
        DrawOnImage(*m_image, m_strokes.back(), m_last, pos);
    }
    m_last = pos;
    Invalidate(FALSE);
}

void CCanvas::OnLButtonUp(UINT /*nFlags*/, CPoint point)
{
    if (!m_drawing)
        return;

    const CPoint pos = point + m_scroll;
    const bool commitShape = !IsFreehand() && pos != m_start;
    if (commitShape)
    {
        PushUndo();
        Stroke stroke = MakeStroke(m_start);
        stroke.points.push_back(pos);
        DrawOnImage(*m_image, stroke, m_start, pos);
        m_strokes.push_back(std::move(stroke));
    }
    m_drawing = false;
    ReleaseCapture();
    Invalidate(FALSE);
    if (commitShape)
        NotifyChanged();
}

// Alt+Tab 등으로 캡처를 잃으면 그리던 작업을 끝낸다.
void CCanvas::OnCaptureChanged(CWnd* pWnd)
{
    if (m_drawing)
    {
        m_drawing = false;
        Invalidate(FALSE);
    }
    CWnd::OnCaptureChanged(pWnd);
}

// 진행 중인 작업(그리기, 다시 보기)을 멈춘다.
void CCanvas::CancelDrawing()
{
    StopReplay();
    if (!m_drawing)
        return;

    m_drawing = false;    // 도형 미리보기는 버려진다
    ReleaseCapture();
    Invalidate(FALSE);
}
