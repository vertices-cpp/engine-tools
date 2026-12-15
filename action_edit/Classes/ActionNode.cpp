#include "ActionNode.h"
#include <algorithm>

void EvaluateActionSteps(
	int currentTick,
	const Sprite& baseSprite,
	const std::vector<ActionStep>& steps,
	const act2d::SpriteFrameCache* frameCache,
	const std::string& plistKey,
	Sprite& outSprite)
{
	outSprite = baseSprite;
	outSprite.resetToBaseState();

	// 继承 base 的渲染偏移（除非本步 frame 覆盖），避免 manualPreviewFrame 后 offset 闪烁
	outSprite.renderOffsetX = baseSprite.renderOffsetX;
	outSprite.renderOffsetY = baseSprite.renderOffsetY;

	if (steps.empty())
	{
		return;
	}

	struct StepSpan
	{
		const ActionStep* step = nullptr;
		int startTick = 1;
		int endTick = 1;
	};

	std::vector<StepSpan> spans;
	spans.reserve(steps.size());

	int cursor = 0;
	for (const auto& s : steps)
	{
		const int dur = std::max(1, s.tick);
		const int st = cursor + 1;
		const int en = cursor + dur;
		spans.push_back(StepSpan{ &s, st, en });
		cursor = en;
	}

	if (currentTick <= 0)
	{
		if (frameCache && !plistKey.empty() && spans.front().step->frameIndex >= 0)
		{
			if (const act2d::SpriteFrame* sf = frameCache->getFrameAt(plistKey, static_cast<size_t>(spans.front().step->frameIndex)))
			{
				if (sf->texture) outSprite.texture = sf->texture;
				outSprite.uvRect = sf->rect;
				outSprite.contentSize = (sf->sourceSize.w > 0.0f && sf->sourceSize.h > 0.0f)
					? sf->sourceSize
					: Size(sf->rect.w, sf->rect.h);
				outSprite.renderOffsetX = sf->offset.x;
				outSprite.renderOffsetY = sf->offset.y;
			}
		}
		return;
	}

	const int clampedTick = std::min(currentTick, cursor);

	size_t activeIdx = spans.size() - 1;
	for (size_t i = 0; i < spans.size(); ++i)
	{
		if (clampedTick <= spans[i].endTick)
		{
			activeIdx = i;
			break;
		}
	}

	const StepSpan& curSpan = spans[activeIdx];
	const ActionStep& target = *curSpan.step;

	float fromX = baseSprite.baseX;
	float fromY = baseSprite.baseY;
	float fromSX = baseSprite.baseScaleX;
	float fromSY = baseSprite.baseScaleY;
	float fromRot = baseSprite.baseRotation;
	float fromOp = static_cast<float>(baseSprite.baseOpacity);

	if (activeIdx > 0)
	{
		const ActionStep& prev = *spans[activeIdx - 1].step;
		fromX = prev.x;
		fromY = prev.y;
		fromSX = prev.scaleX;
		fromSY = prev.scaleY;
		fromRot = prev.rotation;
		fromOp = static_cast<float>(prev.opacity);
	}

	const int spanLen = std::max(1, curSpan.endTick - curSpan.startTick + 1);
	const float t = std::max(0.0f, std::min(1.0f,
		static_cast<float>(clampedTick - curSpan.startTick + 1) / static_cast<float>(spanLen)));

	outSprite.x = fromX + (target.x - fromX) * t;
	outSprite.y = fromY + (target.y - fromY) * t;
	outSprite.scaleX = fromSX + (target.scaleX - fromSX) * t;
	outSprite.scaleY = fromSY + (target.scaleY - fromSY) * t;
	outSprite.rotation = fromRot + (target.rotation - fromRot) * t;
	outSprite.opacity = static_cast<uint8_t>(fromOp + (static_cast<float>(target.opacity) - fromOp) * t);

	if (frameCache && !plistKey.empty() && target.frameIndex >= 0)
	{
		if (const act2d::SpriteFrame* sf = frameCache->getFrameAt(plistKey, static_cast<size_t>(target.frameIndex)))
		{
			if (sf->texture) outSprite.texture = sf->texture;
			outSprite.uvRect = sf->rect;
			outSprite.contentSize = (sf->sourceSize.w > 0.0f && sf->sourceSize.h > 0.0f)
				? sf->sourceSize
				: Size(sf->rect.w, sf->rect.h);
			outSprite.renderOffsetX = sf->offset.x;
			outSprite.renderOffsetY = sf->offset.y;
		}
	}
}
