#include "Core/Camera/Camera.h"

Camera::Camera(String name)
{
  m_name = name;
  transform.location = {0.f, 0.f, 0.f};
  transform.rotation = {0.f, 0.f, 0.f};
  transform.scale = {1.f, 1.f, 1.f};
  m_time = Time::GetInstance();
}

void Camera::Start()
{
}

void Camera::Update()
{
}

/**
 * Resizes the camera
 *
 * @param nWidth New width
 * @param nHeight New height
 */
void Camera::Resize(uint32_t nWidth, uint32_t nHeight)
{
  if (nWidth <= 0 || nHeight <= 0)
  {
    Logger::Error("Camera::Resize: Width or height can't be 0");
    return;
  }

  m_nWidth = nWidth;
  m_nHeight = nHeight;
}