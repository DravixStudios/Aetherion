#pragma once
#include <iostream>
#include <map>
#include <spdlog/spdlog.h>

#include "Core/Scene/Scene.h"
#include "Core/Memory/MemoryArena.h"
#include "Core/Resources/SceneAsset.h"

class SceneManager {
public:
	SceneManager();

	void AddScene(Scene* scene);
	Scene* GetScene(String name);

	Scene* CreateScene(String name);
	Scene* CreateSceneFromAsset(const SceneAsset& sceneAsset);

	bool SceneExists(String name);

	Scene* GetCurrentScene();
	void SetCurrentScene(const String& name);

	void Start();
	void Update();

	void SetDimensions(u32 nWidth, u32 nHeight);

	static SceneManager* GetInstance();
private:
	Scene* m_currentScene;
	Map<String, Scene*> m_scenes;
	Map<String, MemoryArena*> m_arenas;

	static SceneManager* m_instance;
};