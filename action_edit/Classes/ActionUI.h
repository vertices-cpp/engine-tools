#ifndef _ACTION_UI_H_
#define _ACTION_UI_H_

#include <vector>
#include <string>
#include "Texture2D.h"
#include "Sprite.h"
#include "ActionNode.h"
#include "act2d_frame_cache.h"
#include "SimpleFileDialog.h"
#include "imgui.h"

struct LoadedSpriteItem
{
	std::string name;
	std::string path;
	Texture2D* texture = nullptr;
	Sprite state;
};

enum class FileDialogMode
{
	None,
	Image,
	Plist,
	Json
};

enum class CoordMode
{
	Cocos2dx, // Y 轴向上为正
	SDL       // Y 轴向下为正
};

class ActionUI
{
public:
	ActionUI();
	~ActionUI();

	void init(SDL_Renderer* renderer);
	std::string GetActivePlistKey() const;
	void RemoveSprite(int index);
	void update(float dt);
	void drawUI();

	void loadImage(const std::string& path);
	void loadPlist(const std::string& path);
	void loadJson(const std::string& path);
	void SaveToJson(const std::string& path);

private:
	void SelectSprite(int index);
	void TryLoadInitialResources();

	void DrawLeftPanel();
	void DrawCenterCanvas();
	void DrawRightPanel();
	void DrawBottomTimeline();

	void UpdateSpriteState();
	void RecalcMaxTime();

private:
	SDL_Renderer* _renderer = nullptr;
	Texture2D* _texture = nullptr;

	Sprite _sprite;
	act2d::SpriteFrameCache _frameCache;

	std::vector<LoadedSpriteItem> _loadedSprites;
	int _activeSpriteIndex = -1;

	std::vector<ActionNode> _actions;
	int _selectedActionIndex = -1;

	// 时间轴控制
	float _currentTime = 0.0f;
	float _maxTime = 5.0f;
	bool _isPlaying = false;
	float _playSpeed = 1.0f;

	// 预览帧控制
	int _previewFrameIndex = 0;
	bool _manualPreviewFrame = false;

	// 面板与画布视图状态
	CoordMode _coordMode = CoordMode::Cocos2dx;
	float _leftPanelW = 165.0f;
	float _rightPanelW = 185.0f;
	float _timelineH = 125.0f;
	FileDialogMode _dialogMode = FileDialogMode::None;

	ImVec2 _viewOffset = ImVec2(0, 0);
	float _viewOffsetX = 0.0f;
	float _viewOffsetY = 0.0f;
	float _viewScale = 1.0f;

	SimpleFileDialog _fileDialog;
};

#endif