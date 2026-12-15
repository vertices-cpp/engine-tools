 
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
	item.state.scaleX = 1.0f;
	item.state.scaleY = 1.0f;
	item.state.rotation = 0.0f;
	item.state.opacity = 255;
	item.state.saveBaseState();

	for (size_t i = 0; i < frameCount; ++i)
	{
		AppendStepForItem(item, 1, static_cast<int>(i));
	}
	for (auto& st : item.steps)
	{
		st.x = item.state.baseX;
		st.y = item.state.baseY;
		st.scaleX = item.state.baseScaleX;
		st.scaleY = item.state.baseScaleY;
		st.rotation = item.state.baseRotation;
		st.opacity = item.state.baseOpacity;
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

void ActionUI::SyncAllSpritesState()
{
	const LoadedSpriteItem* activeItem = GetActiveSpriteItem();

	for (size_t i = 0; i < _loadedSprites.size(); ++i)
	{
		LoadedSpriteItem& item = _loadedSprites[i];
		const bool isActive = (static_cast<int>(i) == _activeSpriteIndex);

		Sprite working = isActive ? _sprite : item.state;
		working.texture = item.texture;

		const std::string plistKey = item.path;
		const size_t totalFrames = !plistKey.empty() ? _frameCache.frameCount(plistKey) : 0;

		if (item.manualPreviewFrame && totalFrames > 0)
		{
			const int clampedIdx = std::max(0, std::min(item.previewFrameIndex, static_cast<int>(totalFrames) - 1));
			item.previewFrameIndex = clampedIdx;
			working.resetToBaseState();
			if (const act2d::SpriteFrame* sf = _frameCache.getFrameAt(plistKey, static_cast<size_t>(clampedIdx)))
			{
				if (sf->texture) working.texture = sf->texture;
				working.uvRect = sf->rect;
				working.contentSize = (sf->sourceSize.w > 0.0f && sf->sourceSize.h > 0.0f)
					? sf->sourceSize
					: Size(sf->rect.w, sf->rect.h);
				working.renderOffsetX = sf->offset.x;
				working.renderOffsetY = sf->offset.y;
			}
			item.state = working;
			if (isActive)
			{
				_sprite = working;
			}
			continue;
		}

		EvaluateActionSteps(
			item.currentTick,
			working,
			item.steps,
			&_frameCache,
			plistKey,
			working);

		item.state = working;
		if (isActive)
		{
			_sprite = working;
		}
	}

	if (!activeItem)
	{
		_sprite.resetToBaseState();
	}
}

void ActionUI::update(float dt)
{
	if (_loadedSprites.empty()) return;

	const float safeDt = std::max(0.0f, dt);
	const float stepInterval = 1.0f / std::max(1.0f, _ticksPerSecond * std::max(0.1f, _playSpeed));

	bool anyPlaying = false;
	bool anyChanged = false;

	for (LoadedSpriteItem& item : _loadedSprites)
	{
		if (!item.isPlaying) continue;

		if (item.maxTick <= 0 || item.maxTick > 99999)
		{
			item.currentTick = 0;
			item.isPlaying = false;
			item.tickAccum = 0.0f;
			anyChanged = true;
			continue;
		}

		anyPlaying = true;
		item.tickAccum += safeDt;

		while (item.tickAccum >= stepInterval)
		{
			item.tickAccum -= stepInterval;
			if (item.currentTick < item.maxTick)
			{
				++item.currentTick;
				anyChanged = true;
			}
			else
			{
				item.currentTick = 0;
				item.isPlaying = false;
				item.tickAccum = 0.0f;
				anyChanged = true;
				break;
			}
		}
	}

	if (anyPlaying || anyChanged)
	{
		SyncAllSpritesState();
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

	SyncAllSpritesState();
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
	// ---- 相机视口参数（纯显示窗口，不修改 Sprite 底层属性与 steps 内容）----
	ImGui::SetNextItemWidth(62.0f); ImGui::DragFloat("CamX", &_camX, 1.0f);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(62.0f); ImGui::DragFloat("CamY", &_camY, 1.0f);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(62.0f); ImGui::DragFloat("CamW", &_camW, 1.0f, 16.0f, 20000.0f);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(62.0f); ImGui::DragFloat("CamH", &_camH, 1.0f, 16.0f, 20000.0f);
	ImGui::SameLine();
	if (ImGui::Button("Reset"))
	{
		_camX = 20.0f;
		_camY = 20.0f;
		_camW = 400.0f;
		_camH = 400.0f;
		_viewScale = 1.0f;
		_viewOffsetX = 0.0f;
		_viewOffsetY = 0.0f;
	}
	ImGui::SameLine();
	ImGui::SetNextItemWidth(62.0f); ImGui::DragFloat("View", &_viewScale, 0.05f, 0.1f, 16.0f, "%.2fx");
	ImGui::Separator();

	const ImVec2 canvasPos = ImGui::GetCursorScreenPos();
	const ImVec2 canvasSize = ImGui::GetContentRegionAvail();
	if (canvasSize.x <= 1.0f || canvasSize.y <= 1.0f) return;

	ImGui::InvisibleButton("##action_canvas", canvasSize);
	ImDrawList* drawList = ImGui::GetWindowDrawList();

	drawList->PushClipRect(
		canvasPos,
		ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
		true);

	drawList->AddRectFilled(
		canvasPos,
		ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
		IM_COL32(28, 30, 36, 255));

	const bool is2dx = (_coordMode == CoordMode::Cocos2dx);
	const float camW = std::max(1.0f, _camW);
	const float camH = std::max(1.0f, _camH);
	const float camAspect = camW / camH;
	const float canvasAspect = canvasSize.x / std::max(1.0f, canvasSize.y);

	float fitW = 0.0f;
	float fitH = 0.0f;
	if (camAspect > canvasAspect)
	{
		fitW = canvasSize.x * 0.7f;
		fitH = fitW / camAspect;
	}
	else
	{
		fitH = canvasSize.y * 0.7f;
		fitW = fitH * camAspect;
	}

	const float viewS = std::max(0.1f, _viewScale);
	const float unitScale = std::min((fitW * viewS) / camW, (fitH * viewS) / camH);

	// 视口默认在画布中心（中键/右键平移、滚轮缩放只调整画布观察视图）
	const float viewCenterX = canvasPos.x + canvasSize.x * 0.5f + _viewOffsetX;
	const float viewCenterY = canvasPos.y + canvasSize.y * 0.5f + _viewOffsetY;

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
			const float newScale = std::max(0.1f, std::min(oldScale * (wheel > 0.0f ? 1.1f : 0.9f), 16.0f));
			const float ratio = newScale / std::max(0.1f, oldScale);
			const ImVec2 mp = ImGui::GetIO().MousePos;
			const float relX = mp.x - viewCenterX;
			const float relY = mp.y - viewCenterY;
			_viewOffsetX += relX - relX * ratio;
			_viewOffsetY += relY - relY * ratio;
			_viewScale = newScale;
		}
	}

	// ---- 1. 相机矩形框（默认居中，随 _camX / _camY 在画布中移动）----
	const float rectW = camW * unitScale;
	const float rectH = camH * unitScale;
	const float rectCenterX = viewCenterX + _camX * unitScale;
	const float rectCenterY = is2dx
		? (viewCenterY - _camY * unitScale)
		: (viewCenterY + _camY * unitScale);

	const float rectLeft = rectCenterX - rectW * 0.5f;
	const float rectTop = rectCenterY - rectH * 0.5f;
	const float rectRight = rectCenterX + rectW * 0.5f;
	const float rectBottom = rectCenterY + rectH * 0.5f;

	// 相机局部 (0, 0) 对应的屏幕坐标：随相机矩形一起移动
	const float camOriginScreenX = rectLeft;
	const float camOriginScreenY = is2dx ? rectBottom : rectTop;

	auto CamLocalToScreen = [&](float lx, float ly) -> ImVec2 {
		const float sx = camOriginScreenX + lx * unitScale;
		const float sy = is2dx
			? (camOriginScreenY - ly * unitScale)
			: (camOriginScreenY + ly * unitScale);
		return ImVec2(sx, sy);
	};

	auto ScreenToLocalDelta = [&](float sdx, float sdy, float& ldx, float& ldy) {
		ldx = sdx / std::max(0.0001f, unitScale);
		ldy = (is2dx ? -sdy : sdy) / std::max(0.0001f, unitScale);
	};

	drawList->AddRectFilled(
		ImVec2(rectLeft, rectTop),
		ImVec2(rectRight, rectBottom),
		IM_COL32(20, 22, 28, 255));
	drawList->AddRect(
		ImVec2(rectLeft, rectTop),
		ImVec2(rectRight, rectBottom),
		IM_COL32(255, 210, 70, 230), 0.0f, 0, 2.0f);

	// ---- 2. 绘制所有精灵并记录屏幕四边形 ----
	struct SpriteScreenQuad
	{
		bool valid = false;
		ImVec2 p[4];
	};
	std::vector<SpriteScreenQuad> spriteQuads(_loadedSprites.size());

	auto BuildAndDrawSprite = [&](int idx, const Sprite& sp, Texture2D* fallbackTex, bool isSelected) {
		if (!sp.visible) return;

		const float ax = std::max(0.0f, std::min(sp.anchorX, 1.0f));
		const float ay = std::max(0.0f, std::min(sp.anchorY, 1.0f));
		const float baseW = (sp.contentSize.w > 0.0f) ? sp.contentSize.w : 48.0f;
		const float baseH = (sp.contentSize.h > 0.0f) ? sp.contentSize.h : 48.0f;

		const float localW = baseW * sp.scaleX;
		const float localH = baseH * sp.scaleY;

		const float left = -ax * localW;
		const float right = (1.0f - ax) * localW;
		const float top = is2dx ? ((1.0f - ay) * localH) : (-ay * localH);
		const float bottom = is2dx ? (-ay * localH) : ((1.0f - ay) * localH);

		const float localOffX = sp.renderOffsetX;
		const float localOffY = is2dx ? sp.renderOffsetY : -sp.renderOffsetY;

		const float rad = sp.rotation * (3.14159265358979323846f / 180.0f);
		const float cosR = std::cos(rad);
		const float sinR = std::sin(rad);

		const ImVec2 localCorners[4] = {
			ImVec2(left + localOffX,  top + localOffY),
			ImVec2(right + localOffX, top + localOffY),
			ImVec2(right + localOffX, bottom + localOffY),
			ImVec2(left + localOffX,  bottom + localOffY)
		};

		ImVec2 p[4];
		for (int i = 0; i < 4; ++i)
		{
			const float rx = localCorners[i].x * cosR - localCorners[i].y * sinR;
			const float ry = localCorners[i].x * sinR + localCorners[i].y * cosR;
			p[i] = CamLocalToScreen(sp.x + rx, sp.y + ry);
		}

		if (idx >= 0 && idx < static_cast<int>(spriteQuads.size()))
		{
			spriteQuads[idx].valid = true;
			for (int i = 0; i < 4; ++i) spriteQuads[idx].p[i] = p[i];
		}

		Texture2D* renderTex = sp.texture ? sp.texture : fallbackTex;
		if (renderTex && renderTex->getTexture())
		{
			const float rawTexW = (renderTex->getWidth() > 0) ? static_cast<float>(renderTex->getWidth()) : baseW;
			const float rawTexH = (renderTex->getHeight() > 0) ? static_cast<float>(renderTex->getHeight()) : baseH;
			float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
			if (rawTexW > 0.0f && rawTexH > 0.0f && sp.uvRect.w > 0.0f && sp.uvRect.h > 0.0f)
			{
				u0 = std::max(0.0f, std::min(sp.uvRect.x / rawTexW, 1.0f));
				v0 = std::max(0.0f, std::min(sp.uvRect.y / rawTexH, 1.0f));
				u1 = std::max(0.0f, std::min((sp.uvRect.x + sp.uvRect.w) / rawTexW, 1.0f));
				v1 = std::max(0.0f, std::min((sp.uvRect.y + sp.uvRect.h) / rawTexH, 1.0f));
			}
			drawList->AddImageQuad(
				(ImTextureID)(intptr_t)renderTex->getTexture(),
				p[0], p[1], p[2], p[3],
				ImVec2(u0, v0), ImVec2(u1, v0), ImVec2(u1, v1), ImVec2(u0, v1),
				IM_COL32(255, 255, 255, sp.opacity));
		}
		else
		{
			drawList->AddQuadFilled(p[0], p[1], p[2], p[3],
				IM_COL32(70, 120, 180, isSelected ? 110 : 60));
		}

		drawList->AddQuad(p[0], p[1], p[2], p[3],
			isSelected ? IM_COL32(64, 180, 255, 240) : IM_COL32(150, 170, 200, 110),
			isSelected ? 2.0f : 1.0f);
	};

	for (int i = 0; i < static_cast<int>(_loadedSprites.size()); ++i)
	{
		if (i == _activeSpriteIndex)
			BuildAndDrawSprite(i, _sprite, _loadedSprites[i].texture, true);
		else
			BuildAndDrawSprite(i, _loadedSprites[i].state, _loadedSprites[i].texture, false);
	}

	// ---- 3. 点击精灵图片切换当前选中项 + 左键拖拽精灵（锚点仅显示，不命中）----
	const ImVec2 mousePos = ImGui::GetIO().MousePos;
	if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		int hitIdx = -1;
		for (int i = static_cast<int>(_loadedSprites.size()) - 1; i >= 0; --i)
		{
			if (!spriteQuads[i].valid) continue;
			const ImVec2* q = spriteQuads[i].p;
			float sign = 0.0f;
			bool inside = true;
			for (int e = 0; e < 4; ++e)
			{
				const ImVec2& a = q[e];
				const ImVec2& b = q[(e + 1) % 4];
				const float cross = (b.x - a.x) * (mousePos.y - a.y) - (b.y - a.y) * (mousePos.x - a.x);
				if (std::fabs(cross) < 1e-4f) continue;
				if (sign == 0.0f) sign = (cross > 0.0f) ? 1.0f : -1.0f;
				else if (((cross > 0.0f) ? 1.0f : -1.0f) != sign)
				{
					inside = false;
					break;
				}
			}
			if (inside)
			{
				hitIdx = i;
				break;
			}
		}

		if (hitIdx >= 0 && hitIdx != _activeSpriteIndex)
		{
			SelectSprite(hitIdx);
		}
	}

	if (LoadedSpriteItem* activeItem = GetActiveSpriteItem())
	{
		if (_sprite.visible)
		{
			// 锚点仅绘制显示，不参与命中与拖拽
			const ImVec2 anchorScreen = CamLocalToScreen(_sprite.x, _sprite.y);
			drawList->AddCircle(anchorScreen, 8.0f, IM_COL32(255, 80, 80, 255), 12, 2.0f);
			drawList->AddLine(
				ImVec2(anchorScreen.x - 12.0f, anchorScreen.y),
				ImVec2(anchorScreen.x + 12.0f, anchorScreen.y),
				IM_COL32(255, 80, 80, 255), 1.0f);
			drawList->AddLine(
				ImVec2(anchorScreen.x, anchorScreen.y - 12.0f),
				ImVec2(anchorScreen.x, anchorScreen.y + 12.0f),
				IM_COL32(255, 80, 80, 255), 1.0f);

			if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
			{
				float ldx = 0.0f;
				float ldy = 0.0f;
				ScreenToLocalDelta(ImGui::GetIO().MouseDelta.x, ImGui::GetIO().MouseDelta.y, ldx, ldy);

				_sprite.baseX += ldx;
				_sprite.baseY += ldy;
				_sprite.x += ldx;
				_sprite.y += ldy;
				UpdateSpriteState();
			}
			activeItem->state = _sprite;
		}
	}

	drawList->PopClipRect();
}

void ActionUI::AlignPlistFramesToBase(LoadedSpriteItem& item)
{
	if (item.path.empty() || _frameCache.frameCount(item.path) == 0) return;

	item.state.baseX = _sprite.baseX;
	item.state.baseY = _sprite.baseY;
	item.state.baseScaleX = _sprite.baseScaleX;
	item.state.baseScaleY = _sprite.baseScaleY;
	item.state.baseRotation = _sprite.baseRotation;
	item.state.baseOpacity = _sprite.baseOpacity;
	item.state.baseAnchorX = _sprite.baseAnchorX;
	item.state.baseAnchorY = _sprite.baseAnchorY;

	for (auto& st : item.steps)
	{
		st.x = _sprite.baseX;
		st.y = _sprite.baseY;
		st.scaleX = _sprite.baseScaleX;
		st.scaleY = _sprite.baseScaleY;
		st.rotation = _sprite.baseRotation;
		st.opacity = _sprite.baseOpacity;
	}

	_sprite.x = _sprite.baseX;
	_sprite.y = _sprite.baseY;
	_sprite.scaleX = _sprite.baseScaleX;
	_sprite.scaleY = _sprite.baseScaleY;
	_sprite.rotation = _sprite.baseRotation;
	_sprite.opacity = _sprite.baseOpacity;
	_sprite.anchorX = _sprite.baseAnchorX;
	_sprite.anchorY = _sprite.baseAnchorY;
	item.state = _sprite;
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

	const size_t frameCount = !item->path.empty() ? _frameCache.frameCount(item->path) : 0;

	bool baseDirty = false;
	bool stateDirty = false;

	ImGui::SeparatorText("Base State (Init)");
	baseDirty |= ImGui::DragFloat("Base X", &_sprite.baseX, 1.0f);
	baseDirty |= ImGui::DragFloat("Base Y", &_sprite.baseY, 1.0f);
	baseDirty |= ImGui::DragFloat("Base ScaleX", &_sprite.baseScaleX, 0.05f, 0.1f, 10.0f);
	baseDirty |= ImGui::DragFloat("Base ScaleY", &_sprite.baseScaleY, 0.05f, 0.1f, 10.0f);
	baseDirty |= ImGui::DragFloat("Base Rot", &_sprite.baseRotation, 1.0f, -360.0f, 360.0f);
	baseDirty |= ImGui::DragFloat("Base Anchor X", &_sprite.baseAnchorX, 0.01f, 0.0f, 1.0f, "%.2f");
	baseDirty |= ImGui::DragFloat("Base Anchor Y", &_sprite.baseAnchorY, 0.01f, 0.0f, 1.0f, "%.2f");

	int baseOp = static_cast<int>(_sprite.baseOpacity);
	if (ImGui::SliderInt("Base Opacity", &baseOp, 0, 255))
	{
		_sprite.baseOpacity = static_cast<uint8_t>(baseOp);
		baseDirty = true;
	}

	if (baseDirty)
	{
		_sprite.baseAnchorX = std::max(0.0f, std::min(_sprite.baseAnchorX, 1.0f));
		_sprite.baseAnchorY = std::max(0.0f, std::min(_sprite.baseAnchorY, 1.0f));
		_sprite.anchorX = _sprite.baseAnchorX;
		_sprite.anchorY = _sprite.baseAnchorY;

		if (frameCount > 0)
		{
			AlignPlistFramesToBase(*item);
		}
		else
		{
			item->state.baseX = _sprite.baseX;
			item->state.baseY = _sprite.baseY;
			item->state.baseScaleX = _sprite.baseScaleX;
			item->state.baseScaleY = _sprite.baseScaleY;
			item->state.baseRotation = _sprite.baseRotation;
			item->state.baseOpacity = _sprite.baseOpacity;
			item->state.baseAnchorX = _sprite.baseAnchorX;
			item->state.baseAnchorY = _sprite.baseAnchorY;
			item->state.anchorX = _sprite.anchorX;
			item->state.anchorY = _sprite.anchorY;
		}

		if (item->currentTick <= 0 || item->steps.empty())
		{
			_sprite.x = _sprite.baseX;
			_sprite.y = _sprite.baseY;
			_sprite.scaleX = _sprite.baseScaleX;
			_sprite.scaleY = _sprite.baseScaleY;
			_sprite.rotation = _sprite.baseRotation;
			_sprite.opacity = _sprite.baseOpacity;
			_sprite.anchorX = _sprite.baseAnchorX;
			_sprite.anchorY = _sprite.baseAnchorY;
			item->state = _sprite;
		}
		else
		{
			stateDirty = true;
		}
	}

	ImGui::SeparatorText("Live State (Read-Only)");
	ImGui::Text("Pos: X=%.1f, Y=%.1f", _sprite.x, _sprite.y);
	ImGui::Text("Scale: X=%.2f, Y=%.2f", _sprite.scaleX, _sprite.scaleY);
	ImGui::Text("Rot: %.1f | Opacity: %d", _sprite.rotation, static_cast<int>(_sprite.opacity));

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
			int endTick = 0;
			for (size_t k = 0; k <= i; ++k)
			{
				endTick += std::max(1, item->steps[k].tick);
			}
			item->currentTick = endTick;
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

		const int dynTickMax = std::min(99999, std::max(10, std::max(item->maxTick * 2, step.tick * 2)));
		if (ImGui::SliderInt("Tick", &step.tick, 0, dynTickMax))
		{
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
	bool anyHasTicks = false;
	bool anyPlaying = false;
	for (const auto& sp : _loadedSprites)
	{
		if (sp.maxTick > 0) anyHasTicks = true;
		if (sp.isPlaying) anyPlaying = true;
	}

	ImGui::BeginDisabled(!anyHasTicks);
	if (ImGui::Button(anyPlaying ? "Pause" : "Play", ImVec2(60.0f, 30.0f)))
	{
		const bool nextPlay = !anyPlaying;
		for (auto& sp : _loadedSprites)
		{
			sp.manualPreviewFrame = false;
			if (nextPlay)
			{
				if (sp.maxTick > 0) sp.isPlaying = true;
			}
			else
			{
				sp.isPlaying = false;
			}
		}
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::SetNextItemWidth(80.0f);
	ImGui::DragFloat("Speed", &_playSpeed, 0.1f, 0.1f, 5.0f, "%.2fx");

	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::Text("Max: %d", item ? item->maxTick : 0);

	ImGui::SameLine();
	int maxT = item ? item->maxTick : 0;
	int curT = item ? item->currentTick : 0;
	curT = std::max(0, std::min(curT, maxT));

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