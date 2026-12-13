#ifndef _ACT2D_FRAME_CACHE_H_
#define _ACT2D_FRAME_CACHE_H_

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>
#include "Texture2D.h"

#ifdef __cplusplus
#define ACT_BEGIN namespace act2d {
#define ACT_END }
#define USING_ACT using namespace act2d
#define ACT ::act2d
#else
#define ACT_BEGIN
#define ACT_END
#define USING_ACT
#define ACT
#endif

ACT_BEGIN

struct SpriteFrame
{
	std::string name;
	std::string sourcePlist;
	Texture2D* texture = nullptr; // 同图集共用同一指针
	Rect rect;                    // 图集内裁切区域
	Vec2 offset;                  // 裁切偏移（仅渲染阶段使用）
	Size sourceSize;              // 未裁切原始尺寸
};

class SpriteFrameCache
{
public:
	// 读入 plist 时与时间解绑，仅按帧顺序存入缓存
	void loadPlist(const std::string& path, Texture2D* texture);
	void insertFrame(const std::string& plistKey, const SpriteFrame& frame);
	const SpriteFrame* findFrame(const std::string& frameName) const;
	size_t countFramesInPlist(const std::string& plistKey) const;
	std::vector<SpriteFrame> collectPlistFrames(const std::string& plistKey) const;
	void removePlist(const std::string& plistKey);
	void clear();

	// 某个 plist 一共有多少帧
	size_t frameCount(const std::string& plistKey) const;

	// 按离散帧索引（0 ~ frameCount-1）取该 plist 下的第 index 帧
	const SpriteFrame* getFrameAt(const std::string& plistKey, size_t index) const;

private:
	std::unordered_map<std::string, SpriteFrame> _framesByName;
	std::unordered_map<std::string, std::vector<std::string>> _frameOrderByPlist;
};

ACT_END

#endif
