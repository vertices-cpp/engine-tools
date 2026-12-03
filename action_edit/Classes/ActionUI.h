#ifndef _ACTION_UI_H_
#define _ACTION_UI_H_

#include <vector>
#include <string>
#include "Texture2D.h"
#include "Sprite.h"
#include "ActionNode.h"
#include "SimpleFileDialog.h"
#include "imgui.h"


struct LoadedSpriteItem
{
    std::string name;
    std::string path;
    Texture2D* texture = nullptr;
    Sprite state;
    std::vector<SpriteFrame> frames;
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


    


class ActionUI {
	 

	std::vector<LoadedSpriteItem> _loadedSprites;
	int _activeSpriteIndex = -1;
	void SelectSprite(int index);
	void TryLoadInitialResources();


	CoordMode _coordMode = CoordMode::Cocos2dx;


	float _leftPanelW = 165.0f;
	float _rightPanelW = 185.0f;
	float _timelineH = 125.0f;


	FileDialogMode _dialogMode = FileDialogMode::None;


public:
	ActionUI();
	~ActionUI();

	void init(SDL_Renderer* renderer);
	void update(float dt);
	void drawUI();

	void loadImage(const std::string& path);
	void loadPlist(const std::string& path); // 👈 补上
	void loadJson(const std::string& path);  // 👈 补上
	void SaveToJson(const std::string& path);// 👈 补上

private:
	SDL_Renderer* _renderer = nullptr;
	Texture2D* _texture = nullptr;

	Sprite _sprite;
	std::vector<ActionNode> _actions;
	int _selectedActionIndex = -1;

	// 👇 补上，存切片坐标
	std::vector<SpriteFrame> _spriteFrames;

	// 时间轴控制
	float _currentTime = 0.0f;
	float _maxTime = 5.0f;
	bool _isPlaying = false;
	float _playSpeed = 1.0f;


	ImVec2 _viewOffset = ImVec2(0, 0);
	float _viewOffsetX = 0.0f;
	float _viewOffsetY = 0.0f;
	float _viewScale = 1.0f;

	SimpleFileDialog _fileDialog;

	void DrawLeftPanel();
	void DrawCenterCanvas();
	void DrawRightPanel();
	void DrawBottomTimeline();

	void UpdateSpriteState();
	void RecalcMaxTime();
};

#endif