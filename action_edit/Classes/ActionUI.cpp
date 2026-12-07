#include "ActionUI.h"
#include "imgui.h"
#include "tinyxml2.h"
#include "stb_image.h"

#include <algorithm>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <cmath>
#include <cctype>
#include <cstdio>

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

namespace
{
	std::string GetFileNameFromPath(const std::string& path)
	{
		size_t pos = path.find_last_of("/\\");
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
					std::string mKey = mk->GetText();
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
		double v = std::strtod(block.c_str() + pos, &endPtr);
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
			char c = block[pos++];
			if (c == '\\' && pos < block.size())
			{
				char esc = block[pos++];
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

	ActionType ParseActionType(const std::string& s)
	{
		if (s == "MoveTo")    return MoveTo;
		if (s == "MoveBy")    return MoveBy;
		if (s == "ScaleTo")   return ScaleTo;
		if (s == "ScaleBy")   return ScaleBy;
		if (s == "FadeTo")    return FadeTo;
		if (s == "FadeIn")    return FadeIn;
		if (s == "FadeOut")   return FadeOut;
		if (s == "RotateTo")  return RotateTo;
		if (s == "RotateBy")  return RotateBy;
		if (s == "DelayTime") return DelayTime;
		if (s == "Animate")   return Animate;
		if (s == "Spawn")     return Spawn;
		return MoveTo;
	}

	void ParseActionFramesArray(const std::string& nodeText, ActionNode& act)
	{
		act.frames.clear();
		const size_t keyPos = nodeText.find("\"frames\"");
		if (keyPos == std::string::npos) return;
		const size_t arrStart = nodeText.find('[', keyPos);
		if (arrStart == std::string::npos) return;
		const size_t arrEnd = nodeText.find(']', arrStart);
		if (arrEnd == std::string::npos) return;

		const std::string arrBody = nodeText.substr(arrStart + 1, arrEnd - arrStart - 1);
		size_t cur = 0;
		while (cur < arrBody.size())
		{
			size_t objStart = arrBody.find('{', cur);
			if (objStart == std::string::npos) break;
			size_t objEnd = arrBody.find('}', objStart);
			if (objEnd == std::string::npos) break;

			const std::string item = arrBody.substr(objStart, objEnd - objStart + 1);
			ActionNode::FrameData fd{};
			float tmp = 0.0f;
			if (ExtractJsonNumber(item, "u0", tmp)) fd.u0 = tmp;
			if (ExtractJsonNumber(item, "v0", tmp)) fd.v0 = tmp;
			if (ExtractJsonNumber(item, "u1", tmp)) fd.u1 = tmp;
			if (ExtractJsonNumber(item, "v1", tmp)) fd.v1 = tmp;
			if (ExtractJsonNumber(item, "offsetX", tmp)) fd.offsetX = tmp;
			if (ExtractJsonNumber(item, "offsetY", tmp)) fd.offsetY = tmp;
			if (ExtractJsonNumber(item, "sourceW", tmp)) fd.sourceW = tmp;
			if (ExtractJsonNumber(item, "sourceH", tmp)) fd.sourceH = tmp;
			act.frames.push_back(fd);

			cur = objEnd + 1;
		}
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

	const char* ActionTypeToString(ActionType type)
	{
		switch (type)
		{
		case MoveTo:    return "MoveTo";
		case MoveBy:    return "MoveBy";
		case ScaleTo:   return "ScaleTo";
		case ScaleBy:   return "ScaleBy";
		case FadeTo:    return "FadeTo";
		case FadeIn:    return "FadeIn";
		case FadeOut:   return "FadeOut";
		case RotateTo:  return "RotateTo";
		case RotateBy:  return "RotateBy";
		case DelayTime: return "DelayTime";
		case Animate:   return "Animate";
		case Spawn:     return "Spawn";
		default:        return "Unknown";
		}
	}

	void WriteActionNodeJson(std::ostream& out, const ActionNode& act, int indentLevel)
	{
		const std::string pad(indentLevel * 2, ' ');
		const std::string innerPad((indentLevel + 1) * 2, ' ');
		const std::string itemPad((indentLevel + 2) * 2, ' ');

		out << pad << "{\n";
		out << innerPad << "\"name\": \"" << EscapeJsonString(act.name) << "\",\n";
		out << innerPad << "\"type\": \"" << ActionTypeToString(act.type) << "\",\n";
		out << innerPad << "\"startTime\": " << act.startTime << ",\n";
		out << innerPad << "\"duration\": " << act.duration << ",\n";
		out << innerPad << "\"targetX\": " << act.targetX << ",\n";
		out << innerPad << "\"targetY\": " << act.targetY << ",\n";
		out << innerPad << "\"targetScaleX\": " << act.targetScaleX << ",\n";
		out << innerPad << "\"targetScaleY\": " << act.targetScaleY << ",\n";
		out << innerPad << "\"targetOpacity\": " << act.targetOpacity << ",\n";
		out << innerPad << "\"targetRotation\": " << act.targetRotation << ",\n";
		out << innerPad << "\"frameRate\": " << act.frameRate << ",\n";

		out << innerPad << "\"frames\": [";
		if (!act.frames.empty())
		{
			out << "\n";
			for (size_t i = 0; i < act.frames.size(); ++i)
			{
				const auto& f = act.frames[i];
				out << itemPad << "{ \"u0\": " << f.u0
					<< ", \"v0\": " << f.v0
					<< ", \"u1\": " << f.u1
					<< ", \"v1\": " << f.v1
					<< ", \"offsetX\": " << f.offsetX
					<< ", \"offsetY\": " << f.offsetY
					<< ", \"sourceW\": " << f.sourceW
					<< ", \"sourceH\": " << f.sourceH << " }";
				if (i + 1 < act.frames.size()) out << ",";
				out << "\n";
			}
			out << innerPad;
		}
		out << "],\n";

		out << innerPad << "\"children\": [";
		if (!act.children.empty())
		{
			out << "\n";
			for (size_t i = 0; i < act.children.size(); ++i)
			{
				WriteActionNodeJson(out, act.children[i], indentLevel + 2);
				if (i + 1 < act.children.size()) out << ",";
				out << "\n";
			}
			out << innerPad;
		}
		out << "]\n";

		out << pad << "}";
	}
}

ActionUI::ActionUI()
{
	_manualPreviewFrame = false;
}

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
	TryLoadInitialResources();
}

std::string ActionUI::GetActivePlistKey() const
{
	if (_activeSpriteIndex < 0 || _activeSpriteIndex >= static_cast<int>(_loadedSprites.size()))
	{
		return "";
	}
	return _loadedSprites[_activeSpriteIndex].path;
}

void ActionUI::TryLoadInitialResources()
{
	std::string resDir = SimpleFileDialog::GetDefaultDir();
	if (resDir.empty()) return;

	if (resDir.back() != '/' && resDir.back() != '\\')
	{
		resDir += '/';
	}

	std::vector<std::string> candidates;

#if defined(_WIN32)
	std::string searchPath = resDir + "*";
	WIN32_FIND_DATAA fd;
	HANDLE hFind = FindFirstFileA(searchPath.c_str(), &fd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do
		{
			std::string fname = fd.cFileName;
			if (fname == "." || fname == "..") continue;
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			{
				candidates.push_back(resDir + fname);
			}
		} while (FindNextFileA(hFind, &fd));
		FindClose(hFind);
	}
#else
	DIR* dir = opendir(resDir.c_str());
	if (dir)
	{
		struct dirent* ent;
		while ((ent = readdir(dir)) != nullptr)
		{
			std::string fname = ent->d_name;
			if (fname == "." || fname == "..") continue;

			std::string full = resDir + fname;
			struct stat st;
			if (stat(full.c_str(), &st) == 0 && S_ISREG(st.st_mode))
			{
				candidates.push_back(full);
			}
		}
		closedir(dir);
	}
#endif

	std::sort(candidates.begin(), candidates.end());

	for (const auto& p : candidates)
	{
		size_t dot = p.find_last_of('.');
		if (dot == std::string::npos) continue;

		std::string ext = p.substr(dot);
		std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

		if (ext == ".plist")
		{
			loadPlist(p);
		}
		else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp")
		{
			loadImage(p);
		}
	}

	if (!_loadedSprites.empty() && _activeSpriteIndex < 0)
	{
		SelectSprite(0);
	}
}

void ActionUI::SelectSprite(int index)
{
	if (index < 0 || index >= static_cast<int>(_loadedSprites.size())) return;

	if (_activeSpriteIndex >= 0 && _activeSpriteIndex < static_cast<int>(_loadedSprites.size()))
	{
		_loadedSprites[_activeSpriteIndex].state = _sprite;
	}

	_activeSpriteIndex = index;
	const LoadedSpriteItem& item = _loadedSprites[_activeSpriteIndex];

	_texture = item.texture;
	_sprite = item.state;
	if (!_sprite.texture)
	{
		_sprite.texture = _texture;
	}

	const size_t count = _frameCache.frameCount(item.path);
	if (count > 0)
	{
		_previewFrameIndex = std::max(0, std::min(_previewFrameIndex, static_cast<int>(count) - 1));
	}
	else
	{
		_previewFrameIndex = 0;
	}

	UpdateSpriteState();
}

void ActionUI::loadPlist(const std::string& path)
{
	if (path.empty() || !_renderer) return;

	const std::string texName = ParsePlistTextureFileName(path);
	const std::string firstFrameName = ParsePlistFirstFrameName(path);

	size_t slash = path.find_last_of("/\\");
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

	if (_frameCache.frameCount(path) == 0)
	{
		delete tex;
		return;
	}

	const act2d::SpriteFrame* firstFrame = _frameCache.getFrameAt(path, 0);
	const Rect firstRect = firstFrame ? firstFrame->rect : Rect(0.0f, 0.0f, static_cast<float>(texW), static_cast<float>(texH));
	const Size firstSize = (firstFrame && firstFrame->sourceSize.w > 0.0f && firstFrame->sourceSize.h > 0.0f)
		? firstFrame->sourceSize
		: Size(firstRect.w, firstRect.h);

	_previewFrameIndex = 0;
	_manualPreviewFrame = false;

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

	_loadedSprites.push_back(item);
	SelectSprite(static_cast<int>(_loadedSprites.size()) - 1);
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
		_previewFrameIndex = 0;
		_manualPreviewFrame = false;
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
			if (ExtractJsonNumber(spBlock, "baseOpacity", val))
			{
				_sprite.baseOpacity = static_cast<uint8_t>(std::max(0.0f, std::min(255.0f, val)));
			}
		}
	}

	const size_t tlPos = content.find("\"timeline\"");
	if (tlPos != std::string::npos)
	{
		const size_t tlStart = content.find('{', tlPos);
		const size_t tlEnd = (tlStart != std::string::npos) ? content.find('}', tlStart) : std::string::npos;
		if (tlStart != std::string::npos && tlEnd != std::string::npos)
		{
			const std::string tlBlock = content.substr(tlStart, tlEnd - tlStart + 1);
			float val = 0.0f;
			if (ExtractJsonNumber(tlBlock, "playSpeed", val) && val > 0.0f) _playSpeed = val;
		}
	}

	_actions.clear();
	_selectedActionIndex = -1;

	const size_t actionsPos = content.find("\"actions\"");
	if (actionsPos != std::string::npos)
	{
		const size_t arrStart = content.find('[', actionsPos);
		if (arrStart != std::string::npos)
		{
			int depth = 0;
			bool inString = false;
			bool escape = false;
			size_t objStart = std::string::npos;

			for (size_t i = arrStart + 1; i < content.size(); ++i)
			{
				char c = content[i];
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
						const std::string actBlock = content.substr(objStart, i - objStart + 1);
						ActionNode act{};
						std::string strVal;
						float numVal = 0.0f;

						if (ExtractJsonString(actBlock, "name", strVal)) act.name = strVal;
						if (ExtractJsonString(actBlock, "type", strVal))
						{
							act.type = ParseActionType(strVal);
						}
						else if (ExtractJsonNumber(actBlock, "type", numVal))
						{
							act.type = static_cast<ActionType>(static_cast<int>(numVal));
						}

						if (ExtractJsonNumber(actBlock, "startTime", numVal)) act.startTime = numVal;
						if (ExtractJsonNumber(actBlock, "duration", numVal)) act.duration = std::max(0.01f, numVal);
						if (ExtractJsonNumber(actBlock, "targetX", numVal)) act.targetX = numVal;
						if (ExtractJsonNumber(actBlock, "targetY", numVal)) act.targetY = numVal;
						if (ExtractJsonNumber(actBlock, "targetScaleX", numVal)) act.targetScaleX = numVal;
						if (ExtractJsonNumber(actBlock, "targetScaleY", numVal)) act.targetScaleY = numVal;
						if (ExtractJsonNumber(actBlock, "targetOpacity", numVal)) act.targetOpacity = numVal;
						if (ExtractJsonNumber(actBlock, "targetRotation", numVal)) act.targetRotation = numVal;
						if (ExtractJsonNumber(actBlock, "frameRate", numVal)) act.frameRate = numVal;

						ParseActionFramesArray(actBlock, act);
						_actions.push_back(act);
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

	if (!_actions.empty())
	{
		_selectedActionIndex = 0;
	}
	_currentTime = 0.0f;
	_isPlaying = false;
	RecalcMaxTime();
	UpdateSpriteState();
}

void ActionUI::SaveToJson(const std::string& path)
{
	std::ofstream ofs(path.c_str(), std::ios::out | std::ios::trunc);
	if (!ofs.is_open()) return;

	ofs << std::fixed << std::setprecision(4);
	ofs << "{\n";

	ofs << "  \"sprite\": {\n";
	ofs << "    \"visible\": " << (_sprite.visible ? "true" : "false") << ",\n";
	ofs << "    \"baseX\": " << _sprite.baseX << ",\n";
	ofs << "    \"baseY\": " << _sprite.baseY << ",\n";
	ofs << "    \"baseOpacity\": " << static_cast<int>(_sprite.baseOpacity) << ",\n";
	ofs << "    \"x\": " << _sprite.x << ",\n";
	ofs << "    \"y\": " << _sprite.y << ",\n";
	ofs << "    \"scaleX\": " << _sprite.scaleX << ",\n";
	ofs << "    \"scaleY\": " << _sprite.scaleY << ",\n";
	ofs << "    \"rotation\": " << _sprite.rotation << ",\n";
	ofs << "    \"opacity\": " << static_cast<int>(_sprite.opacity) << ",\n";
	ofs << "    \"contentSize\": { \"w\": " << _sprite.contentSize.w
		<< ", \"h\": " << _sprite.contentSize.h << " },\n";
	ofs << "    \"uvRect\": { \"x\": " << _sprite.uvRect.x
		<< ", \"y\": " << _sprite.uvRect.y
		<< ", \"w\": " << _sprite.uvRect.w
		<< ", \"h\": " << _sprite.uvRect.h << " }\n";
	ofs << "  },\n";

	ofs << "  \"timeline\": {\n";
	ofs << "    \"maxTime\": " << _maxTime << ",\n";
	ofs << "    \"playSpeed\": " << _playSpeed << "\n";
	ofs << "  },\n";

	const std::vector<act2d::SpriteFrame> exportedFrames = _frameCache.collectPlistFrames(GetActivePlistKey());
	ofs << "  \"spriteFrames\": [";
	if (!exportedFrames.empty())
	{
		ofs << "\n";
		for (size_t i = 0; i < exportedFrames.size(); ++i)
		{
			const auto& sf = exportedFrames[i];
			ofs << "    { \"name\": \"" << EscapeJsonString(sf.name) << "\""
				<< ", \"rect\": { \"x\": " << sf.rect.x
				<< ", \"y\": " << sf.rect.y
				<< ", \"w\": " << sf.rect.w
				<< ", \"h\": " << sf.rect.h << " }"
				<< ", \"offset\": { \"x\": " << sf.offset.x
				<< ", \"y\": " << sf.offset.y << " } }";
			if (i + 1 < exportedFrames.size()) ofs << ",";
			ofs << "\n";
		}
		ofs << "  ";
	}
	ofs << "],\n";

	ofs << "  \"actions\": [";
	if (!_actions.empty())
	{
		ofs << "\n";
		for (size_t i = 0; i < _actions.size(); ++i)
		{
			WriteActionNodeJson(ofs, _actions[i], 2);
			if (i + 1 < _actions.size()) ofs << ",";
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
	if (_isPlaying)
	{
		_currentTime += dt * _playSpeed;
		if (_currentTime >= _maxTime)
		{
			_currentTime = 0.0f;
			_isPlaying = false;
		}
		UpdateSpriteState();
	}
}

void ActionUI::UpdateSpriteState()
{
	_sprite.x = _sprite.baseX;
	_sprite.y = _sprite.baseY;
	_sprite.opacity = _sprite.baseOpacity;
	_sprite.scaleX = _sprite.baseScaleX;
	_sprite.scaleY = _sprite.baseScaleY;
	_sprite.rotation = _sprite.baseRotation;
	_sprite.anchorX = _sprite.baseAnchorX;
	_sprite.anchorY = _sprite.baseAnchorY;

	_sprite.renderOffsetX = 0.0f;
	_sprite.renderOffsetY = 0.0f;

	if (!_manualPreviewFrame)
	{
		for (const auto& act : _actions)
		{
			EvaluateAction(act, _currentTime, _sprite);
		}
	}

	bool hasActiveAnimate = false;
	if (!_manualPreviewFrame)
	{
		for (const auto& act : _actions)
		{
			if (act.type == Animate && !act.frames.empty() &&
				_currentTime >= act.startTime && _currentTime <= act.startTime + act.duration)
			{
				hasActiveAnimate = true;
				break;
			}
		}
	}

	const std::string plistKey = GetActivePlistKey();
	const size_t totalFrames = !plistKey.empty() ? _frameCache.frameCount(plistKey) : 0;

	if (!hasActiveAnimate && totalFrames > 0)
	{
		_previewFrameIndex = std::max(0, std::min(_previewFrameIndex, static_cast<int>(totalFrames) - 1));
		const act2d::SpriteFrame* sf = _frameCache.getFrameAt(plistKey, static_cast<size_t>(_previewFrameIndex));
		if (sf)
		{
			if (sf->texture)
			{
				_sprite.texture = sf->texture;
			}
			const Size targetSize = (sf->sourceSize.w > 0.0f && sf->sourceSize.h > 0.0f)
				? sf->sourceSize
				: Size(sf->rect.w, sf->rect.h);
			_sprite.uvRect = sf->rect;
			_sprite.contentSize = targetSize;
			_sprite.renderOffsetX = sf->offset.x;
			_sprite.renderOffsetY = sf->offset.y;
		}
	}
	else if (!_sprite.texture)
	{
		_sprite.uvRect = Rect(0.0f, 0.0f, _sprite.contentSize.w, _sprite.contentSize.h);
	}
}

void ActionUI::RecalcMaxTime()
{
	float maxT = 1.0f;
	for (const auto& act : _actions)
	{
		float endT = act.startTime + act.duration;
		if (endT > maxT) maxT = endT;
	}
	_maxTime = maxT + 1.0f;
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

	float maxSideSum = std::max(minSideW * 2.0f, totalW - minCenterW - splitterSize * 2.0f);
	if (_leftPanelW + _rightPanelW > maxSideSum)
	{
		float scale = maxSideSum / (_leftPanelW + _rightPanelW);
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
		ImVec2 spPos = ImGui::GetCursorScreenPos();
		ImGui::Button("##vsplitter_left", ImVec2(splitterSize, topAreaH));
		ImGui::GetWindowDrawList()->AddLine(
			ImVec2(spPos.x + splitterSize * 0.5f, spPos.y + 16.0f),
			ImVec2(spPos.x + splitterSize * 0.5f, spPos.y + topAreaH - 16.0f),
			IM_COL32(120, 120, 130, 220), 2.0f
		);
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
		ImVec2 spPos = ImGui::GetCursorScreenPos();
		ImGui::Button("##vsplitter_right", ImVec2(splitterSize, topAreaH));
		ImGui::GetWindowDrawList()->AddLine(
			ImVec2(spPos.x + splitterSize * 0.5f, spPos.y + 16.0f),
			ImVec2(spPos.x + splitterSize * 0.5f, spPos.y + topAreaH - 16.0f),
			IM_COL32(120, 120, 130, 220), 2.0f
		);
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
		ImVec2 spPos = ImGui::GetCursorScreenPos();
		ImGui::Button("##hsplitter_timeline", ImVec2(totalW, splitterSize));
		ImGui::GetWindowDrawList()->AddLine(
			ImVec2(spPos.x + 16.0f, spPos.y + splitterSize * 0.5f),
			ImVec2(spPos.x + totalW - 16.0f, spPos.y + splitterSize * 0.5f),
			IM_COL32(120, 120, 130, 220), 2.0f
		);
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
		bool selected = (i == _activeSpriteIndex);
		std::string title = selected ? ("[Active] " + sp.name) : sp.name;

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

		if (spFrames > 0)
		{
			ImGui::TextDisabled("Frames: %zu", spFrames);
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

	ImVec2 canvasPos = ImGui::GetCursorScreenPos();
	ImVec2 canvasSize = ImGui::GetContentRegionAvail();
	if (canvasSize.x <= 1.0f || canvasSize.y <= 1.0f) return;

	ImGui::InvisibleButton("##action_canvas", canvasSize);
	ImDrawList* drawList = ImGui::GetWindowDrawList();

	drawList->AddRectFilled(
		canvasPos,
		ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
		IM_COL32(28, 30, 36, 255)
	);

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
		IM_COL32(255, 255, 255, 95), 1.5f
	);
	drawList->AddLine(
		ImVec2(lineX, canvasPos.y),
		ImVec2(lineX, canvasPos.y + canvasSize.y),
		IM_COL32(255, 255, 255, 95), 1.5f
	);

	if (ImGui::IsItemHovered())
	{
		if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) || ImGui::IsMouseDragging(ImGuiMouseButton_Right))
		{
			ImVec2 delta = ImGui::GetIO().MouseDelta;
			_viewOffsetX += delta.x;
			_viewOffsetY += delta.y;
		}
		float wheel = ImGui::GetIO().MouseWheel;
		if (wheel != 0.0f)
		{
			float oldScale = _viewScale;
			_viewScale = std::max(0.1f, std::min(_viewScale * (wheel > 0.0f ? 1.1f : 0.9f), 16.0f));
			ImVec2 mousePos = ImGui::GetIO().MousePos;
			float mx = mousePos.x - baseOriginX;
			float my = mousePos.y - baseOriginY;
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

	const float offX = _sprite.renderOffsetX * _viewScale;
	const float offY = _sprite.renderOffsetY * ySign * _viewScale;

	const float xLeft = -anchorX * w + offX;
	const float xRight = (1.0f - anchorX) * w + offX;
	const float yTop = (is2dx ? (-(1.0f - anchorY) * h) : (-anchorY * h)) + offY;
	const float yBot = (is2dx ? (anchorY * h) : ((1.0f - anchorY) * h)) + offY;

	ImVec2 localCorners[4] = {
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
			localCorners[i].x * sinR + localCorners[i].y * cosR + anchorScreenY
		);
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
			IM_COL32(255, 255, 255, _sprite.opacity)
		);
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
			ImVec2 delta = ImGui::GetIO().MouseDelta;
			const float localDeltaX = delta.x * cosR + delta.y * sinR;
			const float localDeltaY = (-delta.x * sinR + delta.y * cosR) * ySign;

			_sprite.anchorX += localDeltaX / w;
			_sprite.anchorY += localDeltaY / h;

			_sprite.anchorX = std::max(0.0f, std::min(_sprite.anchorX, 1.0f));
			_sprite.anchorY = std::max(0.0f, std::min(_sprite.anchorY, 1.0f));

			_sprite.baseAnchorX = _sprite.anchorX;
			_sprite.baseAnchorY = _sprite.anchorY;

			UpdateSpriteState();
		}
		else if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
		{
			ImVec2 dragDelta = ImGui::GetIO().MouseDelta;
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

	bool stateDirty = false;

	ImGui::SeparatorText("Base State (Init)");
	stateDirty |= ImGui::DragFloat("X", &_sprite.baseX, 1.0f);
	stateDirty |= ImGui::DragFloat("Y", &_sprite.baseY, 1.0f);
	stateDirty |= ImGui::DragFloat("Anchor X", &_sprite.baseAnchorX, 0.01f, 0.0f, 1.0f);
	stateDirty |= ImGui::DragFloat("Anchor Y", &_sprite.baseAnchorY, 0.01f, 0.0f, 1.0f);
	stateDirty |= ImGui::DragFloat("Scale X", &_sprite.baseScaleX, 0.05f, 0.1f, 10.0f);
	stateDirty |= ImGui::DragFloat("Scale Y", &_sprite.baseScaleY, 0.05f, 0.1f, 10.0f);
	stateDirty |= ImGui::DragFloat("Rotation", &_sprite.baseRotation, 1.0f, -360.0f, 360.0f);

	int op = _sprite.baseOpacity;
	if (ImGui::SliderInt("Base Opacity", &op, 0, 255))
	{
		_sprite.baseOpacity = static_cast<uint8_t>(op);
		stateDirty = true;
	}

	ImGui::SeparatorText("Live State (Read-Only)");
	ImGui::Text("Live Pos: X=%.1f, Y=%.1f", _sprite.x, _sprite.y);
	ImGui::Text("Live Scale: X=%.2f, Y=%.2f", _sprite.scaleX, _sprite.scaleY);
	ImGui::Text("Live Rot: %.1f", _sprite.rotation);
	ImGui::Text("Live Opacity: %d", static_cast<int>(_sprite.opacity));

	const std::string plistKey = GetActivePlistKey();
	const size_t frameCount = !plistKey.empty() ? _frameCache.frameCount(plistKey) : 0;
	if (frameCount > 0)
	{
		ImGui::SeparatorText("Plist Frames");
		ImGui::Text("Loaded Frames: %zu", frameCount);
		_previewFrameIndex = std::max(0, std::min(_previewFrameIndex, static_cast<int>(frameCount) - 1));
		if (ImGui::SliderInt("Preview Frame", &_previewFrameIndex, 0, static_cast<int>(frameCount) - 1))
		{
			_manualPreviewFrame = true;
			stateDirty = true;
		}

		const act2d::SpriteFrame* curFrame = _frameCache.getFrameAt(plistKey, static_cast<size_t>(_previewFrameIndex));
		if (curFrame)
		{
			ImGui::TextUnformatted(curFrame->name.c_str());
		}
	}

	ImGui::SeparatorText("Actions");
	const float availW = ImGui::GetContentRegionAvail().x;
	const ImVec2 halfBtnSize(std::max(60.0f, (availW - ImGui::GetStyle().ItemSpacing.x) * 0.5f), 0.0f);
	const ImVec2 fullBtnSize(availW, 0.0f);

	struct ActionTypeOption
	{
		const char* label;
		ActionType type;
	};
	static const ActionTypeOption kActionOptions[] = {
		{ "MoveTo",   MoveTo   },
		{ "MoveBy",   MoveBy   },
		{ "ScaleTo",  ScaleTo  },
		{ "ScaleBy",  ScaleBy  },
		{ "FadeTo",   FadeTo   },
		{ "FadeIn",   FadeIn   },
		{ "FadeOut",  FadeOut  },
		{ "RotateTo", RotateTo },
		{ "RotateBy", RotateBy },
		{ "Animate",  Animate  }
	};
	constexpr int kOptionCount = static_cast<int>(sizeof(kActionOptions) / sizeof(kActionOptions[0]));

	if (ImGui::Button("Add Action", halfBtnSize))
	{
		ActionNode node{};
		node.type = (_selectedActionIndex >= 0 && _selectedActionIndex < static_cast<int>(_actions.size()))
			? _actions[_selectedActionIndex].type
			: MoveTo;
		node.startTime = _currentTime;
		node.duration = 1.0f;

		switch (node.type)
		{
		case MoveTo: case MoveBy:
			node.targetX = _sprite.x; node.targetY = _sprite.y; break;
		case ScaleTo:
			node.targetScaleX = _sprite.scaleX; node.targetScaleY = _sprite.scaleY; break;
		case FadeTo:
			node.targetOpacity = _sprite.opacity; break;
		case RotateTo:
			node.targetRotation = _sprite.rotation; break;
		case Animate:
			if (!plistKey.empty())
			{
				const std::vector<act2d::SpriteFrame> frames = _frameCache.collectPlistFrames(plistKey);
				for (const auto& sf : frames)
				{
					ActionNode::FrameData fd;
					fd.u0 = sf.rect.x;
					fd.v0 = sf.rect.y;
					fd.u1 = sf.rect.x + sf.rect.w;
					fd.v1 = sf.rect.y + sf.rect.h;
					fd.offsetX = sf.offset.x;
					fd.offsetY = sf.offset.y;
					fd.sourceW = (sf.sourceSize.w > 0.0f) ? sf.sourceSize.w : sf.rect.w;
					fd.sourceH = (sf.sourceSize.h > 0.0f) ? sf.sourceSize.h : sf.rect.h;
					node.frames.push_back(fd);
				}
			}
			break;
		default:
			break;
		}

		_actions.push_back(node);
		_selectedActionIndex = static_cast<int>(_actions.size()) - 1;
		RecalcMaxTime();
		stateDirty = true;
	}
	ImGui::SameLine();
	if (ImGui::Button("Remove", halfBtnSize))
	{
		if (_selectedActionIndex >= 0 && _selectedActionIndex < static_cast<int>(_actions.size()))
		{
			_actions.erase(_actions.begin() + _selectedActionIndex);
			if (_actions.empty()) _selectedActionIndex = -1;
			else if (_selectedActionIndex >= static_cast<int>(_actions.size())) _selectedActionIndex = static_cast<int>(_actions.size()) - 1;
			RecalcMaxTime();
			stateDirty = true;
		}
	}

	ImGui::BeginChild("##action_list", ImVec2(0, 130.0f), true);
	for (int i = 0; i < static_cast<int>(_actions.size()); ++i)
	{
		const auto& a = _actions[i];
		const int typeIdx = std::max(0, std::min(static_cast<int>(a.type), IM_ARRAYSIZE(kActionOptions) - 1));
		char label[128];
		std::snprintf(label, sizeof(label), "[%d] %s (%.2fs ~ %.2fs)", i, kActionOptions[typeIdx].label, a.startTime, a.startTime + a.duration);
		if (ImGui::Selectable(label, _selectedActionIndex == i)) _selectedActionIndex = i;
	}
	ImGui::EndChild();

	if (_selectedActionIndex >= 0 && _selectedActionIndex < static_cast<int>(_actions.size()))
	{
		ActionNode& act = _actions[_selectedActionIndex];
		ImGui::SeparatorText("Selected Action");

		int comboIdx = 0;
		for (int i = 0; i < kOptionCount; ++i)
		{
			if (kActionOptions[i].type == act.type)
			{
				comboIdx = i;
				break;
			}
		}
		if (ImGui::BeginCombo("Action Type", kActionOptions[comboIdx].label))
		{
			for (int i = 0; i < kOptionCount; ++i)
			{
				bool selected = (i == comboIdx);
				if (ImGui::Selectable(kActionOptions[i].label, selected))
				{
					act.type = kActionOptions[i].type;
					stateDirty = true;
				}
				if (selected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}

		bool timeDirty = false;
		timeDirty |= ImGui::DragFloat("Start Time", &act.startTime, 0.05f, 0.0f, 3600.0f, "%.2fs");
		timeDirty |= ImGui::DragFloat("Duration", &act.duration, 0.05f, 0.01f, 3600.0f, "%.2fs");

		switch (act.type)
		{
		case MoveTo: case MoveBy:
			stateDirty |= ImGui::DragFloat("Target X", &act.targetX, 1.0f);
			stateDirty |= ImGui::DragFloat("Target Y", &act.targetY, 1.0f);
			break;
		case ScaleTo:
			stateDirty |= ImGui::DragFloat("Target ScaleX", &act.targetScaleX, 0.02f, 0.05f, 10.0f);
			stateDirty |= ImGui::DragFloat("Target ScaleY", &act.targetScaleY, 0.02f, 0.05f, 10.0f);
			break;
		case FadeTo:
		{
			int tOp = static_cast<int>(act.targetOpacity);
			if (ImGui::SliderInt("Target Opacity", &tOp, 0, 255))
			{
				act.targetOpacity = static_cast<uint8_t>(std::max(0, std::min(255, tOp)));
				stateDirty = true;
			}
			break;
		}
		case RotateTo:
		case RotateBy:
			stateDirty |= ImGui::DragFloat("Target Angle", &act.targetRotation, 1.0f, -360.0f, 360.0f);
			break;
		case Animate:
			ImGui::Text("Frames in Action: %d", static_cast<int>(act.frames.size()));
			if (ImGui::Button("Apply Plist Frames", fullBtnSize) && !plistKey.empty())
			{
				const std::vector<act2d::SpriteFrame> frames = _frameCache.collectPlistFrames(plistKey);
				if (!frames.empty())
				{
					act.frames.clear();
					for (const auto& sf : frames)
					{
						ActionNode::FrameData fd;
						fd.u0 = sf.rect.x;
						fd.v0 = sf.rect.y;
						fd.u1 = sf.rect.x + sf.rect.w;
						fd.v1 = sf.rect.y + sf.rect.h;
						fd.offsetX = sf.offset.x;
						fd.offsetY = sf.offset.y;
						fd.sourceW = (sf.sourceSize.w > 0.0f) ? sf.sourceSize.w : sf.rect.w;
						fd.sourceH = (sf.sourceSize.h > 0.0f) ? sf.sourceSize.h : sf.rect.h;
						act.frames.push_back(fd);
					}
					timeDirty = true;
					stateDirty = true;
				}
			}
			break;
		default:
			break;
		}

		if (timeDirty) RecalcMaxTime();
	}

	ImGui::Separator();
	if (ImGui::Button("Export JSON", fullBtnSize))
	{
		SaveToJson("action_export.json");
	}

	if (stateDirty) UpdateSpriteState();
	ImGui::EndChild();
}

void ActionUI::DrawBottomTimeline()
{
	if (ImGui::Button(_isPlaying ? "Pause" : "Play", ImVec2(80.0f, 32.0f)))
	{
		if (!_isPlaying)
		{
			if (_currentTime >= _maxTime)
			{
				_currentTime = 0.0f;
				UpdateSpriteState();
			}
			_isPlaying = true;
			_manualPreviewFrame = false;
		}
		else
		{
			_isPlaying = false;
		}
	}

	ImGui::SameLine();
	ImGui::SetNextItemWidth(120.0f);
	ImGui::DragFloat("Speed", &_playSpeed, 0.1f, 0.1f, 5.0f, "%.2fx");

	ImGui::SameLine();
	float availW = ImGui::GetContentRegionAvail().x;
	ImGui::SetNextItemWidth(availW - 10.0f);
	if (ImGui::SliderFloat("##time", &_currentTime, 0.0f, _maxTime, "Time: %.2f s"))
	{
		_manualPreviewFrame = false;
		UpdateSpriteState();
	}
}