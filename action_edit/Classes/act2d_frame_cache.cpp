#include "act2d_frame_cache.h"
#include "Texture2D.h"
#include "tinyxml2.h"

// ★ stb_image_write 没有冲突，可以在这里定义一次用于导出图片
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// ?? 注意：由于你的 main.cpp 或 Texture2D.cpp 已经包含过 STB，这里千万别再定义 STB_IMAGE_IMPLEMENTATION
#include "stb_image.h" 

#include <algorithm>

ACT_BEGIN

std::string TrimSpaces(const std::string& s)
{
	std::string out;
	out.reserve(s.size());
	for (char c : s)
	{
		if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
			out.push_back(c);
	}
	return out;
}

void SpriteFrameCache::loadPlist(const std::string& path, Texture2D* texture)
{
	if (path.empty()) return;

	tinyxml2::XMLDocument doc;
	if (doc.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) return;

	tinyxml2::XMLElement* plistEl = doc.FirstChildElement("plist");
	tinyxml2::XMLElement* root = plistEl ? plistEl->FirstChildElement("dict") : nullptr;
	if (!root) return;

	std::vector<SpriteFrame> parsedFrames;
	for (tinyxml2::XMLElement* k = root->FirstChildElement("key"); k; k = k->NextSiblingElement("key"))
	{
		if (k->GetText() && std::string(k->GetText()) == "frames")
		{
			tinyxml2::XMLElement* framesDict = k->NextSiblingElement("dict");
			if (!framesDict) break;

			for (tinyxml2::XMLElement* e = framesDict->FirstChildElement("key"); e; e = e->NextSiblingElement("key"))
			{
				tinyxml2::XMLElement* subDict = e->NextSiblingElement("dict");
				if (!subDict || !e->GetText()) continue;

				SpriteFrame sf;
				sf.name = e->GetText();
				bool hasRect = false;

				for (tinyxml2::XMLElement* fk = subDict->FirstChildElement("key"); fk; fk = fk->NextSiblingElement("key"))
				{
					if (!fk->GetText()) continue;
					std::string keyName = fk->GetText();
					if (keyName == "frame" || keyName == "textureRect")
					{
						tinyxml2::XMLElement* strEl = fk->NextSiblingElement("string");
						if (strEl && strEl->GetText())
						{
							std::string clean = TrimSpaces(strEl->GetText());
							float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
							if (sscanf(clean.c_str(), "{{%f,%f},{%f,%f}}", &x, &y, &w, &h) == 4 && w > 0.0f && h > 0.0f)
							{
								sf.rect = Rect(x, y, w, h);
								hasRect = true;
							}
						}
					}
					else if (keyName == "offset")
					{
						tinyxml2::XMLElement* strEl = fk->NextSiblingElement("string");
						if (strEl && strEl->GetText())
						{
							std::string clean = TrimSpaces(strEl->GetText());
							float ox = 0.0f, oy = 0.0f;
							if (sscanf(clean.c_str(), "{%f,%f}", &ox, &oy) == 2)
							{
								sf.offset = Vec2(ox, oy);
							}
						}
					}
					else if (keyName == "sourceSize")
					{
						tinyxml2::XMLElement* strEl = fk->NextSiblingElement("string");
						if (strEl && strEl->GetText())
						{
							std::string clean = TrimSpaces(strEl->GetText());
							float w = 0.0f, h = 0.0f;
							if (sscanf(clean.c_str(), "{%f,%f}", &w, &h) == 2)
							{
								sf.sourceSize = Size(w, h);
							}
						}
					}
				}

				if (hasRect)
				{
					if (sf.sourceSize.w <= 0.0f || sf.sourceSize.h <= 0.0f)
					{
						sf.sourceSize = Size(sf.rect.w, sf.rect.h);
					}
					sf.texture = texture;
					parsedFrames.push_back(sf);
				}
			}
			break;
		}
	}

	if (parsedFrames.empty()) return;

	removePlist(path);
	for (const SpriteFrame& sf : parsedFrames)
	{
		insertFrame(path, sf);
	}
}

void SpriteFrameCache::insertFrame(const std::string& plistKey, const SpriteFrame& frame)
{
	SpriteFrame item = frame;
	if (!plistKey.empty())
	{
		item.sourcePlist = plistKey;
	}

	const std::string key = !item.name.empty() ? item.name : plistKey;
	if (key.empty())
	{
		return;
	}
	if (item.name.empty())
	{
		item.name = key;
	}

	_framesByName[key] = item;

	if (!plistKey.empty())
	{
		auto& order = _frameOrderByPlist[plistKey];
		if (std::find(order.begin(), order.end(), key) == order.end())
		{
			order.push_back(key);
		}
	}
}

const SpriteFrame* SpriteFrameCache::findFrame(const std::string& frameName) const
{
	auto it = _framesByName.find(frameName);
	if (it == _framesByName.end())
	{
		return nullptr;
	}
	return &it->second;
}

size_t SpriteFrameCache::countFramesInPlist(const std::string& plistKey) const
{
	return frameCount(plistKey);
}

std::vector<SpriteFrame> SpriteFrameCache::collectPlistFrames(const std::string& plistKey) const
{
	std::vector<SpriteFrame> result;
	auto it = _frameOrderByPlist.find(plistKey);
	if (it == _frameOrderByPlist.end())
	{
		return result;
	}

	result.reserve(it->second.size());
	for (const auto& frameName : it->second)
	{
		auto frameIt = _framesByName.find(frameName);
		if (frameIt != _framesByName.end())
		{
			result.push_back(frameIt->second);
		}
	}
	return result;
}

void SpriteFrameCache::removePlist(const std::string& plistKey)
{
	auto it = _frameOrderByPlist.find(plistKey);
	if (it == _frameOrderByPlist.end())
	{
		return;
	}

	for (const auto& frameName : it->second)
	{
		auto frameIt = _framesByName.find(frameName);
		if (frameIt != _framesByName.end() && frameIt->second.sourcePlist == plistKey)
		{
			_framesByName.erase(frameIt);
		}
	}

	_frameOrderByPlist.erase(it);
}

void SpriteFrameCache::clear()
{
	_framesByName.clear();
	_frameOrderByPlist.clear();
}

size_t SpriteFrameCache::frameCount(const std::string& plistKey) const
{
	auto it = _frameOrderByPlist.find(plistKey);
	if (it == _frameOrderByPlist.end())
	{
		return 0;
	}
	return it->second.size();
}

const SpriteFrame* SpriteFrameCache::getFrameAt(const std::string& plistKey, size_t index) const
{
	auto it = _frameOrderByPlist.find(plistKey);
	if (it == _frameOrderByPlist.end() || index >= it->second.size())
	{
		return nullptr;
	}
	return findFrame(it->second[index]);
}

ACT_END