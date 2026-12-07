#include "ActionNode.h"
#include <cmath>
#include <algorithm>

  

void EvaluateAction(const ActionNode& action, float currentTime, Sprite& sprite) {
    if (currentTime < action.startTime) return;
    
    // 这个 localTime 是相对这个动作开始的时间
    float localTime = currentTime - action.startTime;
	float progress = (action.duration > 0.0f)
		? std::min(std::max(0.0f, localTime / action.duration), 1.0f)
		: 1.0f;

    switch (action.type) {
    case MoveTo:
        // 这里注意：我们使用的是 baseX，这样多次求值不会产生累加偏差
        sprite.x = sprite.baseX + (action.targetX - sprite.baseX) * progress;
        sprite.y = sprite.baseY + (action.targetY - sprite.baseY) * progress;
        break;

    case MoveBy:
        sprite.x = sprite.baseX + action.targetX * progress;
        sprite.y = sprite.baseY + action.targetY * progress;
        break;

    case ScaleTo:
        sprite.scaleX = 1.0f + (action.targetScaleX - 1.0f) * progress;
        sprite.scaleY = 1.0f + (action.targetScaleY - 1.0f) * progress;
        break;

    case FadeTo:
        sprite.opacity = (uint8_t)(sprite.baseOpacity + (action.targetOpacity - sprite.baseOpacity) * progress);
        break;
        
	case FadeIn:
		sprite.opacity = static_cast<uint8_t>(sprite.baseOpacity * progress);
		break;

    case FadeOut:
        sprite.opacity = (uint8_t)(sprite.baseOpacity * (1.0f - progress));
        break;

	case RotateTo:
		sprite.rotation = action.targetRotation * progress;
		break;

	case ScaleBy:
		sprite.scaleX = sprite.baseScaleX + action.targetScaleX * progress;
		sprite.scaleY = sprite.baseScaleY + action.targetScaleY * progress;
		break;

	case Animate:
		if (!action.frames.empty() && action.duration > 0.0f)
		{
			const int totalFrames = static_cast<int>(action.frames.size());
			const int baseIdx = std::max(0, std::min(action.startFrameIndex, totalFrames - 1));
			int frameIndex = (baseIdx + static_cast<int>(progress * totalFrames)) % totalFrames;

			const auto& f = action.frames[frameIndex];
			sprite.uvRect.x = f.u0;
			sprite.uvRect.y = f.v0;
			sprite.uvRect.w = std::max(0.0f, f.u1 - f.u0);
			sprite.uvRect.h = std::max(0.0f, f.v1 - f.v0);

			const float frameW = (f.sourceW > 0.0f) ? f.sourceW : std::max(0.0f, f.u1 - f.u0);
			const float frameH = (f.sourceH > 0.0f) ? f.sourceH : std::max(0.0f, f.v1 - f.v0);
			sprite.contentSize = Size(frameW, frameH);

			sprite.renderOffsetX = f.offsetX;
			sprite.renderOffsetY = f.offsetY;
			
		}
		break;

    }
}

 