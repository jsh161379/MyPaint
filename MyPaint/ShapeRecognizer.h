#pragma once

#include <vector>

// 손으로 그린 획을 분석해 반듯한 도형으로 바꾼다. MFC에 의존하지 않는다.
namespace shape
{
    struct Point
    {
        double x;
        double y;
    };

    enum class Kind { None, Line, Triangle, Rectangle, Ellipse };

    struct Result
    {
        Kind kind;
        std::vector<Point> outline;    // 순서대로 이으면 도형이 된다(닫힌 도형은 처음 == 끝)
    };

    Result Recognize(const std::vector<Point>& stroke);
}
