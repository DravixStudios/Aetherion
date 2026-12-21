#include "Core/Camera/EditorCamera.h"

EditorCamera::EditorCamera(String name) : Camera::Camera(name)
{
  m_input = Input::GetInstance();
  m_pitch = 0.f;
  m_yaw = 0.f;
  m_moveSpeed = 10.f;
  m_sensX = .2f;
  m_sensY = .1f;
}

void EditorCamera::Start()
{
  Camera::Start();
}

void EditorCamera::Update()
{
  Camera::Update();

  /* Always recalculate projection with current aspect ratio */
  m_projection = GPUMath::PerspectiveFovRH(
      GPUMath::ToRadians(70.f),
      static_cast<float>(m_nWidth) / static_cast<float>(m_nHeight),
      .01f, 1000.f);

  if (m_input->GetButtonDown(EMouseButton::RIGHT))
  {
    m_input->ShowCursor(false);

    if (m_input->GetKeyDown('W'))
    {
      transform.Translate(transform.Forward() *
                                m_time->deltaTime * m_moveSpeed);
    }

    if (m_input->GetKeyDown('S'))
    {
      transform.Translate(transform.Forward() *
                                m_time->deltaTime * -m_moveSpeed);
    }

    if (m_input->GetKeyDown('D'))
    {
      transform.Translate(transform.Right() *
                                m_time->deltaTime * m_moveSpeed);
    }

    if (m_input->GetKeyDown('A'))
    {
      transform.Translate(transform.Right() *
                                m_time->deltaTime * -m_moveSpeed);
    }

    if (m_input->GetKeyDown('E'))
    {
      transform.Translate(0.f, m_time->deltaTime * 5.f, 0.f);
    }

    if (m_input->GetKeyDown('Q'))
    {
      transform.Translate(0.f, m_time->deltaTime * -5.f, 0.f);
    }

    const float deltaX = m_input->GetDeltaX();
    const float deltaY = m_input->GetDeltaY();
    ;

    // TODO: Implement Pitch rotation lock
    /*float newPitch = m_pitch + deltaY * -0.01f;
    newPitch = glm::clamp(newPitch, -89.f, 89.f);
    float deltaPitchClamped = newPitch - m_pitch;
    m_pitch = newPitch;*/

    // m_pitch = glm::clamp(m_pitch, glm::radians(-89.0f),
    // glm::radians(89.0f));

    transform.Rotate(deltaY * -m_sensY, deltaX * -m_sensX,
                           0.f);

    /*glm::vec3 pos(transform.location.x, transform.location.y,
    transform.location.z); glm::vec3 forward = glm::normalize( glm::vec3(
            transform.Forward().x,
            transform.Forward().y,
            transform.Forward().z
        )
    );*/

    m_view = GPUMath::Mat4::Identity();
    m_view =
        m_view *
        GPUMath::RotationX(GPUMath::ToRadians(transform.rotation.x));
    m_view =
        m_view *
        GPUMath::RotationY(GPUMath::ToRadians(transform.rotation.y));
    m_view =
        GPUMath::Translate(m_view, Vector3{-transform.location.x,
                                                 -transform.location.y,
                                                 transform.location.z});
  }
  else
  {
    m_input->ShowCursor(true);
  }
}