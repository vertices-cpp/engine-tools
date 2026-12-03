#include "ActionUI.h"
#include "imgui.h"
#include <algorithm>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <cmath>


// ★ stb_image_write 没有冲突，可以在这里定义一次用于导出图片
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// ⚠️ 注意：由于你的 main.cpp 或 Texture2D.cpp 已经包含过 STB，这里千万别再定义 STB_IMAGE_IMPLEMENTATION
#include "stb_image.h" 
#include "tinyxml2.h"
 

// 把这段放在 ActionUI.cpp 的顶部
static std::string GetFileNameFromPath(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    if (pos != std::string::npos) {
        return path.substr(pos + 1);
    }
    return path;
}
// 需要补充引入这些头文件（放在 ActionUI.cpp 的最上面）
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
#include <algorithm>
#include <cctype>

// 完全跨平台的自动加载函数
void ActionUI::TryLoadInitialResources()
{
    // 👈 直接用 dlg 获取的默认路径（既然你那个能用，这就一定能用）
    std::string resDir = SimpleFileDialog::GetDefaultDir();
    if (resDir.empty()) return;

    // 确保结尾有斜杠，防止拼出 xxx/Resourcesa.png
    if (resDir.back() != '/' && resDir.back() != '\\') {
        resDir += '/';
    }

    std::vector<std::string> candidates;

#if defined(_WIN32)
    std::string searchPath = resDir + "*";
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA(searchPath.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            std::string fname = fd.cFileName;
            if (fname == "." || fname == "..") continue;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                candidates.push_back(resDir + fname);
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
#else
    DIR* dir = opendir(resDir.c_str());
    if (dir) {
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string fname = ent->d_name;
            if (fname == "." || fname == "..") continue;
            
            std::string full = resDir + fname;
            struct stat st;
            if (stat(full.c_str(), &st) == 0 && S_ISREG(st.st_mode)) {
                candidates.push_back(full);
            }
        }
        closedir(dir);
    }
#endif

    std::sort(candidates.begin(), candidates.end());

    for (const auto& p : candidates) {
        size_t dot = p.find_last_of('.');
        if (dot == std::string::npos) continue;
        
        std::string ext = p.substr(dot);
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        
        if (ext == ".plist") {
            loadPlist(p);
        } else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp") {
            loadImage(p);
        }
    }
    
    if (!_loadedSprites.empty() && _activeSpriteIndex < 0) {
        SelectSprite(0);
    }
}
void ActionUI::SelectSprite(int index)
{
    if (index < 0 || index >= static_cast<int>(_loadedSprites.size())) return;

    // 保存当前 Sprite 的状态到旧列表里
    if (_activeSpriteIndex >= 0 && _activeSpriteIndex < static_cast<int>(_loadedSprites.size())) {
        _loadedSprites[_activeSpriteIndex].state = _sprite;
        _loadedSprites[_activeSpriteIndex].frames = _spriteFrames;
    }

    // 切换到新的 Sprite
    _activeSpriteIndex = index;
    LoadedSpriteItem& item = _loadedSprites[_activeSpriteIndex];
    
    _texture = item.texture;
    _sprite = item.state;
    _sprite.texture = _texture;
    _spriteFrames = item.frames;
    
    UpdateSpriteState();
}
namespace
{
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
			act.frames.push_back(fd);

			cur = objEnd + 1;
		}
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

	// 1. 恢复 sprite 初始状态与尺寸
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

	// 2. 恢复 timeline 参数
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

	// 3. 恢复 actions 列表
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

namespace
{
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

		// 序列帧数据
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
					<< ", \"v1\": " << f.v1 << " }";
				if (i + 1 < act.frames.size()) out << ",";
				out << "\n";
			}
			out << innerPad;
		}
		out << "],\n";

		// 子动作（预留 Spawn 等容器结构）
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

void ActionUI::SaveToJson(const std::string& path)
{
	std::ofstream ofs(path.c_str(), std::ios::out | std::ios::trunc);
	if (!ofs.is_open()) return;

	ofs << std::fixed << std::setprecision(4);
	ofs << "{\n";

	// 1. 精灵初始状态与当前变换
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

	// 2. 时间轴元数据
	ofs << "  \"timeline\": {\n";
	ofs << "    \"maxTime\": " << _maxTime << ",\n";
	ofs << "    \"playSpeed\": " << _playSpeed << "\n";
	ofs << "  },\n";

	// 3. 已加载的 Plist 切片信息（方便运行时按帧名或矩形回溯）
	ofs << "  \"spriteFrames\": [";
	if (!_spriteFrames.empty())
	{
		ofs << "\n";
		for (size_t i = 0; i < _spriteFrames.size(); ++i)
		{
			const auto& sf = _spriteFrames[i];
			ofs << "    { \"name\": \"" << EscapeJsonString(sf.name) << "\""
				<< ", \"rect\": { \"x\": " << sf.rect.x
				<< ", \"y\": " << sf.rect.y
				<< ", \"w\": " << sf.rect.w
				<< ", \"h\": " << sf.rect.h << " }"
				<< ", \"offset\": { \"x\": " << sf.offset.x
				<< ", \"y\": " << sf.offset.y << " } }";
			if (i + 1 < _spriteFrames.size()) ofs << ",";
			ofs << "\n";
		}
		ofs << "  ";
	}
	ofs << "],\n";

	// 4. 动作序列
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

void ActionUI::loadPlist(const std::string& path)
{
	tinyxml2::XMLDocument doc;
	if (doc.LoadFile(path.c_str()) != tinyxml2::XML_SUCCESS) return;

	tinyxml2::XMLElement* plistEl = doc.FirstChildElement("plist");
	tinyxml2::XMLElement* root = plistEl ? plistEl->FirstChildElement("dict") : nullptr;
	if (!root) return;

	std::string texName;
	for (tinyxml2::XMLElement* k = root->FirstChildElement("key"); k; k = k->NextSiblingElement("key"))
	{
		if (k->GetText() && std::string(k->GetText()) == "metadata")
		{
			tinyxml2::XMLElement* md = k->NextSiblingElement("dict");
			if (!md) break;
			for (tinyxml2::XMLElement* mk = md->FirstChildElement("key"); mk; mk = mk->NextSiblingElement("key"))
			{
				if (mk->GetText() && std::string(mk->GetText()) == "textureFileName")
				{
					tinyxml2::XMLElement* val = mk->NextSiblingElement("string");
					if (val && val->GetText()) texName = val->GetText();
					break;
				}
			}
			break;
		}
	}

	if (!texName.empty())
	{
		size_t slash = path.find_last_of("/\\");
		std::string baseDir = (slash == std::string::npos) ? "" : path.substr(0, slash + 1);
		loadImage(baseDir + texName);
	}

	_spriteFrames.clear();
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
						break;
					}
				}

				if (hasRect)
				{
					_spriteFrames.push_back(sf);
				}
			}
			break;
		}
	}

	    if (!_spriteFrames.empty())
    {
        Texture2D* tex = _sprite.texture;
        LoadedSpriteItem item;
        item.name = GetFileNameFromPath(path);
        item.path = path;
        item.texture = tex;
        item.frames = _spriteFrames;
        item.state.texture = tex;
        item.state.uvRect = _spriteFrames[0].rect;
        item.state.contentSize.w = _spriteFrames[0].rect.w;
        item.state.contentSize.h = _spriteFrames[0].rect.h;
        item.state.x = _spriteFrames[0].rect.w * 0.5f;
        item.state.y = _spriteFrames[0].rect.h * 0.5f;
        item.state.saveBaseState();

        _loadedSprites.push_back(item);
        SelectSprite(static_cast<int>(_loadedSprites.size()) - 1);
    }

}


ActionUI::ActionUI() {}
ActionUI::~ActionUI() { if (_texture) delete _texture; }

void ActionUI::init(SDL_Renderer* renderer) {
    _renderer = renderer;
    _texture = new Texture2D();
}

void ActionUI::loadImage(const std::string& path) {
    int comp, w, h;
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
    item.state.uvRect = Rect(0, 0, (float)w, (float)h);
    item.state.contentSize = Size((float)w, (float)h);
    item.state.x = w * 0.5f;
    item.state.y = h * 0.5f;
    item.state.saveBaseState();

    _loadedSprites.push_back(item);
    SelectSprite(static_cast<int>(_loadedSprites.size()) - 1);
}


void ActionUI::update(float dt) {
    if (_isPlaying) {
        _currentTime += dt * _playSpeed;
        if (_currentTime > _maxTime) {
            _currentTime = _maxTime;
            _isPlaying = false;
        }
        UpdateSpriteState();
    }
}

void ActionUI::UpdateSpriteState() {
	_sprite.x = _sprite.baseX;
	_sprite.y = _sprite.baseY;
	_sprite.opacity = _sprite.baseOpacity;
	_sprite.scaleX = _sprite.baseScaleX;
	_sprite.scaleY = _sprite.baseScaleY;
	_sprite.rotation = _sprite.baseRotation;

	// 👇 必须加上这两句，把基础锚点应用到实时锚点
	_sprite.anchorX = _sprite.baseAnchorX;
	_sprite.anchorY = _sprite.baseAnchorY;

	if (_sprite.texture) {
		_sprite.uvRect = Rect(0, 0, _sprite.contentSize.w, _sprite.contentSize.h);
	}

	for (const auto& act : _actions) {
		EvaluateAction(act, _currentTime, _sprite);
	}
}

// 自动计算所有动作的最大结束时间
void ActionUI::RecalcMaxTime() {
    float maxT = 1.0f; // 兜底最小1秒
    for (const auto& act : _actions) {
        float endT = act.startTime + act.duration;
        if (endT > maxT) maxT = endT;
    }
    _maxTime = maxT + 1.0f; // 留 1 秒余量
}

void ActionUI::drawUI() {
	ImGuiIO& io = ImGui::GetIO();

	// 主界面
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
	if (_leftPanelW + _rightPanelW > maxSideSum) {
		float scale = maxSideSum / (_leftPanelW + _rightPanelW);
		_leftPanelW = std::max(minSideW, _leftPanelW * scale);
		_rightPanelW = std::max(minSideW, _rightPanelW * scale);
	}

	_timelineH = std::max(115.0f, std::min(_timelineH, std::max(115.0f, totalH - 150.0f)));

	const float topAreaH = std::max(80.0f, totalH - _timelineH - splitterSize);
	const float centerW = std::max(minCenterW, totalW - _leftPanelW - _rightPanelW - splitterSize * 2.0f);

	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

	// 1. 左侧栏
	ImGui::BeginChild("LeftPanel", ImVec2(_leftPanelW, topAreaH), true);
	DrawLeftPanel();
	ImGui::EndChild();

	// 左分隔条（32px 宽，带居中竖线）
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
	if (ImGui::IsItemActive()) {
		_leftPanelW += io.MouseDelta.x;
		_leftPanelW = std::max(minSideW, std::min(_leftPanelW, totalW - _rightPanelW - minCenterW - splitterSize * 2.0f));
	}
	if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
	}

	// 2. 中间画布
	ImGui::SameLine();
	ImGui::BeginChild("CenterCanvas", ImVec2(centerW, topAreaH), true,
		ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	DrawCenterCanvas();
	ImGui::EndChild();

	// 右分隔条（32px 宽，带居中竖线）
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
	if (ImGui::IsItemActive()) {
		_rightPanelW -= io.MouseDelta.x;
		_rightPanelW = std::max(minSideW, std::min(_rightPanelW, totalW - _leftPanelW - minCenterW - splitterSize * 2.0f));
	}
	if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
	}

	// 3. 右侧栏
	ImGui::SameLine();
	ImGui::BeginChild("RightPanel", ImVec2(_rightPanelW, topAreaH), true);
	DrawRightPanel();
	ImGui::EndChild();

	ImGui::PopStyleVar(); // 恢复 ItemSpacing，避免影响下方横向分隔条与时间轴

	// 横向分隔条（32px 高，带居中横线）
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
	if (ImGui::IsItemActive()) {
		_timelineH -= io.MouseDelta.y;
		_timelineH = std::max(90.0f, std::min(_timelineH, totalH - 130.0f));
	}
	if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
	}

	// 4. 底部时间轴
	ImGui::BeginChild("Timeline", ImVec2(totalW, _timelineH), true);
	DrawBottomTimeline();
	ImGui::EndChild();

	ImGui::End();

	// 文件浏览器弹窗
  // 👇 把文件浏览器弹窗放在主窗口 End() 之后，它就是一个顶级窗口，绝对不会被遮住！
	if (_fileDialog.Display()) {
		const std::string& chosen = _fileDialog.GetFilePath();
		if (!chosen.empty()) {
			if (_dialogMode == FileDialogMode::Image) loadImage(chosen);
			else if (_dialogMode == FileDialogMode::Plist) loadPlist(chosen);
			else if (_dialogMode == FileDialogMode::Json) loadJson(chosen);
		}
		_dialogMode = FileDialogMode::None;
	}
	else if (!_fileDialog.IsOpen()) {
		_dialogMode = FileDialogMode::None;
	}
}

void ActionUI::DrawLeftPanel() {
	const float w = ImGui::GetContentRegionAvail().x;
	const float btnH = 46.0f;
	const ImVec2 fullBtn(w, btnH);
	const ImVec2 halfBtn(std::max(50.0f, (w - ImGui::GetStyle().ItemSpacing.x) * 0.5f), btnH);

	// 1. 模式切换
	ImGui::Text("Mode");
	ImGui::Separator();
	const bool is2dx = (_coordMode == CoordMode::Cocos2dx);
	if (ImGui::Button(is2dx ? "[2dx]" : "2dx", halfBtn)) { _coordMode = CoordMode::Cocos2dx; UpdateSpriteState(); }
	ImGui::SameLine();
	const bool isSdl = (_coordMode == CoordMode::SDL);
	if (ImGui::Button(isSdl ? "[SDL]" : "SDL", halfBtn)) { _coordMode = CoordMode::SDL; UpdateSpriteState(); }

	ImGui::Spacing();

	// 2. 加载区域
	ImGui::Text("Load Resource");
	ImGui::Separator();
	// 2. 加载区域
	ImGui::Text("Load Resource");
	ImGui::Separator();

	if (ImGui::Button("Load Image", fullBtn)) {
		_dialogMode = FileDialogMode::Image;
		// 👈 把第三个参数删了，或者留空，让它调用内部默认的 GetDefaultDir()
		_fileDialog.Open("Select Image", ".png,.jpg,.jpeg,.bmp");
	}
	if (ImGui::Button("Load Plist", fullBtn)) {
		_dialogMode = FileDialogMode::Plist;
		_fileDialog.Open("Select Plist", ".plist");
	}
	if (ImGui::Button("Load JSON", fullBtn)) {
		_dialogMode = FileDialogMode::Json;
		_fileDialog.Open("Select JSON", ".json");
	}

	ImGui::Spacing();

	// 3. 已加载 Sprite 列表
	ImGui::Text("Loaded Sprites (%d)", static_cast<int>(_loadedSprites.size()));
	ImGui::Separator();
	ImGui::BeginChild("##loaded_sprites_list", ImVec2(0, 0), true);
	for (int i = 0; i < static_cast<int>(_loadedSprites.size()); ++i) {
		const auto& sp = _loadedSprites[i];
		ImGui::PushID(i);
		bool selected = (i == _activeSpriteIndex);
		std::string title = selected ? ("[Active] " + sp.name) : sp.name;
		if (ImGui::Selectable(title.c_str(), selected)) SelectSprite(i);
		ImGui::TextWrapped("Path: %s", sp.path.c_str());
		ImGui::Separator();
		ImGui::PopID();
	}
	ImGui::EndChild();
}



void ActionUI::DrawCenterCanvas()
{
	// 顶部缩放工具栏
	ImGui::SetNextItemWidth(200.0f);
	if (ImGui::SliderFloat("Zoom", &_viewScale, 0.1f, 10.0f, "%.2fx")) {
		_viewOffsetX = 0.0f;
		_viewOffsetY = 0.0f;
	}
	ImGui::SameLine();
	if (ImGui::Button("Reset")) {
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

	// 1. 画坐标系原点十字线（钳位到画布内，并提高可见度）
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

	// 交互：平移和缩放
	if (ImGui::IsItemHovered()) {
		if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle) || ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
			ImVec2 delta = ImGui::GetIO().MouseDelta;
			_viewOffsetX += delta.x;
			_viewOffsetY += delta.y;
		}
		float wheel = ImGui::GetIO().MouseWheel;
		if (wheel != 0.0f) {
			float oldScale = _viewScale;
			_viewScale = std::max(0.1f, std::min(_viewScale * (wheel > 0.0f ? 1.1f : 0.9f), 16.0f));
			ImVec2 mousePos = ImGui::GetIO().MousePos;
			float mx = mousePos.x - baseOriginX;
			float my = mousePos.y - baseOriginY;
			_viewOffsetX = mousePos.x - baseOriginX - mx * (_viewScale / oldScale);
			_viewOffsetY = mousePos.y - baseOriginY - my * (_viewScale / oldScale);
		}
	}

	// 2. 计算宽高、旋转与锚点屏幕坐标
	const float anchorX = std::max(0.0f, std::min(_sprite.anchorX, 1.0f));
	const float anchorY = std::max(0.0f, std::min(_sprite.anchorY, 1.0f));
	const float baseW = (_sprite.uvRect.w > 0.0f) ? _sprite.uvRect.w : (_sprite.contentSize.w > 0.0f ? _sprite.contentSize.w : 48.0f);
	const float baseH = (_sprite.uvRect.h > 0.0f) ? _sprite.uvRect.h : (_sprite.contentSize.h > 0.0f ? _sprite.contentSize.h : 48.0f);
	const float w = std::max(12.0f, baseW * _sprite.scaleX * _viewScale);
	const float h = std::max(12.0f, baseH * _sprite.scaleY * _viewScale);

	const float rad = _sprite.rotation * (3.14159265358979323846f / 180.0f);
	const float cosR = std::cos(rad);
	const float sinR = std::sin(rad);

	// 锚点所在屏幕位置
	const float anchorScreenX = originX + _sprite.x * _viewScale;
	const float anchorScreenY = originY + _sprite.y * ySign * _viewScale;

	// 3. 以锚点为 (0, 0) 计算四角相对偏移（2dx: anchorY=0 在底边, 1 在顶边；SDL: anchorY=0 在顶边, 1 在底边）
	const float xLeft = -anchorX * w;
	const float xRight = (1.0f - anchorX) * w;
	const float yTop = is2dx ? (-(1.0f - anchorY) * h) : (-anchorY * h);
	const float yBot = is2dx ? (anchorY * h) : ((1.0f - anchorY) * h);

	ImVec2 localCorners[4] = {
		ImVec2(xLeft,  yTop),
		ImVec2(xRight, yTop),
		ImVec2(xRight, yBot),
		ImVec2(xLeft,  yBot)
	};

	ImVec2 p[4];
	for (int i = 0; i < 4; ++i) {
		p[i] = ImVec2(
			localCorners[i].x * cosR - localCorners[i].y * sinR + anchorScreenX,
			localCorners[i].x * sinR + localCorners[i].y * cosR + anchorScreenY
		);
	}

	// 4. 渲染贴图
	if (_texture && _texture->getTexture()) {
		const float rawTexW = (_texture->getWidth() > 0) ? static_cast<float>(_texture->getWidth()) : baseW;
		const float rawTexH = (_texture->getHeight() > 0) ? static_cast<float>(_texture->getHeight()) : baseH;
		float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
		if (rawTexW > 0.0f && rawTexH > 0.0f && _sprite.uvRect.w > 0.0f && _sprite.uvRect.h > 0.0f) {
			u0 = std::max(0.0f, std::min(_sprite.uvRect.x / rawTexW, 1.0f));
			v0 = std::max(0.0f, std::min(_sprite.uvRect.y / rawTexH, 1.0f));
			u1 = std::max(0.0f, std::min((_sprite.uvRect.x + _sprite.uvRect.w) / rawTexW, 1.0f));
			v1 = std::max(0.0f, std::min((_sprite.uvRect.y + _sprite.uvRect.h) / rawTexH, 1.0f));
		}
		drawList->AddImageQuad(
			(ImTextureID)(intptr_t)_texture->getTexture(),
			p[0], p[1], p[2], p[3],
			ImVec2(u0, v0), ImVec2(u1, v0), ImVec2(u1, v1), ImVec2(u0, v1),
			IM_COL32(255, 255, 255, _sprite.opacity)
		);
	}
	else {
		drawList->AddQuadFilled(p[0], p[1], p[2], p[3], IM_COL32(70, 120, 180, 90));
	}
	drawList->AddQuad(p[0], p[1], p[2], p[3], IM_COL32(64, 180, 255, 220), 1.5f);

	// 5. 绘制锚点红圈并处理拖拽
	drawList->AddCircle(ImVec2(anchorScreenX, anchorScreenY), 8.0f, IM_COL32(255, 80, 80, 255), 12, 2.0f);
	drawList->AddLine(ImVec2(anchorScreenX - 12, anchorScreenY), ImVec2(anchorScreenX + 12, anchorScreenY), IM_COL32(255, 80, 80, 255), 1.0f);
	drawList->AddLine(ImVec2(anchorScreenX, anchorScreenY - 12), ImVec2(anchorScreenX, anchorScreenY + 12), IM_COL32(255, 80, 80, 255), 1.0f);

	const float distToAnchor = std::hypot(ImGui::GetIO().MousePos.x - anchorScreenX, ImGui::GetIO().MousePos.y - anchorScreenY);
	const bool isAnchorHovered = (distToAnchor < 15.0f);

	if (ImGui::IsItemActive()) {
		if (isAnchorHovered) {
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
		else if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
			ImVec2 dragDelta = ImGui::GetIO().MouseDelta;
			_sprite.x += dragDelta.x / _viewScale;
			_sprite.y += (dragDelta.y * ySign) / _viewScale;
			_sprite.baseX = _sprite.x;
			_sprite.baseY = _sprite.y;
			UpdateSpriteState();
		}
	}
}



void ActionUI::DrawRightPanel() {
	ImGui::BeginChild("##right_panel", ImVec2(0, 0), true);

	bool stateDirty = false;

	// 1. 基础状态编辑（修改的是 baseX/baseY/baseScale/baseRotation）
	ImGui::SeparatorText("Base State (Init)");

	stateDirty |= ImGui::DragFloat("X", &_sprite.baseX, 1.0f);
	stateDirty |= ImGui::DragFloat("Y", &_sprite.baseY, 1.0f);

	// 👇 就是这里！加上锚点控制（范围 0.0 ~ 1.0）
	stateDirty |= ImGui::DragFloat("Anchor X", &_sprite.baseAnchorX, 0.01f, 0.0f, 1.0f);
	stateDirty |= ImGui::DragFloat("Anchor Y", &_sprite.baseAnchorY, 0.01f, 0.0f, 1.0f);
	// 如果你想要个小提示：
	// ImGui::TextDisabled("(0.5, 0.5) = Center, (0.5, 1.0) = Top, (0.5, 0) = Bottom");

	// 👇 原有的基础缩放和旋转
	stateDirty |= ImGui::DragFloat("Scale X", &_sprite.baseScaleX, 0.05f, 0.1f, 10.0f);
	stateDirty |= ImGui::DragFloat("Scale Y", &_sprite.baseScaleY, 0.05f, 0.1f, 10.0f);
	stateDirty |= ImGui::DragFloat("Rotation", &_sprite.baseRotation, 1.0f, -360.0f, 360.0f);

	int op = _sprite.baseOpacity;
	if (ImGui::SliderInt("Base Opacity", &op, 0, 255)) {
		_sprite.baseOpacity = (uint8_t)op;
		stateDirty = true;
	}

	// 2. 实时状态展示（只读，让你知道动作算出来到了哪）
	ImGui::SeparatorText("Live State (Read-Only)");
	ImGui::Text("Live Pos: X=%.1f, Y=%.1f", _sprite.x, _sprite.y);
	ImGui::Text("Live Scale: X=%.2f, Y=%.2f", _sprite.scaleX, _sprite.scaleY);
	ImGui::Text("Live Rot: %.1f", _sprite.rotation);
	ImGui::Text("Live Opacity: %d", static_cast<int>(_sprite.opacity));

	// 3. Plist 序列帧信息
	if (!_spriteFrames.empty()) {
		ImGui::SeparatorText("Plist Frames");
		ImGui::Text("Loaded Frames: %d", static_cast<int>(_spriteFrames.size()));
		static int previewFrameIdx = 0;
		previewFrameIdx = std::max(0, std::min(previewFrameIdx, static_cast<int>(_spriteFrames.size()) - 1));
		if (ImGui::SliderInt("Preview Frame", &previewFrameIdx, 0, static_cast<int>(_spriteFrames.size()) - 1)) {
			const auto& sf = _spriteFrames[previewFrameIdx];
			_sprite.uvRect = sf.rect;
			_sprite.contentSize.w = sf.rect.w;
			_sprite.contentSize.h = sf.rect.h;
			stateDirty = true;
		}
		ImGui::TextUnformatted(_spriteFrames[previewFrameIdx].name.c_str());
	}

	// 4. Actions 列表
	ImGui::SeparatorText("Actions");
	const float availW = ImGui::GetContentRegionAvail().x;
	const ImVec2 halfBtnSize(std::max(60.0f, (availW - ImGui::GetStyle().ItemSpacing.x) * 0.5f), 0.0f);
	const ImVec2 fullBtnSize(availW, 0.0f);

	struct ActionTypeOption {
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

	if (ImGui::Button("Add Action", halfBtnSize)) {
		ActionNode node{};
		node.type = (_selectedActionIndex >= 0 && _selectedActionIndex < static_cast<int>(_actions.size()))
			? _actions[_selectedActionIndex].type
			: MoveTo;
		node.startTime = _currentTime;
		node.duration = 1.0f;

		switch (node.type) {
		case MoveTo: case MoveBy:
			node.targetX = _sprite.x; node.targetY = _sprite.y; break;
		case ScaleTo:
			node.targetScaleX = _sprite.scaleX; node.targetScaleY = _sprite.scaleY; break;
		case FadeTo:
			node.targetOpacity = _sprite.opacity; break;
		case RotateTo:
			node.targetRotation = _sprite.rotation; break;
		case Animate:
			if (!_spriteFrames.empty()) {
				for (const auto& sf : _spriteFrames) {
					ActionNode::FrameData fd;
					fd.u0 = sf.rect.x; fd.v0 = sf.rect.y;
					fd.u1 = sf.rect.x + sf.rect.w; fd.v1 = sf.rect.y + sf.rect.h;
					node.frames.push_back(fd);
				}
			}
			break;
		default: break;
		}

		_actions.push_back(node);
		_selectedActionIndex = static_cast<int>(_actions.size()) - 1;
		RecalcMaxTime();
		stateDirty = true;
	}

	ImGui::SameLine();
	if (ImGui::Button("Remove", halfBtnSize)) {
		if (_selectedActionIndex >= 0 && _selectedActionIndex < static_cast<int>(_actions.size())) {
			_actions.erase(_actions.begin() + _selectedActionIndex);
			if (_actions.empty()) _selectedActionIndex = -1;
			else if (_selectedActionIndex >= static_cast<int>(_actions.size())) _selectedActionIndex = static_cast<int>(_actions.size()) - 1;
			RecalcMaxTime();
			stateDirty = true;
		}
	}

	ImGui::BeginChild("##action_list", ImVec2(0, 130.0f), true);
	for (int i = 0; i < static_cast<int>(_actions.size()); ++i) {
		const auto& a = _actions[i];
		const int typeIdx = std::max(0, std::min(static_cast<int>(a.type), IM_ARRAYSIZE(kActionOptions) - 1));
		char label[128];
		snprintf(label, sizeof(label), "[%d] %s (%.2fs ~ %.2fs)", i, kActionOptions[typeIdx], a.startTime, a.startTime + a.duration);
		if (ImGui::Selectable(label, _selectedActionIndex == i)) _selectedActionIndex = i;
	}
	ImGui::EndChild();

	if (_selectedActionIndex >= 0 && _selectedActionIndex < static_cast<int>(_actions.size())) {
		ActionNode& act = _actions[_selectedActionIndex];
		ImGui::SeparatorText("Selected Action");

		int comboIdx = 0;
		for (int i = 0; i < kOptionCount; ++i) {
			if (kActionOptions[i].type == act.type) {
				comboIdx = i;
				break;
			}
		}
		if (ImGui::BeginCombo("Action Type", kActionOptions[comboIdx].label)) {
			for (int i = 0; i < kOptionCount; ++i) {
				bool selected = (i == comboIdx);
				if (ImGui::Selectable(kActionOptions[i].label, selected)) {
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

		switch (act.type) {
		case MoveTo: case MoveBy:
			stateDirty |= ImGui::DragFloat("Target X", &act.targetX, 1.0f);
			stateDirty |= ImGui::DragFloat("Target Y", &act.targetY, 1.0f);
			break;
		case ScaleTo:
			stateDirty |= ImGui::DragFloat("Target ScaleX", &act.targetScaleX, 0.02f, 0.05f, 10.0f);
			stateDirty |= ImGui::DragFloat("Target ScaleY", &act.targetScaleY, 0.02f, 0.05f, 10.0f);
			break;
		case FadeTo: {
			int tOp = static_cast<int>(act.targetOpacity);
			if (ImGui::SliderInt("Target Opacity", &tOp, 0, 255)) {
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
			if (ImGui::Button("Apply Plist Frames", fullBtnSize) && !_spriteFrames.empty()) {
				act.frames.clear();
				for (const auto& sf : _spriteFrames) {
					ActionNode::FrameData fd;
					fd.u0 = sf.rect.x; fd.v0 = sf.rect.y;
					fd.u1 = sf.rect.x + sf.rect.w; fd.v1 = sf.rect.y + sf.rect.h;
					act.frames.push_back(fd);
				}
				timeDirty = true; stateDirty = true;
			}
			break;
		}

		if (timeDirty) RecalcMaxTime();
	}

	ImGui::Separator();
	if (ImGui::Button("Export JSON", fullBtnSize)) {
		SaveToJson("action_export.json");
	}

	if (stateDirty) UpdateSpriteState();
	ImGui::EndChild();
}


void ActionUI::DrawBottomTimeline() {
	// 强制一行
	if (ImGui::Button(_isPlaying ? "Pause" : "Play", ImVec2(80.0f, 32.0f))) {
		if (!_isPlaying) {
			if (_currentTime >= _maxTime) {
				_currentTime = 0.0f;
				UpdateSpriteState();
			}
			_isPlaying = true;
		}
		else {
			_isPlaying = false;
		}
	}

	ImGui::SameLine();
	ImGui::SetNextItemWidth(120.0f);
	ImGui::DragFloat("Speed", &_playSpeed, 0.1f, 0.1f, 5.0f, "%.2fx");

	ImGui::SameLine();
	// 减去前面的宽度后，让滑块填满剩余空间
	float availW = ImGui::GetContentRegionAvail().x;
	ImGui::SetNextItemWidth(availW - 10.0f);
	if (ImGui::SliderFloat("##time", &_currentTime, 0.0f, _maxTime, "Time: %.2f s")) {
		UpdateSpriteState();
	}
}

