#ifndef _ACTION_NODE_H_
#define _ACTION_NODE_H_
#include "Sprite.h"

#include "act2d_frame_cache.h"

#include <string>
#include <vector>
#include <unordered_map>

 

enum ActionType {
    MoveTo, MoveBy,
    ScaleTo, ScaleBy,
    FadeTo, FadeIn, FadeOut,
    RotateTo, RotateBy,
    DelayTime,
    Animate,
    Spawn
};
 

struct ActionNode {
	int  startFrameIndex = 0;
    std::string name = "New Action"; // 动作名称
    ActionType type = MoveTo;
    
    float startTime = 0.0f;
    float duration = 1.0f;

    // 目标参数
    float targetX = 0.0f;
    float targetY = 0.0f;
    
    // 👇 补上这两个报错缺失的变量
    float targetScaleX = 1.0f;
    float targetScaleY = 1.0f; // 报错 1 的修复
    float targetOpacity = 255.0f;
    float targetRotation = 0.0f; // 报错 2 的修复

    // 动画帧数据
	struct FrameData {
		float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
		float offsetX = 0.0f, offsetY = 0.0f;
		float sourceW = 0.0f, sourceH = 0.0f; // ★ 新增
	};
    std::vector<FrameData> frames;
    float frameRate = 12.0f;

    // 并发容器
    std::vector<ActionNode> children;
};

void EvaluateAction(const ActionNode& action, float currentTime, Sprite& sprite);


 

#endif