#ifndef _SPRITE_H_
#define _SPRITE_H_

#include "Texture2D.h"

class Sprite {
public:
    // ... 原有逻辑坐标和基础属性
    float renderOffsetX = 0.0f; // 👈 新增：渲染偏移 X
    float renderOffsetY = 0.0f; // 👈 新增：渲染偏移 Y
   
    bool visible = true;
    float x = 0.0f, y = 0.0f;
    float scaleX = 1.0f, scaleY = 1.0f;
    float rotation = 0.0f;
    uint8_t opacity = 255;

    // 渲染资源
    Texture2D* texture = nullptr;
    Rect uvRect; 
    Size contentSize;

    // 👇 基础状态（包含位置、缩放、旋转、透明度）
    float baseX = 0.0f, baseY = 0.0f;
    float baseScaleX = 1.0f, baseScaleY = 1.0f;
    float baseRotation = 0.0f;
    uint8_t baseOpacity = 255;

	float anchorX = 0.5f, anchorY = 0.5f;
	float baseAnchorX = 0.5f, baseAnchorY = 0.5f;

    Sprite() {}
    
    void saveBaseState() {
        baseX = x;
        baseY = y;
        baseScaleX = scaleX;
        baseScaleY = scaleY;
        baseRotation = rotation;
        baseOpacity = opacity;
		baseAnchorX = anchorX;
		baseAnchorY = anchorY;
    }
};

#endif