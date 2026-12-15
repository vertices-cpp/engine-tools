#ifndef _ACTION_UI_H_
#define _ACTION_UI_H_

#include <string>
#include <vector>
#include "ActionNode.h"
#include "SimpleFileDialog.h"
#include "Sprite.h"
#include "Texture2D.h"
#include "act2d_frame_cache.h"
#include "imgui.h"

struct LoadedSpriteItem
{
	std::string name;
	std::string path;
	Texture2D* texture = nullptr;
	Sprite state;

	// 每个独立 Sprite 各自维护的刻度条目序列（action_001 ~ action_n）
	std::vector<ActionStep> steps;
	int selectedStepIndex = -1;

	// 每个独立 Sprite 各自的时间刻度与播放状态（便于多背景/多精灵来回循环）
	int currentTick = 0;
	int maxTick = 0;
	bool isPlaying = false;
	float tickAccum = 0.0f;

	// 图集预览帧状态
	int previewFrameIndex = 0;
	bool manualPreviewFrame = false;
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

	void SyncAllSpritesState();

private:
	LoadedSpriteItem* GetActiveSpriteItem();
	const LoadedSpriteItem* GetActiveSpriteItem() const;

	void SelectSprite(int index);
	void AppendStepForItem(LoadedSpriteItem& item, int tick, int frameIndex);
	void RebuildStepNames(LoadedSpriteItem& item);

	void DrawLeftPanel();
	void DrawCenterCanvas();
	void AlignPlistFramesToBase(LoadedSpriteItem& item);
	void DrawRightPanel();
	void DrawBottomTimeline();

	void UpdateSpriteState();
	void RecalcMaxTick();

private:
	SDL_Renderer* _renderer = nullptr;
	Texture2D* _texture = nullptr;

	Sprite _sprite;
	act2d::SpriteFrameCache _frameCache;

	std::vector<LoadedSpriteItem> _loadedSprites;
	int _activeSpriteIndex = -1;

	// 播放步进参数（每秒走多少个刻度）
	float _ticksPerSecond = 12.0f;
	float _playSpeed = 1.0f;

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

	// 相机视口（世界可见区，默认 20,20,400x400）
	float _camX = 20.0f;
	float _camY = 20.0f;
	float _camW = 400.0f;
	float _camH = 400.0f;

	// 记录上一帧相机位置，用于计算移动增量并同步精灵位置（不改 steps 内容）
	bool _hasPrevCam = false;
	float _prevCamX = 20.0f;
	float _prevCamY = 20.0f;
};

#endif