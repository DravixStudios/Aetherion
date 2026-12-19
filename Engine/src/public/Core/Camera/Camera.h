#pragma once
#include "Core/Time.h"
#include "Math/Transform.h"
#include <iostream>

#include "Core/Containers.h"
#include "Utils.h"

class Camera
{
public:
  Camera(String name);
  Transform transform;

  virtual void Start();
  virtual void Update();

  void Resize(uint32_t nWidth, uint32_t nHeight);

  GPUMath::Mat4 GetView() const
  {
    return this->m_view;
  }
  GPUMath::Mat4 GetProjection() const
  {
    return this->m_projection;
  }
  GPUMath::Mat4 GetViewProjection() const
  {
    return this->m_projection * this->m_view;
  }

  GPUMath::Mat4 GetInvViewProjection() const
  {
    return GPUMath::AffineInverse(this->m_view) *
           GPUMath::Inverse(this->m_projection);
  }

private:
  String m_name;

protected:
  Time *m_time;

  GPUMath::Mat4 m_view = GPUMath::Mat4::Identity();
  GPUMath::Mat4 m_projection = GPUMath::Mat4::Identity();

  uint32_t m_nWidth = 1;
  uint32_t m_nHeight = 1;
};