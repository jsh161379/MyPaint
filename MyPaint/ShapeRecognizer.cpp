#include "pch.h"
#include "ShapeRecognizer.h"

#include <algorithm>
#include <cmath>

// windows.h의 min, max 매크로가 std::min, std::max를 가리지 않게 한다
#undef min
#undef max

namespace shape
{
namespace
{
    const double kPi = 3.14159265358979323846;

    // 판정 기준값
    const double kMinSize = 20.0;            // 이보다 작은 획은 보정하지 않는다(px)
    const double kClosedRatio = 0.2;         // 시작과 끝의 거리 / 획 길이
    const double kLineDeviation = 0.07;      // 직선에서 벗어난 최대 거리 / 직선 길이
    const double kLineStraightness = 0.9;    // 직선 길이 / 획 길이
    const double kEllipseError = 0.075;      // 타원에서 벗어난 평균 비율
    const double kPolygonError = 0.035;      // 다각형에서 벗어난 평균 거리 / 크기
    const double kSimplifyRatio = 0.08;      // 꼭짓점을 찾을 때 허용 오차 / 크기
    const int kSampleCount = 96;

    double Distance(Point a, Point b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    double DistanceToSegment(Point p, Point a, Point b)
    {
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double length2 = dx * dx + dy * dy;
        if (length2 == 0.0)
            return Distance(p, a);

        double t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / length2;
        t = std::max(0.0, std::min(1.0, t));
        return Distance(p, { a.x + t * dx, a.y + t * dy });
    }

    double PathLength(const std::vector<Point>& points)
    {
        double length = 0.0;
        for (size_t i = 1; i < points.size(); ++i)
            length += Distance(points[i - 1], points[i]);
        return length;
    }

    // 마우스 속도에 따라 점 간격이 달라지므로, 같은 간격으로 다시 뽑는다.
    std::vector<Point> Resample(const std::vector<Point>& points, int count)
    {
        const double step = PathLength(points) / (count - 1);
        std::vector<Point> result{ points.front() };
        double walked = 0.0;    // 마지막으로 뽑은 점 이후 이동한 거리
        Point previous = points.front();

        for (size_t i = 1; i < points.size(); ++i)
        {
            double segment = Distance(previous, points[i]);
            while (walked + segment >= step && segment > 0.0)
            {
                const double t = (step - walked) / segment;
                previous = { previous.x + t * (points[i].x - previous.x),
                             previous.y + t * (points[i].y - previous.y) };
                result.push_back(previous);
                segment = Distance(previous, points[i]);
                walked = 0.0;
            }
            walked += segment;
            previous = points[i];
        }
        return result;
    }

    // Ramer-Douglas-Peucker: 직선에서 가장 먼 점이 허용 오차를 넘으면 그 점에서 나눈다.
    void Simplify(const std::vector<Point>& points, size_t first, size_t last,
                  double tolerance, std::vector<Point>& out)
    {
        double farthest = 0.0;
        size_t index = first;
        for (size_t i = first + 1; i < last; ++i)
        {
            const double d = DistanceToSegment(points[i], points[first], points[last]);
            if (d > farthest)
            {
                farthest = d;
                index = i;
            }
        }

        if (farthest > tolerance)
        {
            Simplify(points, first, index, tolerance, out);
            Simplify(points, index, last, tolerance, out);
        }
        else
        {
            out.push_back(points[first]);    // 끝점은 다음 구간이 넣는다
        }
    }

    // 꼭짓점 b에서의 안쪽 각도(도)
    double Angle(Point a, Point b, Point c)
    {
        const double first = std::atan2(a.y - b.y, a.x - b.x);
        const double second = std::atan2(c.y - b.y, c.x - b.x);
        double angle = std::fabs(first - second) * 180.0 / kPi;
        return angle > 180.0 ? 360.0 - angle : angle;
    }

    // 닫힌 획에서 꼭짓점을 찾는다.
    std::vector<Point> FindCorners(const std::vector<Point>& points, double size)
    {
        // 중심에서 가장 먼 점(대개 꼭짓점)부터 시작하도록 돌린다
        Point center{ 0.0, 0.0 };
        for (const Point& p : points)
        {
            center.x += p.x / points.size();
            center.y += p.y / points.size();
        }
        auto fartherFrom = [](Point origin)
        {
            return [origin](Point a, Point b) { return Distance(a, origin) < Distance(b, origin); };
        };

        std::vector<Point> loop = points;
        std::rotate(loop.begin(), std::max_element(loop.begin(), loop.end(), fartherFrom(center)), loop.end());
        const size_t opposite = std::max_element(loop.begin(), loop.end(), fartherFrom(loop.front())) - loop.begin();
        loop.push_back(loop.front());

        std::vector<Point> corners;
        Simplify(loop, 0, opposite, size * kSimplifyRatio, corners);
        Simplify(loop, opposite, loop.size() - 1, size * kSimplifyRatio, corners);

        // 거의 일직선인 점과 서로 붙어 있는 점은 꼭짓점이 아니다
        for (size_t i = 0; corners.size() > 3 && i < corners.size();)
        {
            const Point before = corners[(i + corners.size() - 1) % corners.size()];
            const Point after = corners[(i + 1) % corners.size()];
            if (Angle(before, corners[i], after) > 150.0 || Distance(corners[i], after) < size * 0.1)
            {
                corners.erase(corners.begin() + i);
                i = 0;
            }
            else
            {
                ++i;
            }
        }
        return corners;
    }

    double PolygonError(const std::vector<Point>& points, const std::vector<Point>& corners, double size)
    {
        double total = 0.0;
        for (const Point& p : points)
        {
            double nearest = size;
            for (size_t i = 0; i < corners.size(); ++i)
                nearest = std::min(nearest, DistanceToSegment(p, corners[i], corners[(i + 1) % corners.size()]));
            total += nearest;
        }
        return total / points.size() / size;
    }

    Point Rotate(Point p, double radians)
    {
        const double c = std::cos(radians);
        const double s = std::sin(radians);
        return { p.x * c - p.y * s, p.x * s + p.y * c };
    }

    // 수평/수직에 가까우면 딱 맞춘다
    double SnapAngle(double radians, double step, double tolerance)
    {
        const double snapped = std::round(radians / step) * step;
        return std::fabs(radians - snapped) < tolerance ? snapped : radians;
    }

    // 점들의 분포(공분산)로 기울기를 구해 타원을 맞춘다. 반환값은 평균 오차
    double FitEllipse(const std::vector<Point>& points, std::vector<Point>& outline)
    {
        Point mean{ 0.0, 0.0 };
        for (const Point& p : points)
        {
            mean.x += p.x / points.size();
            mean.y += p.y / points.size();
        }
        double xx = 0.0, yy = 0.0, xy = 0.0;
        for (const Point& p : points)
        {
            xx += (p.x - mean.x) * (p.x - mean.x);
            yy += (p.y - mean.y) * (p.y - mean.y);
            xy += (p.x - mean.x) * (p.y - mean.y);
        }
        const double tilt = SnapAngle(0.5 * std::atan2(2.0 * xy, xx - yy), kPi / 2, kPi / 18);

        // 기울기만큼 되돌린 좌표에서 외접 사각형을 구한다
        double left = 1e9, top = 1e9, right = -1e9, bottom = -1e9;
        std::vector<Point> local;
        for (const Point& p : points)
        {
            const Point q = Rotate(p, -tilt);
            local.push_back(q);
            left = std::min(left, q.x);
            right = std::max(right, q.x);
            top = std::min(top, q.y);
            bottom = std::max(bottom, q.y);
        }
        const Point center{ (left + right) / 2, (top + bottom) / 2 };
        double a = (right - left) / 2;
        double b = (bottom - top) / 2;
        if (a < 1.0 || b < 1.0)
            return 1e9;

        double error = 0.0;
        for (const Point& q : local)
            error += std::fabs(std::hypot((q.x - center.x) / a, (q.y - center.y) / b) - 1.0);

        if (std::min(a, b) / std::max(a, b) > 0.85)    // 거의 원이면 원으로
            a = b = (a + b) / 2;

        outline.clear();
        const int segments = 90;
        for (int i = 0; i <= segments; ++i)
        {
            const double t = 2.0 * kPi * (i % segments) / segments;
            outline.push_back(Rotate({ center.x + a * std::cos(t), center.y + b * std::sin(t) }, tilt));
        }
        return error / local.size();
    }

    bool IsRectangle(const std::vector<Point>& c)
    {
        if (c.size() != 4)
            return false;
        for (size_t i = 0; i < 4; ++i)
        {
            if (std::fabs(Angle(c[(i + 3) % 4], c[i], c[(i + 1) % 4]) - 90.0) > 22.0)
                return false;
        }
        return true;
    }

    std::vector<Point> MakeRectangle(const std::vector<Point>& c)
    {
        // 네 변의 기울기를 90도 주기로 평균한다(각도를 4배 해서 벡터로 더함)
        double sumX = 0.0, sumY = 0.0;
        for (size_t i = 0; i < 4; ++i)
        {
            const Point a = c[i];
            const Point b = c[(i + 1) % 4];
            const double angle = 4.0 * std::atan2(b.y - a.y, b.x - a.x);
            sumX += std::cos(angle) * Distance(a, b);
            sumY += std::sin(angle) * Distance(a, b);
        }
        const double tilt = SnapAngle(std::atan2(sumY, sumX) / 4.0, kPi / 2, kPi / 18);

        std::vector<double> xs, ys;
        for (const Point& p : c)
        {
            const Point q = Rotate(p, -tilt);
            xs.push_back(q.x);
            ys.push_back(q.y);
        }
        std::sort(xs.begin(), xs.end());
        std::sort(ys.begin(), ys.end());
        const double left = (xs[0] + xs[1]) / 2, right = (xs[2] + xs[3]) / 2;
        const double top = (ys[0] + ys[1]) / 2, bottom = (ys[2] + ys[3]) / 2;

        return { Rotate({ left, top }, tilt), Rotate({ right, top }, tilt),
                 Rotate({ right, bottom }, tilt), Rotate({ left, bottom }, tilt),
                 Rotate({ left, top }, tilt) };
    }

    std::vector<Point> MakeLine(Point start, Point end)
    {
        // 45도 단위에 5도 이내로 가까우면 맞춘다
        const double length = Distance(start, end);
        const double angle = SnapAngle(std::atan2(end.y - start.y, end.x - start.x), kPi / 4, kPi / 36);
        return { start, { start.x + length * std::cos(angle), start.y + length * std::sin(angle) } };
    }
}

Result Recognize(const std::vector<Point>& stroke)
{
    const Result none{ Kind::None, {} };
    if (stroke.size() < 3)
        return none;

    double left = stroke[0].x, right = left, top = stroke[0].y, bottom = top;
    for (const Point& p : stroke)
    {
        left = std::min(left, p.x);
        right = std::max(right, p.x);
        top = std::min(top, p.y);
        bottom = std::max(bottom, p.y);
    }
    const double size = std::hypot(right - left, bottom - top);
    if (size < kMinSize)
        return none;

    const std::vector<Point> points = Resample(stroke, kSampleCount);
    const double length = PathLength(points);
    const double gap = Distance(stroke.front(), stroke.back());

    if (gap > length * kClosedRatio)    // 열린 획: 직선인지만 본다
    {
        double deviation = 0.0;
        for (const Point& p : points)
            deviation = std::max(deviation, DistanceToSegment(p, stroke.front(), stroke.back()));
        if (deviation < gap * kLineDeviation && gap > length * kLineStraightness)
            return { Kind::Line, MakeLine(stroke.front(), stroke.back()) };
        return none;
    }

    std::vector<Point> ellipse;
    if (FitEllipse(points, ellipse) < kEllipseError)
        return { Kind::Ellipse, ellipse };

    std::vector<Point> corners = FindCorners(points, size);
    if (corners.size() < 3 || PolygonError(points, corners, size) > kPolygonError)
        return none;

    if (corners.size() == 3)
    {
        corners.push_back(corners.front());
        return { Kind::Triangle, corners };
    }
    if (IsRectangle(corners))
        return { Kind::Rectangle, MakeRectangle(corners) };
    return none;
}
}
