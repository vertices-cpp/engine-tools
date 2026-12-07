 
#include "Types.h"
 

  inline Vec2 Vec2::operator*(const Size &rhs)
    {
        return Vec2(x * rhs.w, y * rhs.h);
    }

const Vec2 Vec2::ZERO(0.0f, 0.0f);
const Size Size::ZERO(0.0f, 0.0f); 
const Rect Rect::ZERO(0.0f, 0.0f,0.0f, 0.0f);

const Color3B Color3B::WHITE(255, 255, 255);
const Color3B Color3B::YELLOW(255, 255, 0);
const Color3B Color3B::GREEN(0, 255, 0);
const Color3B Color3B::BLUE(0, 0, 255);
const Color3B Color3B::RED(255, 0, 0);
const Color3B Color3B::MAGENTA(255, 0, 255);
const Color3B Color3B::BLACK(0, 0, 0);
const Color3B Color3B::ORANGE(255, 127, 0);
const Color3B Color3B::GRAY(166, 166, 166);


 