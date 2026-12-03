#ifndef _ACTION_NODE_H_
#define _ACTION_NODE_H_
#include "Sprite.h"
#include <string>
#include <vector>

enum ActionType {
    MoveTo, MoveBy,
    ScaleTo, ScaleBy,
    FadeTo, FadeIn, FadeOut,
    RotateTo, RotateBy,
    DelayTime,
    Animate,
    Spawn
};
// 👇 补上这个结构体，解析 plist 用的
struct SpriteFrame {
    std::string name;
    Rect rect;          // x, y, w, h
    Vec2 offset;
};
struct ActionNode {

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
        float u0, v0, u1, v1;
    };
    std::vector<FrameData> frames;
    float frameRate = 12.0f;

    // 并发容器
    std::vector<ActionNode> children;
};

void EvaluateAction(const ActionNode& action, float currentTime, Sprite& sprite);

#endif