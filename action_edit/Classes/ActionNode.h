#ifndef _ACTION_NODE_H_
#define _ACTION_NODE_H_

#include <cstdint>
#include <string>
#include <vector>
#include "Sprite.h"
#include "act2d_frame_cache.h"

// 统一刻度条目：每个条目代表在指定刻度 tick 下的直接状态设置（action_001 ~ action_n）
struct ActionStep
{
	std::string name = "action_001";
	int tick = 0;

	float x = 0.0f;
	float y = 0.0f;
	float scaleX = 1.0f;
	float scaleY = 1.0f;
	float rotation = 0.0f;
	uint8_t opacity = 255;

	// 纹理/子帧切换信息（若使用 plist 图集帧，则记录索引与名称；offset 只在渲染阶段应用）
	int frameIndex = -1;
	std::string frameName;
};

// 按当前刻度推算精灵状态：从 baseSprite 出发，应用所有 tick <= currentTick 的条目，
// 中间未设置条目的刻度自动沿用最近一次设置的结果。
void EvaluateActionSteps(
	int currentTick,
	const Sprite& baseSprite,
	const std::vector<ActionStep>& steps,
	const act2d::SpriteFrameCache* frameCache,
	const std::string& plistKey,
	Sprite& outSprite);

#endif
