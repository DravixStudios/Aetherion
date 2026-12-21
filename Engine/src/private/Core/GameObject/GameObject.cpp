#include "Core/GameObject/GameObject.h"
#include "Core/Resources/AssetManager.h"

GameObject::GameObject(String name)
{
  m_name = name;

  transform = {};
  transform.location = {0.f, 0.f, 0.f};
  transform.rotation = {0.f, 0.f, 0.f};
  transform.scale = {1.f, 1.f, 1.f};
}

String GameObject::GetName()
{
  return m_name;
}

void GameObject::Start()
{
  for (std::pair<String, Component *> component : m_components)
  {
    component.second->Start();
  }
}

void GameObject::Update()
{
  for (std::pair<String, Component *> component : m_components)
  {
    component.second->Update();
  }
}

Map<String, Component *> GameObject::GetComponents()
{
  return m_components;
}

void GameObject::AddComponent(String name, Component *component)
{
  m_components[name] = component;
}

void GameObject::SetupFromAsset(const GameObjectAsset &asset)
{
  transform = asset.transform;

  /* Handle mesh component */
  if (asset.HasComponent(EAssetComponent::MESH))
  {
    Mesh *pMeshComponent = new Mesh("MeshComponent");
    pMeshComponent->LoadAsset(asset.meshHandle);

    AddComponent("MeshComponent", pMeshComponent);
  }
}