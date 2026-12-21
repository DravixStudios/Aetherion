#include "Math/Transform.h"

Transform::Transform()
{
  location = Vector3{};
  rotation = Vector3{};
  scale = Vector3{1.f, 1.f, 1.f};
}

void Transform::Translate(float x, float y, float z)
{
  location.x += x;
  location.y += y;
  location.z += z;
}

void Transform::Translate(float v)
{
  Translate(v, v, v);
}

void Transform::Translate(Vector3 v)
{
  Translate(v.x, v.y, v.z);
}

void Transform::Rotate(float x, float y, float z)
{
  rotation.x += x;
  rotation.y += y;
  rotation.z += z;
}

void Transform::Rotate(float v)
{
  Rotate(v, v, v);
}

void Transform::Rotate(Vector3 v)
{
  Rotate(v.x, v.y, v.z);
}

Vector3 Transform::Forward()
{
  Vector3 v = Vector3{0.f, 0.f, 1.f};
  return RotatePoint(v);
}

Vector3 Transform::Right()
{
  Vector3 v = Vector3{1.f, 0.f, 0.f};
  return RotatePoint(v);
}

Vector3 Transform::RotatePoint(Vector3 &point)
{
  glm::mat4 rot = glm::mat4(1.f);
  rot = glm::rotate(rot, glm::radians(rotation.y), {0.f, 1.f, 0.f});
  rot = glm::rotate(rot, glm::radians(rotation.x), {1.f, 0.f, 0.f});
  rot = glm::rotate(rot, glm::radians(rotation.z), {0.f, 0.f, 1.f});

  glm::vec4 rotToPoint = rot * glm::vec4(point.x, point.y, point.z, 0.f);
  return {rotToPoint.x, rotToPoint.y, rotToPoint.z};
}
GPUMath::Mat4 Transform::GetWorldMatrix() const
{
  GPUMath::Mat4 world = GPUMath::Mat4::Identity();

  world = GPUMath::Translate(
      world, Vector3(location.x, location.y, location.z));
  world = GPUMath::Rotate(world, GPUMath::ToRadians(rotation));
  world = world * GPUMath::Scale(scale.x, scale.y, scale.z);

  return world;
}