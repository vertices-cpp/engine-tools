#include "ActionUI.h"
#include "imgui.h"
#include "stb_image.h"
#include "tinyxml2.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace action_ui_fn
{
	std::string GetFileNameFromPath(const std::string& path)
	{
		const size_t pos = path.find_last_of("/\\");
		if (pos != std::string::npos)
		{
			return path.substr(pos + 1);
		}
		return path;
	}

	std::string TrimSpacesLocal(const std::string& s)
	{
		std::string out;
		out.reserve(s.size());
		for (char c : s)
		{
			if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
			{
				out.push_back(c);
			}
		}
		return out;
	}

	std::string ParsePlistTextureFileName(const std::string& path)
	{
		tinyxml2::XMLDocument doc;
		if (doc.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) return "";

		tinyxml2::XMLElement* plistEl = doc.FirstChildElement("plist");
		tinyxml2::XMLElement* root = plistEl ? plistEl->FirstChildElement("dict") : nullptr;
		if (!root) return "";

		for (tinyxml2::XMLElement* k = root->FirstChildElement("key"); k; k = k->NextSiblingElement("key"))
		{
			if (k->GetText() && std::string(k->GetText()) == "metadata")
			{
				tinyxml2::XMLElement* md = k->NextSiblingElement("dict");
				if (!md) break;
				for (tinyxml2::XMLElement* mk = md->FirstChildElement("key"); mk; mk = mk->NextSiblingElement("key"))
				{
					if (!mk->GetText()) continue;
					const std::string mKey = mk->GetText();
					if (mKey == "textureFileName" || mKey == "realTextureFileName")
					{
						tinyxml2::XMLElement* val = mk->NextSiblingElement("string");
						if (val && val->GetText() && val->GetText()[0] != '\0')
						{
							return val->GetText();
						}
					}
				}
				break;
			}
		}
		return "";
	}

	std::string ParsePlistFirstFrameName(const std::string& path)
	{
		tinyxml2::XMLDocument doc;
		if (doc.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) return "";

		tinyxml2::XMLElement* plistEl = doc.FirstChildElement("plist");
		tinyxml2::XMLElement* root = plistEl ? plistEl->FirstChildElement("dict") : nullptr;
		if (!root) return "";

		for (tinyxml2::XMLElement* k = root->FirstChildElement("key"); k; k = k->NextSiblingElement("key"))
		{
			if (k->GetText() && std::string(k->GetText()) == "frames")
			{
				tinyxml2::XMLElement* framesDict = k->NextSiblingElement("dict");
				if (!framesDict) break;

				for (tinyxml2::XMLElement* e = framesDict->FirstChildElement("key"); e; e = e->NextSiblingElement("key"))
				{
					if (e->GetText() && e->GetText()[0] != '\0')
					{
						return TrimSpacesLocal(e->GetText());
					}
				}
				break;
			}
		}
		return "";
	}

	bool ExtractJsonNumber(const std::string& block, const char* key, float& outVal)
	{
		const std::string pat = std::string("\"") + key + "\"";
		size_t pos = block.find(pat);
		if (pos == std::string::npos) return false;
		pos = block.find(':', pos + pat.size());
		if (pos == std::string::npos) return false;
		++pos;
		while (pos < block.size() && (block[pos] == ' ' || block[pos] == '\t' || block[pos] == '\r' || block[pos] == '\n'))
		{
			++pos;
		}
		char* endPtr = nullptr;
		const double v = std::strtod(block.c_str() + pos, &endPtr);
		if (endPtr == block.c_str() + pos) return false;
		outVal = static_cast<float>(v);
		return true;
	}

	bool ExtractJsonString(const std::string& block, const char* key, std::string& outVal)
	{
		const std::string pat = std::string("\"") + key + "\"";
		size_t pos = block.find(pat);
		if (pos == std::string::npos) return false;
		pos = block.find(':', pos + pat.size());
		if (pos == std::string::npos) return false;
		pos = block.find('"', pos + 1);
		if (pos == std::string::npos) return false;
		++pos;

		std::string res;
		while (pos < block.size())
		{
			const char c = block[pos++];
			if (c == '\\' && pos < block.size())
			{
				const char esc = block[pos++];
				switch (esc)
				{
				case '"':  res.push_back('"'); break;
				case '\\': res.push_back('\\'); break;
				case 'n':  res.push_back('\n'); break;
				case 'r':  res.push_back('\r'); break;
				case 't':  res.push_back('\t'); break;
				default:   res.push_back(esc); break;
				}
			}
			else if (c == '"')
			{
				outVal = res;
				return true;
			}
			else
			{
				res.push_back(c);
			}
		}
		return false;
	}

	std::string EscapeJsonString(const std::string& input)
	{
		std::ostringstream oss;
		for (unsigned char c : input)
		{
			switch (c)
			{
			case '"':  oss << "\\\""; break;
			case '\\': oss << "\\\\"; break;
			case '\b': oss << "\\b";  break;
			case '\f': oss << "\\f";  break;
			case '\n': oss << "\\n";  break;
			case '\r': oss << "\\r";  break;
			case '\t': oss << "\\t";  break;
			default:
				if (c < 0x20)
				{
					oss << "\\u00"
						<< std::hex << std::setw(2) << std::setfill('0')
						<< static_cast<int>(c)
						<< std::dec;
				}
				else
				{
					oss << static_cast<char>(c);
				}
				break;
			}
		}
		return oss.str();
	}

	std::string FormatStepName(size_t index1Based)
	{
		char buf[32];
		std::snprintf(buf, sizeof(buf), "action_%03zu", index1Based);
		return std::string(buf);
	}
}

using namespace action_ui_fn;

ActionUI::ActionUI() = default;

ActionUI::~ActionUI()
{
	_frameCache.clear();
	for (auto& item : _loadedSprites)
	{
		delete item.texture;
		item.texture = nullptr;
	}
	_loadedSprites.clear();
	_texture = nullptr;
}

void ActionUI::init(SDL_Renderer* renderer)
{
	_renderer = renderer;
}

LoadedSpriteItem* ActionUI::GetActiveSpriteItem()
{
	if (_activeSpriteIndex < 0 || _activeSpriteIndex >= static_cast<int>(_loadedSprites.size()))
	{
		return nullptr;
	}
	return &_loadedSprites[_activeSpriteIndex];
}

const LoadedSpriteItem* ActionUI::GetActiveSpriteItem() const
{
	if (_activeSpriteIndex < 0 || _activeSpriteIndex >= static_cast<int>(_loadedSprites.size()))
	{
		return nullptr;
	}
	return &_loadedSprites[_activeSpriteIndex];
}

std::string ActionUI::GetActivePlistKey() const
{
	const LoadedSpriteItem* item = GetActiveSpriteItem();
	return item ? item->path : std::string();
}

void ActionUI::RebuildStepNames(LoadedSpriteItem& item)
{
	for (size_t i = 0; i < item.steps.size(); ++i)
	{
		item.steps[i].name = FormatStepName(i + 1);
	}
}

void ActionUI::AppendStepForItem(LoadedSpriteItem& item, int tick, int frameIndex)
{
	ActionStep step;
	step.tick = std::max(0, tick);

	// 默认以上一个条目的结果为准；若还没有条目，则继承当前精灵/基础状态
	if (!item.steps.empty())
	{
		const ActionStep& prev = item.steps.back();
		step.x = prev.x;
		step.y = prev.y;
		step.scaleX = prev.scaleX;
		step.scaleY = prev.scaleY;
		step.rotation = prev.rotation;
		step.opacity = prev.opacity;
		step.frameIndex = prev.frameIndex;
		step.frameName = prev.frameName;
	}
	else
	{
		step.x = item.state.x;
		step.y = item.state.y;
		step.scaleX = item.state.scaleX;
		step.scaleY = item.state.scaleY;
		step.rotation = item.state.rotation;
		step.opacity = item.state.opacity;
	}

	if (frameIndex >= 0)
	{
		step.frameIndex = frameIndex;
		if (const act2d::SpriteFrame* sf = _frameCache.getFrameAt(item.path, static_cast<size_t>(frameIndex)))
		{
			step.frameName = sf->name;
		}
	}

	item.steps.push_back(step);
	RebuildStepNames(item);
	item.selectedStepIndex = static_cast<int>(item.steps.size()) - 1;
}

void ActionUI::SelectSprite(int index)
{
	if (index < 0 || index >= static_cast<int>(_loadedSprites.size())) return;

	if (LoadedSpriteItem* prevItem = GetActiveSpriteItem())
	{
		prevItem->state = _sprite;
	}

	_activeSpriteIndex = index;
	const LoadedSpriteItem& item = _loadedSprites[_activeSpriteIndex];

	_texture = item.texture;
	_sprite = item.state;
	if (!_sprite.texture)
	{
		_sprite.texture = _texture;
	}

	UpdateSpriteState();
}

void ActionUI::loadPlist(const std::string& path)
{
	if (path.empty() || !_renderer) return;

	const std::string texName = ParsePlistTextureFileName(path);
	const std::string firstFrameName = ParsePlistFirstFrameName(path);

	const size_t slash = path.find_last_of("/\\");
	const std::string baseDir = (slash == std::string::npos) ? "" : path.substr(0, slash + 1);

	Texture2D* tex = nullptr;
	int texW = 0, texH = 0;

	if (!texName.empty())
	{
		const std::string fullPath = baseDir + texName;
		int comp = 0;
		unsigned char* pixels = stbi_load(fullPath.c_str(), &texW, &texH, &comp, 4);
		if (pixels)
		{
			tex = new Texture2D();
			tex->loadRawPixels(_renderer, pixels, texW, texH);
			stbi_image_free(pixels);
		}
	}

	bool fallbackSingleFrame = false;
	if (!tex && !firstFrameName.empty())
	{
		const std::string frame0Path = baseDir + firstFrameName;
		int comp = 0;
		unsigned char* pixels = stbi_load(frame0Path.c_str(), &texW, &texH, &comp, 4);
		if (pixels)
		{
			tex = new Texture2D();
			tex->loadRawPixels(_renderer, pixels, texW, texH);
			stbi_image_free(pixels);
			fallbackSingleFrame = true;
		}
	}

	if (!tex) return;

	// plist 读入与时间解绑，仅按帧顺序存入缓存
	_frameCache.loadPlist(path, tex);
	if (fallbackSingleFrame && _frameCache.frameCount(path) == 0 && texW > 0 && texH > 0)
	{
		act2d::SpriteFrame single;
		single.name = !firstFrameName.empty() ? firstFrameName : GetFileNameFromPath(path);
		single.texture = tex;
		single.rect = Rect(0.0f, 0.0f, static_cast<float>(texW), static_cast<float>(texH));
		single.sourceSize = Size(static_cast<float>(texW), static_cast<float>(texH));
		_frameCache.insertFrame(path, single);
	}

	const size_t frameCount = _frameCache.frameCount(path);
	if (frameCount == 0)
	{
		delete tex;
		return;
	}

	const act2d::SpriteFrame* firstFrame = _frameCache.getFrameAt(path, 0);
	const Rect firstRect = firstFrame ? firstFrame->rect : Rect(0.0f, 0.0f, static_cast<float>(texW), static_cast<float>(texH));
	const Size firstSize = (firstFrame && firstFrame->sourceSize.w > 0.0f && firstFrame->sourceSize.h > 0.0f)
		? firstFrame->sourceSize
		: Size(firstRect.w, firstRect.h);

	LoadedSpriteItem item;
	item.name = GetFileNameFromPath(path);
	item.path = path;
	item.texture = tex;
	item.state.texture = tex;
	item.state.uvRect = firstRect;
	item.state.contentSize = firstSize;
	item.state.x = firstSize.w * 0.5f;
	item.state.y = firstSize.h * 0.5f;
	item.state.saveBaseState();

	// 检测到 plist 多帧：每帧至少占 1 个刻度（1, 2, ..., frameCount），不从 0 起步也不重叠
	for (size_t i = 0; i < frameCount; ++i)
	{
		AppendStepForItem(item, 1, static_cast<int>(i));
	}
	item.selectedStepIndex = 0;
	item.currentTick = 1;

	_loadedSprites.push_back(item);
	_activeSpriteIndex = static_cast<int>(_loadedSprites.size()) - 1;
	LoadedSpriteItem* active = GetActiveSpriteItem();
	_texture = active->texture;
	_sprite = active->state;
	if (!_sprite.texture)
	{
		_sprite.texture = _texture;
	}

	RecalcMaxTick();
	UpdateSpriteState();
}

void ActionUI::loadImage(const std::string& path)
{
	if (!_renderer) return;

	int comp = 0, w = 0, h = 0;
	unsigned char* pixels = stbi_load(path.c_str(), &w, &h, &comp, 4);
	if (!pixels) return;

	Texture2D* tex = new Texture2D();
	tex->loadRawPixels(_renderer, pixels, w, h);
	stbi_image_free(pixels);

	LoadedSpriteItem item;
	item.name = GetFileNameFromPath(path);
	item.path = path;
	item.texture = tex;
	item.state.texture = tex;
	item.state.uvRect = Rect(0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h));
	item.state.contentSize = Size(static_cast<float>(w), static_cast<float>(h));
	item.state.x = w * 0.5f;
	item.state.y = h * 0.5f;
	item.state.saveBaseState();

	AppendStepForItem(item, 0, -1);
	item.maxTick = 0;

	_loadedSprites.push_back(item);
	SelectSprite(static_cast<int>(_loadedSprites.size()) - 1);
}

void ActionUI::RemoveSprite(int index)
{
	if (index < 0 || index >= static_cast<int>(_loadedSprites.size())) return;

	const bool deletingActive = (index == _activeSpriteIndex);
	const std::string plistKey = _loadedSprites[index].path;
	Texture2D* texToDelete = _loadedSprites[index].texture;

	_frameCache.removePlist(plistKey);

	if (_texture == texToDelete)
	{
		_texture = nullptr;
	}
	if (_sprite.texture == texToDelete)
	{
		_sprite.texture = nullptr;
	}
	if (texToDelete)
	{
		delete texToDelete;
	}

	_loadedSprites.erase(_loadedSprites.begin() + index);

	if (_loadedSprites.empty())
	{
		_activeSpriteIndex = -1;
		_sprite = Sprite{};
		UpdateSpriteState();
		return;
	}

	if (deletingActive)
	{
		const int nextIdx = std::min(index, static_cast<int>(_loadedSprites.size()) - 1);
		_activeSpriteIndex = -1;
		SelectSprite(nextIdx);
	}
	else if (index < _activeSpriteIndex)
	{
		--_activeSpriteIndex;
	}
}

void ActionUI::loadJson(const std::string& path)
{
	std::ifstream ifs(path.c_str(), std::ios::in);
	if (!ifs.is_open()) return;

	std::ostringstream ss;
	ss << ifs.rdbuf();
	const std::string content = ss.str();
	if (content.empty()) return;

	LoadedSpriteItem* item = GetActiveSpriteItem();
	if (!item) return;

	const size_t spritePos = content.find("\"sprite\"");
	if (spritePos != std::string::npos)
	{
		const size_t spStart = content.find('{', spritePos);
		const size_t spEnd = (spStart != std::string::npos) ? content.find('}', spStart) : std::string::npos;
		if (spStart != std::string::npos && spEnd != std::string::npos)
		{
			const std::string spBlock = content.substr(spStart, spEnd - spStart + 1);
			float val = 0.0f;
			if (ExtractJsonNumber(spBlock, "baseX", val)) _sprite.baseX = val;
			if (ExtractJsonNumber(spBlock, "baseY", val)) _sprite.baseY = val;
			if (ExtractJsonNumber(spBlock, "baseScaleX", val)) _sprite.baseScaleX = val;
			if (ExtractJsonNumber(spBlock, "baseScaleY", val)) _sprite.baseScaleY = val;
			if (ExtractJsonNumber(spBlock, "baseRotation", val)) _sprite.baseRotation = val;
			if (ExtractJsonNumber(spBlock, "baseOpacity", val))
			{
				_sprite.baseOpacity = static_cast<uint8_t>(std::max(0.0f, std::min(255.0f, val)));
			}
		}
	}

	item->steps.clear();
	item->selectedStepIndex = -1;

	const size_t stepsPos = content.find("\"steps\"");
	if (stepsPos != std::string::npos)
	{
		const size_t arrStart = content.find('[', stepsPos);
		if (arrStart != std::string::npos)
		{
			int depth = 0;
			bool inString = false;
			bool escape = false;
			size_t objStart = std::string::npos;

			for (size_t i = arrStart + 1; i < content.size(); ++i)
			{
				const char c = content[i];
				if (inString)
				{
					if (escape) escape = false;
					else if (c == '\\') escape = true;
					else if (c == '"') inString = false;
					continue;
				}
				if (c == '"')
				{
					inString = true;
					continue;
				}
				if (c == '{')
				{
					if (depth == 0) objStart = i;
					++depth;
				}
				else if (c == '}')
				{
					--depth;
					if (depth == 0 && objStart != std::string::npos)
					{
						const std::string block = content.substr(objStart, i - objStart + 1);
						ActionStep step;
						float numVal = 0.0f;
						std::string strVal;

						if (ExtractJsonNumber(block, "tick", numVal)) {
							step.tick = std::max(0, std::min(99999, static_cast<int>(numVal)));
						}
						if (ExtractJsonNumber(block, "x", numVal)) step.x = numVal;
						if (ExtractJsonNumber(block, "y", numVal)) step.y = numVal;
						if (ExtractJsonNumber(block, "scaleX", numVal)) step.scaleX = numVal;
						if (ExtractJsonNumber(block, "scaleY", numVal)) step.scaleY = numVal;
						if (ExtractJsonNumber(block, "rotation", numVal)) step.rotation = numVal;
						if (ExtractJsonNumber(block, "opacity", numVal))
						{
							step.opacity = static_cast<uint8_t>(std::max(0.0f, std::min(255.0f, numVal)));
						}
						if (ExtractJsonNumber(block, "frameIndex", numVal)) step.frameIndex = static_cast<int>(numVal);
						if (ExtractJsonString(block, "frameName", strVal)) step.frameName = strVal;

						item->steps.push_back(step);
						objStart = std::string::npos;
					}
				}
				else if (c == ']' && depth == 0)
				{
					break;
				}
			}
		}
	}

	RebuildStepNames(*item);
	item->selectedStepIndex = item->steps.empty() ? -1 : 0;
	item->currentTick = 0;
	item->isPlaying = false;
	item->tickAccum = 0.0f;
	RecalcMaxTick();
	UpdateSpriteState();
}

void ActionUI::SaveToJson(const std::string& path)
{
	std::ofstream ofs(path.c_str(), std::ios::out | std::ios::trunc);
	if (!ofs.is_open()) return;

	const LoadedSpriteItem* item = GetActiveSpriteItem();

	ofs << std::fixed << std::setprecision(4);
	ofs << "{\n";

	ofs << "  \"sprite\": {\n";
	ofs << "    \"name\": \"" << EscapeJsonString(item ? item->name : "") << "\",\n";
	ofs << "    \"path\": \"" << EscapeJsonString(item ? item->path : "") << "\",\n";
	ofs << "    \"visible\": " << (_sprite.visible ? "true" : "false") << ",\n";
	ofs << "    \"baseX\": " << _sprite.baseX << ",\n";
	ofs << "    \"baseY\": " << _sprite.baseY << ",\n";
	ofs << "    \"baseScaleX\": " << _sprite.baseScaleX << ",\n";
	ofs << "    \"baseScaleY\": " << _sprite.baseScaleY << ",\n";
	ofs << "    \"baseRotation\": " << _sprite.baseRotation << ",\n";
	ofs << "    \"baseOpacity\": " << static_cast<int>(_sprite.baseOpacity) << ",\n";
	ofs << "    \"x\": " << _sprite.x << ",\n";
	ofs << "    \"y\": " << _sprite.y << ",\n";
	ofs << "    \"scaleX\": " << _sprite.scaleX << ",\n";
	ofs << "    \"scaleY\": " << _sprite.scaleY << ",\n";
	ofs << "    \"rotation\": " << _sprite.rotation << ",\n";
	ofs << "    \"opacity\": " << static_cast<int>(_sprite.opacity) << "\n";
	ofs << "  },\n";

	ofs << "  \"steps\": [";
	if (item && !item->steps.empty())
	{
		ofs << "\n";
		for (size_t i = 0; i < item->steps.size(); ++i)
		{
			const ActionStep& s = item->steps[i];
			ofs << "    {\n"
				<< "      \"name\": \"" << EscapeJsonString(s.name) << "\",\n"
				<< "      \"tick\": " << s.tick << ",\n"
				<< "      \"x\": " << s.x << ",\n"
				<< "      \"y\": " << s.y << ",\n"
				<< "      \"scaleX\": " << s.scaleX << ",\n"
				<< "      \"scaleY\": " << s.scaleY << ",\n"
				<< "      \"rotation\": " << s.rotation << ",\n"
				<< "      \"opacity\": " << static_cast<int>(s.opacity) << ",\n"
				<< "      \"frameIndex\": " << s.frameIndex << ",\n"
				<< "      \"frameName\": \"" << EscapeJsonString(s.frameName) << "\"\n"
				<< "    }";
			if (i + 1 < item->steps.size()) ofs << ",";
			ofs << "\n";
		}
		ofs << "  ";
	}
	ofs << "]\n";

	ofs << "}\n";
	ofs.flush();
}

void ActionUI::update(float dt)
{
	LoadedSpriteItem* item = GetActiveSpriteItem();
	if (!item || !item->isPlaying) return;

	if (item->maxTick <= 0 || item->maxTick > 99999)
	{
		item->currentTick = 0;
		item->isPlaying = false;
		item->tickAccum = 0.0f;
		UpdateSpriteState();
		return;
	}

	const float stepInterval = 1.0f / std::max(1.0f, _ticksPerSecond * std::max(0.1f, _playSpeed));
	item->tickAccum += std::max(0.0f, dt);

	bool changed = false;
	while (item->tickAccum >= stepInterval)
	{
		item->tickAccum -= stepInterval;
		if (item->currentTick < item->maxTick)
		{
			++item->currentTick;
			changed = true;
		}
		else
		{
			// 只播放一遍：播到末尾后停止，并将进度条（currentTick）移回开始（0）
			item->currentTick = 0;
			item->isPlaying = false;
			item->tickAccum = 0.0f;
			changed = true;
			break;
		}
	}

	if (changed)
	{
		UpdateSpriteState();
	}
}

void ActionUI::UpdateSpriteState()
{
	LoadedSpriteItem* item = GetActiveSpriteItem();
	if (!item)
	{
		_sprite.resetToBaseState();
		return;
	}

	item->state.baseX = _sprite.baseX;
	item->state.baseY = _sprite.baseY;
	item->state.baseScaleX = _sprite.baseScaleX;
	item->state.baseScaleY = _sprite.baseScaleY;
	item->state.baseRotation = _sprite.baseRotation;
	item->state.baseOpacity = _sprite.baseOpacity;
	item->state.baseAnchorX = _sprite.baseAnchorX;
	item->state.baseAnchorY = _sprite.baseAnchorY;
	item->state.texture = item->texture;

	const std::string plistKey = item->path;
	const size_t totalFrames = !plistKey.empty() ? _frameCache.frameCount(plistKey) : 0;

	if (item->manualPreviewFrame && totalFrames > 0)
	{
		_sprite = item->state;
		_sprite.resetToBaseState();
		item->previewFrameIndex = std::max(0, std::min(item->previewFrameIndex, static_cast<int>(totalFrames) - 1));
		if (const act2d::SpriteFrame* sf = _frameCache.getFrameAt(plistKey, static_cast<size_t>(item->previewFrameIndex)))
		{
			if (sf->texture) _sprite.texture = sf->texture;
			_sprite.uvRect = sf->rect;
			_sprite.contentSize = (sf->sourceSize.w > 0.0f && sf->sourceSize.h > 0.0f)
				? sf->sourceSize
				: Size(sf->rect.w, sf->rect.h);
			_sprite.renderOffsetX = sf->offset.x;
			_sprite.renderOffsetY = sf->offset.y;
		}
		item->state = _sprite;
		return;
	}

	EvaluateActionSteps(
		item->currentTick,
		item->state,
		item->steps,
		&_frameCache,
		plistKey,
		_sprite);

	item->state = _sprite;
}

void ActionUI::RecalcMaxTick()
{
	LoadedSpriteItem* item = GetActiveSpriteItem();
	if (!item) return;

	if (item->steps.empty())
	{
		item->maxTick = 0;
		item->currentTick = 0;
		item->isPlaying = false;
		item->tickAccum = 0.0f;
		return;
	}

	int sumTick = 0;
	for (const auto& step : item->steps)
	{
		// 每个动作条目至少占 1 个刻度
		const int safeTick = std::max(1, std::min(step.tick, 99999));
		if (sumTick > 99999 - safeTick)
		{
			sumTick = 99999;
			break;
		}
		sumTick += safeTick;
	}

	item->maxTick = sumTick;
	if (item->currentTick > item->maxTick)
	{
		item->currentTick = item->maxTick;
	}
}


void ActionUI::drawUI()
{
	ImGuiIO& io = ImGui::GetIO();

	ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
	ImGui::SetNextWindowSize(ImVec2(std::max(240.0f, io.DisplaySize.x), std::max(240.0f, io.DisplaySize.y)));
	ImGui::Begin("MainWindow", nullptr,
		ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
		ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

	const float totalW = std::max(240.0f, ImGui::GetContentRegionAvail().x);
	const float totalH = std::max(160.0f, ImGui::GetContentRegionAvail().y);
	const float splitterSize = 32.0f;
	const float minSideW = 100.0f;
	const float minCenterW = 80.0f;

	const float maxSideSum = std::max(minSideW * 2.0f, totalW - minCenterW - splitterSize * 2.0f);
	if (_leftPanelW + _rightPanelW > maxSideSum)
	{
		const float scale = maxSideSum / (_leftPanelW + _rightPanelW);
		_leftPanelW = std::max(minSideW, _leftPanelW * scale);
		_rightPanelW = std::max(minSideW, _rightPanelW * scale);
	}

	_timelineH = std::max(115.0f, std::min(_timelineH, std::max(115.0f, totalH - 150.0f)));

	const float topAreaH = std::max(80.0f, totalH - _timelineH - splitterSize);
	const float centerW = std::max(minCenterW, totalW - _leftPanelW - _rightPanelW - splitterSize * 2.0f);

	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

	ImGui::BeginChild("LeftPanel", ImVec2(_leftPanelW, topAreaH), true);
	DrawLeftPanel();
	ImGui::EndChild();

	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
	{
		const ImVec2 spPos = ImGui::GetCursorScreenPos();
		ImGui::Button("##vsplitter_left", ImVec2(splitterSize, topAreaH));
		ImGui::GetWindowDrawList()->AddLine(
			ImVec2(spPos.x + splitterSize * 0.5f, spPos.y + 16.0f),
			ImVec2(spPos.x + splitterSize * 0.5f, spPos.y + topAreaH - 16.0f),
			IM_COL32(120, 120, 130, 220), 2.0f);
	}
	ImGui::PopStyleColor(3);
	if (ImGui::IsItemActive())
	{
		_leftPanelW += io.MouseDelta.x;
		_leftPanelW = std::max(minSideW, std::min(_leftPanelW, totalW - _rightPanelW - minCenterW - splitterSize * 2.0f));
	}
	if (ImGui::IsItemHovered() || ImGui::IsItemActive())
	{
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
	}

	ImGui::SameLine();
	ImGui::BeginChild("CenterCanvas", ImVec2(centerW, topAreaH), true,
		ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	DrawCenterCanvas();
	ImGui::EndChild();

	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
	{
		const ImVec2 spPos = ImGui::GetCursorScreenPos();
		ImGui::Button("##vsplitter_right", ImVec2(splitterSize, topAreaH));
		ImGui::GetWindowDrawList()->AddLine(
			ImVec2(spPos.x + splitterSize * 0.5f, spPos.y + 16.0f),
			ImVec2(spPos.x + splitterSize * 0.5f, spPos.y + topAreaH - 16.0f),
			IM_COL32(120, 120, 130, 220), 2.0f);
	}
	ImGui::PopStyleColor(3);
	if (ImGui::IsItemActive())
	{
		_rightPanelW -= io.MouseDelta.x;
		_rightPanelW = std::max(minSideW, std::min(_rightPanelW, totalW - _leftPanelW - minCenterW - splitterSize * 2.0f));
	}
	if (ImGui::IsItemHovered() || ImGui::IsItemActive())
	{
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
	}

	ImGui::SameLine();
	ImGui::BeginChild("RightPanel", ImVec2(_rightPanelW, topAreaH), true);
	DrawRightPanel();
	ImGui::EndChild();

	ImGui::PopStyleVar();

	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
	{
		const ImVec2 spPos = ImGui::GetCursorScreenPos();
		ImGui::Button("##hsplitter_timeline", ImVec2(totalW, splitterSize));
		ImGui::GetWindowDrawList()->AddLine(
			ImVec2(spPos.x + 16.0f, spPos.y + splitterSize * 0.5f),
			ImVec2(spPos.x + totalW - 16.0f, spPos.y + splitterSize * 0.5f),
			IM_COL32(120, 120, 130, 220), 2.0f);
	}
	ImGui::PopStyleColor(3);
	if (ImGui::IsItemActive())
	{
		_timelineH -= io.MouseDelta.y;
		_timelineH = std::max(90.0f, std::min(_timelineH, totalH - 130.0f));
	}
	if (ImGui::IsItemHovered() || ImGui::IsItemActive())
	{
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
	}

	ImGui::BeginChild("Timeline", ImVec2(totalW, _timelineH), true);
	DrawBottomTimeline();
	ImGui::EndChild();

	ImGui::End();

	if (_fileDialog.Display())
	{
		const std::string& chosen = _fileDialog.GetFilePath();
		if (!chosen.empty())
		{
			if (_dialogMode == FileDialogMode::Image) loadImage(chosen);
			else if (_dialogMode == FileDialogMode::Plist) loadPlist(chosen);
			else if (_dialogMode == FileDialogMode::Json) loadJson(chosen);
		}
		_dialogMode = FileDialogMode::None;
	}
	else if (!_fileDialog.IsOpen())
	{
		_dialogMode = FileDialogMode::None;
	}
}

void ActionUI::DrawLeftPanel()
{
	const float w = ImGui::GetContentRegionAvail().x;
	const float btnH = 46.0f;
	const ImVec2 fullBtn(w, btnH);
	const ImVec2 halfBtn(std::max(50.0f, (w - ImGui::GetStyle().ItemSpacing.x) * 0.5f), btnH);

	ImGui::Text("Mode");
	ImGui::Separator();
	const bool is2dx = (_coordMode == CoordMode::Cocos2dx);
	if (ImGui::Button(is2dx ? "[2dx]" : "2dx", halfBtn))
	{
		_coordMode = CoordMode::Cocos2dx;
		UpdateSpriteState();
	}
	ImGui::SameLine();
	const bool isSdl = (_coordMode == CoordMode::SDL);
	if (ImGui::Button(isSdl ? "[SDL]" : "SDL", halfBtn))
	{
		_coordMode = CoordMode::SDL;
		UpdateSpriteState();
	}

	ImGui::Spacing();

	ImGui::Text("Load Resource");
	ImGui::Separator();

	if (ImGui::Button("Load Image", fullBtn))
	{
		_dialogMode = FileDialogMode::Image;
		_fileDialog.Open("Select Image", ".png,.jpg,.jpeg,.bmp");
	}
	if (ImGui::Button("Load Plist", fullBtn))
	{
		_dialogMode = FileDialogMode::Plist;
		_fileDialog.Open("Select Plist", ".plist");
	}
	if (ImGui::Button("Load JSON", fullBtn))
	{
		_dialogMode = FileDialogMode::Json;
		_fileDialog.Open("Select JSON", ".json");
	}

	ImGui::Spacing();

	ImGui::Text("Loaded Sprites (%d)", static_cast<int>(_loadedSprites.size()));
	ImGui::Separator();
	ImGui::BeginChild("##loaded_sprites_list", ImVec2(0, 0), true);
	for (int i = 0; i < static_cast<int>(_loadedSprites.size()); ++i)
	{
		const auto& sp = _loadedSprites[i];
		const size_t spFrames = _frameCache.frameCount(sp.path);
		ImGui::PushID(i);
		const bool selected = (i == _activeSpriteIndex);
		const std::string title = selected ? ("[Active] " + sp.name) : sp.name;

		if (ImGui::Selectable(title.c_str(), selected, 0, ImVec2(ImGui::GetContentRegionAvail().x - 46.0f, 0.0f)))
		{
			SelectSprite(i);
		}
		ImGui::SameLine();
		if (ImGui::SmallButton("Del"))
		{
			RemoveSprite(i);
			ImGui::PopID();
			break;
		}

		ImGui::TextDisabled("Steps: %zu | Tick: %d/%d", sp.steps.size(), sp.currentTick, sp.maxTick);
		if (spFrames > 0)
		{
			ImGui::TextDisabled("Plist Frames: %zu", spFrames);
		}
		ImGui::TextWrapped("Path: %s", sp.path.c_str());
		ImGui::Separator();
		ImGui::PopID();
	}
	ImGui::EndChild();
}

void ActionUI::DrawCenterCanvas()
{
	ImGui::SetNextItemWidth(200.0f);
	if (ImGui::SliderFloat("Zoom", &_viewScale, 0.1f, 10.0f, "%.2fx"))
	{
		_viewOffsetX = 0.0f;
		_viewOffsetY = 0.0f;
	}
	ImGui::SameLine();
	if (ImGui::Button("Reset"))
	{
		_viewScale = 1.0f;
		_viewOffsetX = 0.0f;
		_viewOffsetY = 0.0f;
	}
	ImGui::Separator();

	const ImVec2 canvasPos = ImGui::GetCursorScreenPos();
	const ImVec2 canvasSize = ImGui::GetContentRegionAvail();
	if (canvasSize.x <= 1.0f || canvasSize.y <= 1.0f) return;

	ImGui::InvisibleButton("##action_canvas", canvasSize);
	ImDrawList* drawList = ImGui::GetWindowDrawList();

	drawList->AddRectFilled(
		canvasPos,
		ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
		IM_COL32(28, 30, 36, 255));

	const bool is2dx = (_coordMode == CoordMode::Cocos2dx);
	const float pad = 16.0f;
	const float baseOriginX = canvasPos.x + pad;
	const float baseOriginY = is2dx ? (canvasPos.y + canvasSize.y - pad) : (canvasPos.y + pad);
	const float ySign = is2dx ? -1.0f : 1.0f;

	const float originX = baseOriginX + _viewOffsetX;
	const float originY = baseOriginY + _viewOffsetY;

	const float lineX = std::max(canvasPos.x, std::min(originX, canvasPos.x + canvasSize.x));
	const float lineY = std::max(canvasPos.y, std::min(originY, canvasPos.y + canvasSize.y));
	drawList->AddLine(
		ImVec2(canvasPos.x, lineY),
		ImVec2(canvasPos.x + canvasSize.x, lineY),
		IM_COL32(255, 255, 255, 95), 1.5f);
	drawList->AddLine(
		ImVec2(lineX, canvasPos.y),
		ImVec2(lineX, canvasPos.y + canvasSize.y),
		IM_COL32(255, 255, 255, 95), 1.5f);

	if (ImGui::IsItemHovered())
	{
		if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) || ImGui::IsMouseDragging(ImGuiMouseButton_Right))
		{
			const ImVec2 delta = ImGui::GetIO().MouseDelta;
			_viewOffsetX += delta.x;
			_viewOffsetY += delta.y;
		}
		const float wheel = ImGui::GetIO().MouseWheel;
		if (wheel != 0.0f)
		{
			const float oldScale = _viewScale;
			_viewScale = std::max(0.1f, std::min(_viewScale * (wheel > 0.0f ? 1.1f : 0.9f), 16.0f));
			const ImVec2 mousePos = ImGui::GetIO().MousePos;
			const float mx = mousePos.x - baseOriginX;
			const float my = mousePos.y - baseOriginY;
			_viewOffsetX = mousePos.x - baseOriginX - mx * (_viewScale / oldScale);
			_viewOffsetY = mousePos.y - baseOriginY - my * (_viewScale / oldScale);
		}
	}

	const float anchorX = std::max(0.0f, std::min(_sprite.anchorX, 1.0f));
	const float anchorY = std::max(0.0f, std::min(_sprite.anchorY, 1.0f));
	const float baseW = (_sprite.contentSize.w > 0.0f) ? _sprite.contentSize.w : 48.0f;
	const float baseH = (_sprite.contentSize.h > 0.0f) ? _sprite.contentSize.h : 48.0f;
	const float w = std::max(12.0f, baseW * _sprite.scaleX * _viewScale);
	const float h = std::max(12.0f, baseH * _sprite.scaleY * _viewScale);

	const float rad = _sprite.rotation * (3.14159265358979323846f / 180.0f);
	const float cosR = std::cos(rad);
	const float sinR = std::sin(rad);

	const float anchorScreenX = originX + _sprite.x * _viewScale;
	const float anchorScreenY = originY + _sprite.y * ySign * _viewScale;

	// renderOffsetX / renderOffsetY 仅参与渲染偏移补偿
	const float offX = _sprite.renderOffsetX * _viewScale;
	const float offY = _sprite.renderOffsetY * ySign * _viewScale;

	const float xLeft = -anchorX * w + offX;
	const float xRight = (1.0f - anchorX) * w + offX;
	const float yTop = (is2dx ? (-(1.0f - anchorY) * h) : (-anchorY * h)) + offY;
	const float yBot = (is2dx ? (anchorY * h) : ((1.0f - anchorY) * h)) + offY;

	const ImVec2 localCorners[4] = {
		ImVec2(xLeft,  yTop),
		ImVec2(xRight, yTop),
		ImVec2(xRight, yBot),
		ImVec2(xLeft,  yBot)
	};

	ImVec2 p[4];
	for (int i = 0; i < 4; ++i)
	{
		p[i] = ImVec2(
			localCorners[i].x * cosR - localCorners[i].y * sinR + anchorScreenX,
			localCorners[i].x * sinR + localCorners[i].y * cosR + anchorScreenY);
	}

	Texture2D* renderTex = _sprite.texture ? _sprite.texture : _texture;
	if (renderTex && renderTex->getTexture())
	{
		const float rawTexW = (renderTex->getWidth() > 0) ? static_cast<float>(renderTex->getWidth()) : baseW;
		const float rawTexH = (renderTex->getHeight() > 0) ? static_cast<float>(renderTex->getHeight()) : baseH;
		float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
		if (rawTexW > 0.0f && rawTexH > 0.0f && _sprite.uvRect.w > 0.0f && _sprite.uvRect.h > 0.0f)
		{
			u0 = std::max(0.0f, std::min(_sprite.uvRect.x / rawTexW, 1.0f));
			v0 = std::max(0.0f, std::min(_sprite.uvRect.y / rawTexH, 1.0f));
			u1 = std::max(0.0f, std::min((_sprite.uvRect.x + _sprite.uvRect.w) / rawTexW, 1.0f));
			v1 = std::max(0.0f, std::min((_sprite.uvRect.y + _sprite.uvRect.h) / rawTexH, 1.0f));
		}
		drawList->AddImageQuad(
			(ImTextureID)(intptr_t)renderTex->getTexture(),
			p[0], p[1], p[2], p[3],
			ImVec2(u0, v0), ImVec2(u1, v0), ImVec2(u1, v1), ImVec2(u0, v1),
			IM_COL32(255, 255, 255, _sprite.opacity));
	}
	else
	{
		drawList->AddQuadFilled(p[0], p[1], p[2], p[3], IM_COL32(70, 120, 180, 90));
	}
	drawList->AddQuad(p[0], p[1], p[2], p[3], IM_COL32(64, 180, 255, 220), 1.5f);

	drawList->AddCircle(ImVec2(anchorScreenX, anchorScreenY), 8.0f, IM_COL32(255, 80, 80, 255), 12, 2.0f);
	drawList->AddLine(ImVec2(anchorScreenX - 12, anchorScreenY), ImVec2(anchorScreenX + 12, anchorScreenY), IM_COL32(255, 80, 80, 255), 1.0f);
	drawList->AddLine(ImVec2(anchorScreenX, anchorScreenY - 12), ImVec2(anchorScreenX, anchorScreenY + 12), IM_COL32(255, 80, 80, 255), 1.0f);

	const float distToAnchor = std::hypot(ImGui::GetIO().MousePos.x - anchorScreenX, ImGui::GetIO().MousePos.y - anchorScreenY);
	const bool isAnchorHovered = (distToAnchor < 15.0f);

	if (ImGui::IsItemActive())
	{
		if (isAnchorHovered)
		{
			const ImVec2 delta = ImGui::GetIO().MouseDelta;
			const float localDeltaX = delta.x * cosR + delta.y * sinR;
			const float localDeltaY = (-delta.x * sinR + delta.y * cosR) * ySign;

			_sprite.anchorX = std::max(0.0f, std::min(_sprite.anchorX + localDeltaX / w, 1.0f));
			_sprite.anchorY = std::max(0.0f, std::min(_sprite.anchorY + localDeltaY / h, 1.0f));
			_sprite.baseAnchorX = _sprite.anchorX;
			_sprite.baseAnchorY = _sprite.anchorY;
			UpdateSpriteState();
		}
		else if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
		{
			const ImVec2 dragDelta = ImGui::GetIO().MouseDelta;
			_sprite.x += dragDelta.x / _viewScale;
			_sprite.y += (dragDelta.y * ySign) / _viewScale;
			_sprite.baseX = _sprite.x;
			_sprite.baseY = _sprite.y;
			UpdateSpriteState();
		}
	}
}

void ActionUI::DrawRightPanel()
{
	ImGui::BeginChild("##right_panel", ImVec2(0, 0), true);

	LoadedSpriteItem* item = GetActiveSpriteItem();
	if (!item)
	{
		ImGui::TextDisabled("No Sprite Selected");
		ImGui::EndChild();
		return;
	}

	bool stateDirty = false;

	ImGui::SeparatorText("Base State (Init)");
	stateDirty |= ImGui::DragFloat("Base X", &_sprite.baseX, 1.0f);
	stateDirty |= ImGui::DragFloat("Base Y", &_sprite.baseY, 1.0f);
	stateDirty |= ImGui::DragFloat("Base ScaleX", &_sprite.baseScaleX, 0.05f, 0.1f, 10.0f);
	stateDirty |= ImGui::DragFloat("Base ScaleY", &_sprite.baseScaleY, 0.05f, 0.1f, 10.0f);
	stateDirty |= ImGui::DragFloat("Base Rot", &_sprite.baseRotation, 1.0f, -360.0f, 360.0f);

	int baseOp = static_cast<int>(_sprite.baseOpacity);
	if (ImGui::SliderInt("Base Opacity", &baseOp, 0, 255))
	{
		_sprite.baseOpacity = static_cast<uint8_t>(baseOp);
		stateDirty = true;
	}

	ImGui::SeparatorText("Live State (Read-Only)");
	ImGui::Text("Pos: X=%.1f, Y=%.1f", _sprite.x, _sprite.y);
	ImGui::Text("Scale: X=%.2f, Y=%.2f", _sprite.scaleX, _sprite.scaleY);
	ImGui::Text("Rot: %.1f | Opacity: %d", _sprite.rotation, static_cast<int>(_sprite.opacity));

	const size_t frameCount = !item->path.empty() ? _frameCache.frameCount(item->path) : 0;
	if (frameCount > 0)
	{
		ImGui::SeparatorText("Plist Preview");
		item->previewFrameIndex = std::max(0, std::min(item->previewFrameIndex, static_cast<int>(frameCount) - 1));
		if (ImGui::SliderInt("Preview Frame", &item->previewFrameIndex, 0, static_cast<int>(frameCount) - 1))
		{
			item->manualPreviewFrame = true;
			stateDirty = true;
		}
		if (const act2d::SpriteFrame* pf = _frameCache.getFrameAt(item->path, static_cast<size_t>(item->previewFrameIndex)))
		{
			ImGui::Text("Frame Name: %s", pf->name.c_str());
		}
	}

	ImGui::SeparatorText("Steps (action_001 ~ n)");
	const float availW = ImGui::GetContentRegionAvail().x;
	const ImVec2 halfBtnSize(std::max(60.0f, (availW - ImGui::GetStyle().ItemSpacing.x) * 0.5f), 0.0f);
	const ImVec2 fullBtnSize(availW, 0.0f);

	if (ImGui::Button("Add Step", halfBtnSize))
	{
		const int defaultFrame = (frameCount > 0)
			? std::max(0, std::min(item->previewFrameIndex, static_cast<int>(frameCount) - 1))
			: -1;
		AppendStepForItem(*item, item->currentTick, defaultFrame);
		RecalcMaxTick();
		stateDirty = true;
	}
	ImGui::SameLine();
	if (ImGui::Button("Remove Step", halfBtnSize))
	{
		if (item->selectedStepIndex >= 0 && item->selectedStepIndex < static_cast<int>(item->steps.size()))
		{
			item->steps.erase(item->steps.begin() + item->selectedStepIndex);
			RebuildStepNames(*item);
			if (item->steps.empty())
			{
				item->selectedStepIndex = -1;
			}
			else if (item->selectedStepIndex >= static_cast<int>(item->steps.size()))
			{
				item->selectedStepIndex = static_cast<int>(item->steps.size()) - 1;
			}
			RecalcMaxTick();
			stateDirty = true;
		}
	}

	ImGui::BeginChild("##step_list", ImVec2(0, 130.0f), true);
	for (size_t i = 0; i < item->steps.size(); ++i)
	{
		const ActionStep& s = item->steps[i];
		char label[128];
		std::snprintf(label, sizeof(label), "%s [Tick %d]", s.name.c_str(), s.tick);
		if (ImGui::Selectable(label, item->selectedStepIndex == static_cast<int>(i)))
		{
			item->selectedStepIndex = static_cast<int>(i);
			item->manualPreviewFrame = false;
			item->currentTick = s.tick;
			stateDirty = true;
		}
	}
	ImGui::EndChild();

	if (item->selectedStepIndex >= 0 && item->selectedStepIndex < static_cast<int>(item->steps.size()))
	{
		ActionStep& step = item->steps[item->selectedStepIndex];
		ImGui::SeparatorText("Selected Step");
		ImGui::Text("Name: %s", step.name.c_str());
		ImGui::Text("Texture: %s", item->name.c_str());

		// 不要让它随着 maxTick 无限翻倍，强制限制在 99999
		const int dynTickMax = std::min(99999, std::max(10, std::max(item->maxTick * 2, step.tick * 2)));
		if (ImGui::SliderInt("Tick", &step.tick, 0, dynTickMax))
		{
			// ★ 修复 3：强制限制 Step 的 Tick 值
			step.tick = std::max(0, std::min(step.tick, 99999));
			RecalcMaxTick();
			stateDirty = true;
		}



		stateDirty |= ImGui::DragFloat("X", &step.x, 1.0f);
		stateDirty |= ImGui::DragFloat("Y", &step.y, 1.0f);
		stateDirty |= ImGui::DragFloat("Scale X", &step.scaleX, 0.05f, 0.05f, 10.0f);
		stateDirty |= ImGui::DragFloat("Scale Y", &step.scaleY, 0.05f, 0.05f, 10.0f);
		stateDirty |= ImGui::DragFloat("Rotation", &step.rotation, 1.0f, -360.0f, 360.0f);

		int op = static_cast<int>(step.opacity);
		if (ImGui::SliderInt("Opacity", &op, 0, 255))
		{
			step.opacity = static_cast<uint8_t>(op);
			stateDirty = true;
		}

		if (frameCount > 0)
		{
			int fIdx = std::max(0, std::min(step.frameIndex, static_cast<int>(frameCount) - 1));
			if (ImGui::SliderInt("Frame Index", &fIdx, 0, static_cast<int>(frameCount) - 1))
			{
				step.frameIndex = fIdx;
				if (const act2d::SpriteFrame* sf = _frameCache.getFrameAt(item->path, static_cast<size_t>(fIdx)))
				{
					step.frameName = sf->name;
				}
				stateDirty = true;
			}
			ImGui::Text("Cut Frame: %s", step.frameName.empty() ? "(None)" : step.frameName.c_str());
		}
	}

	ImGui::Separator();
	if (ImGui::Button("Export JSON", fullBtnSize))
	{
		SaveToJson("action_export.json");
	}

	if (stateDirty)
	{
		UpdateSpriteState();
	}
	ImGui::EndChild();
}
void ActionUI::DrawBottomTimeline()
{
	LoadedSpriteItem* item = GetActiveSpriteItem();
	const bool hasTicks = (item && item->maxTick > 0);

	// 1. Play / Pause 按钮
	ImGui::BeginDisabled(!hasTicks);
	if (ImGui::Button(item && item->isPlaying ? "Pause" : "Play", ImVec2(60.0f, 30.0f)))
	{
		if (item)
		{
			item->isPlaying = !item->isPlaying;
			item->manualPreviewFrame = false;
		}
	}
	ImGui::EndDisabled();

	// 2. Speed 输入框（缩短宽度）
	ImGui::SameLine();
	ImGui::SetNextItemWidth(80.0f);
	ImGui::DragFloat("Speed", &_playSpeed, 0.1f, 0.1f, 5.0f, "%.2fx");

	// 3. Max 信息紧跟在 Speed 后面（也可以放到最右边，这里顺着排）
	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::Text("Max: %d", item ? item->maxTick : 0);

	// 4. Tick 滑动条（占据剩余的整行空间）
	ImGui::SameLine();
	int maxT = item ? item->maxTick : 0;
	int curT = item ? item->currentTick : 0;
	curT = std::max(0, std::min(curT, maxT));

	// 让滑动条自动填满剩余的所有宽度
	ImGui::SetNextItemWidth(-1.0f);
	ImGui::BeginDisabled(!item);
	if (ImGui::SliderInt("##tick_slider", &curT, 0, std::max(0, maxT), "Tick: %d"))
	{
		if (item)
		{
			item->currentTick = curT;
			item->manualPreviewFrame = false;
			UpdateSpriteState();
		}
	}
	ImGui::EndDisabled();
}