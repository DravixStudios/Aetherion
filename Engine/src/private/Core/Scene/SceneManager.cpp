#include "Core/Scene/SceneManager.h"

SceneManager* SceneManager::m_instance;

static constexpr size_t SCENE_ARENA_SIZE = 8 * MB;

/** 
* Constructor 
*/
SceneManager::SceneManager() {
	MemoryArena* sceneArena = new MemoryArena(SCENE_ARENA_SIZE);
	this->m_currentScene = new(sceneArena) Scene("DefaultScene");
}

/** 
* Add a scene to our scene map 
*/
void 
SceneManager::AddScene(Scene* scene) {
	if (this->SceneExists(scene->m_name)) {
		spdlog::error("SceneManager::AddScene: Scene with name {0} already exists", scene->m_name);
		return;
	}

	this->m_scenes[scene->m_name] = scene;
}

/** 
* Get scene by name
* 
* @param name Scene name
* 
* @returns Specified scene
*/
Scene* 
SceneManager::GetScene(String name) {
	if (!this->SceneExists(name)) {
		spdlog::error("SceneManager::GetScene: Scene with name {0} not found", name);
		return nullptr;
	}
	
	return this->m_scenes[name];
}

Scene* 
SceneManager::CreateScene(String name) {
	if (this->SceneExists(name)) {
		ASSERT_DESC(false, "Scene already exists");
		return this->m_scenes[name];
	}

	MemoryArena* sceneArena = new MemoryArena(SCENE_ARENA_SIZE);
	this->m_arenas[name] = sceneArena;

	Scene* pScene = new(sceneArena) Scene(name);
	this->m_scenes[name] = pScene;

	return pScene;
}

Scene*
SceneManager::CreateSceneFromAsset(const SceneAsset& sceneAsset) {
	const String name(sceneAsset.header.displayName);

	if (this->SceneExists(name)) {
		ASSERT_DESC(false, "Scene already exists");
		return this->m_scenes[name];
	}

	MemoryArena* sceneArena = new MemoryArena(SCENE_ARENA_SIZE);
	this->m_arenas[name] = sceneArena;

	Scene* pScene = new(sceneArena) Scene(name);
	pScene->SetupFromAsset(sceneAsset);

	return pScene;
}

/** 
* Check if the specified scene exists 
* 
* @param name Scene name
* 
* @returns True if scene exists
*/
bool 
SceneManager::SceneExists(String name) {
	return this->m_scenes.count(name) > 0;
}

/**
* Get the current scene
* 
* @returns The current scene
*/
Scene* 
SceneManager::GetCurrentScene() {
	return this->m_currentScene;
}

/**
* Set the current scene
* 
* @param name Scene name
*/
void 
SceneManager::SetCurrentScene(const String& name) {
	if (this->m_scenes.count(name) <= 0) {
		Logger::Error("SceneManager::SetCurrentScene: Scene {} not found", name);
		return;
	}
	
	Logger::Info("SceneManager::SetCurrentScene: Current scene is {}", name);
	this->m_currentScene = this->m_scenes.at(name);
}

/**
* Scene manager Start method
*/
void 
SceneManager::Start() {
	this->m_currentScene->Start();
}

/**
* Scene manager Update method
*/
void 
SceneManager::Update() {
	this->m_currentScene->Update();
}

SceneManager* 
SceneManager::GetInstance() {
	if (SceneManager::m_instance == nullptr)
		SceneManager::m_instance = new SceneManager();
	return SceneManager::m_instance;
}

/**
* Sets the scene dimensions
* 
* Note: This only changes the 
* current camera dimensions
* 
* @param nWidth Width
* @param nHeight Height
*/
void 
SceneManager::SetDimensions(u32 nWidth, u32 nHeight) {
	this->m_currentScene->m_currentCamera->Resize(nWidth, nHeight);
}