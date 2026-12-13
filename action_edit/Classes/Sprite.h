#ifndef _SPRITE_H_
#define _SPRITE_H_

#include <cstdint>
#include "Texture2D.h"

class Sprite
{
public:
	// 渲染裁剪与偏移补偿（仅参与渲染对齐，不作为编辑属性暴露）
	float renderOffsetX = 0.0f;
	float renderOffsetY = 0.0f;

	bool visible = true;
	float x = 0.0f;
	float y = 0.0f;
	float scaleX = 1.0f;
	float scaleY = 1.0f;
	float rotation = 0.0f;
	uint8_t opacity = 255;

	// 渲染资源
	Texture2D* texture = nullptr;
	Rect uvRect;
	Size contentSize;

	// 初始基准状态（求值起点，求值过程不修改 base*）
	float baseX = 0.0f;
	float baseY = 0.0f;
	float baseScaleX = 1.0f;
	float baseScaleY = 1.0f;
	float baseRotation = 0.0f;
	uint8_t baseOpacity = 255;

	float anchorX = 0.5f;
	float anchorY = 0.5f;
	float baseAnchorX = 0.5f;
	float baseAnchorY = 0.5f;

	Sprite() = default;

	void saveBaseState()
	{
		baseX = x;
		baseY = y;
		baseScaleX = scaleX;
		baseScaleY = scaleY;
		baseRotation = rotation;
		baseOpacity = opacity;
		baseAnchorX = anchorX;
		baseAnchorY = anchorY;
	}

	void resetToBaseState()
	{
		x = baseX;
		y = baseY;
		scaleX = baseScaleX;
		scaleY = baseScaleY;
		rotation = baseRotation;
		opacity = baseOpacity;
		anchorX = baseAnchorX;
		anchorY = baseAnchorY;
		renderOffsetX = 0.0f;
		renderOffsetY = 0.0f;
	}
};

#endif
