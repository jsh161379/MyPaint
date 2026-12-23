#include "pch.h"
#include "Canvas.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    const COLORREF kBackground = RGB(255, 255, 255);
}

BEGIN_MESSAGE_MAP(CCanvas, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_LBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_CAPTURECHANGED()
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
    const int oldW = m_image.IsNull() ? 0 : m_image.GetWidth();
    const int oldH = m_image.IsNull() ? 0 : m_image.GetHeight();
    if (cx <= oldW && cy <= oldH)
        return;

    const int newW = max(cx, oldW);
    const int newH = max(cy, oldH);
    CImage bigger;
    if (!bigger.Create(newW, newH, 24))
        return;

    CDC* pDC = CDC::FromHandle(bigger.GetDC());
    pDC->FillSolidRect(0, 0, newW, newH, kBackground);
    if (!m_image.IsNull())
        m_image.BitBlt(pDC->GetSafeHdc(), 0, 0, SRCCOPY);
    bigger.ReleaseDC();

    m_image.Destroy();
    m_image.Attach(bigger.Detach());
}

// 펜과 지우개: 직전 위치와 현재 위치를 이어 그림에 바로 반영한다.
void CCanvas::DrawStroke(CPoint from, CPoint to)
{
    if (m_image.IsNull())
        return;

    const COLORREF color = (m_tool == DrawTool::Eraser) ? kBackground : m_color;
    const int width = (m_tool == DrawTool::Eraser) ? m_width * 3 : m_width;

    CDC* pDC = CDC::FromHandle(m_image.GetDC());
    CPen pen(PS_SOLID, width, color);    // 굵은 펜은 끝이 둥글게 그려진다
    CPen* pOldPen = pDC->SelectObject(&pen);
    pDC->MoveTo(from);
    pDC->LineTo(to);
    if (width == 1)
        pDC->SetPixel(to, color);        // LineTo는 끝점을 그리지 않는다
    pDC->SelectObject(pOldPen);
    m_image.ReleaseDC();
}

// 선, 사각형, 타원: 미리보기와 확정에 같은 함수를 사용한다.
void CCanvas::DrawShape(CDC& dc, CPoint from, CPoint to) const
{
    LOGBRUSH brush = { BS_SOLID, m_color, 0 };
    CPen pen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_MITER, m_width, &brush);
    CPen* pOldPen = dc.SelectObject(&pen);
    CGdiObject* pOldBrush = dc.SelectStockObject(NULL_BRUSH);

    CRect rect(from, to);
    rect.NormalizeRect();

    switch (m_tool)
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

// 깜빡임을 막기 위해 메모리 DC에 모두 그린 뒤 한 번에 옮긴다.
void CCanvas::OnPaint()
{
    CPaintDC dc(this);
    CRect client;
    GetClientRect(&client);
    if (client.IsRectEmpty() || m_image.IsNull())
        return;

    CDC memDC;
    memDC.CreateCompatibleDC(&dc);
    CBitmap buffer;
    buffer.CreateCompatibleBitmap(&dc, client.Width(), client.Height());
    CBitmap* pOldBitmap = memDC.SelectObject(&buffer);

    m_image.BitBlt(memDC.GetSafeHdc(), 0, 0, SRCCOPY);
    if (m_drawing && !IsFreehand())
        DrawShape(memDC, m_start, m_last);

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
    EnsureImageSize(cx, cy);
    Invalidate(FALSE);
}

void CCanvas::OnLButtonDown(UINT /*nFlags*/, CPoint point)
{
    SetFocus();
    SetCapture();   // 영역 밖으로 나가도 마우스 입력을 계속 받는다
    m_drawing = true;
    m_start = m_last = point;

    if (IsFreehand())
    {
        DrawStroke(point, point);    // 클릭만 해도 점이 찍히게 한다
        Invalidate(FALSE);
    }
}

void CCanvas::OnMouseMove(UINT /*nFlags*/, CPoint point)
{
    if (!m_drawing)
        return;

    if (IsFreehand())
        DrawStroke(m_last, point);
    m_last = point;
    Invalidate(FALSE);
}

void CCanvas::OnLButtonUp(UINT /*nFlags*/, CPoint point)
{
    if (!m_drawing)
        return;

    if (!IsFreehand() && point != m_start && !m_image.IsNull())
    {
        CDC* pDC = CDC::FromHandle(m_image.GetDC());
        DrawShape(*pDC, m_start, point);
        m_image.ReleaseDC();
    }
    m_drawing = false;
    ReleaseCapture();
    Invalidate(FALSE);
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

void CCanvas::CancelDrawing()
{
    if (!m_drawing)
        return;

    m_drawing = false;    // 도형 미리보기는 버려진다
    ReleaseCapture();
    Invalidate(FALSE);
}
