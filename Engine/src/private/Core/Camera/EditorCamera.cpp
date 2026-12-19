#include "Core/Camera/EditorCamera.h"

EditorCamera::EditorCamera(String name) : Camera::Camera(name)
{
  this->m_input = Input::GetInstance();
  this->m_pitch = 0.f;
  this->m_yaw = 0.f;
  this->m_moveSpeed = 10.f;
  this->m_sensX = .2f;
  this->m_sensY = .1f;
}

void EditorCamera::Start()
{
  Camera::Start();
}

void EditorCamera::Update()
{
  Camera::Update();

  /* Always recalculate projection with current aspect ratio */
  this->m_projection = GPUMath::PerspectiveFovRH(
      GPUMath::ToRadians(70.f),
      static_cast<float>(this->m_nWidth) / static_cast<float>(this->m_nHeight),
      .01f, 1000.f);

  if (this->m_input->GetButtonDown(EMouseButton::RIGHT))
  {
    this->m_input->ShowCursor(false);

    if (this->m_input->GetKeyDown('W'))
    {
      this->transform.Translate(this->transform.Forward() *
                                this->m_time->deltaTime * this->m_moveSpeed);
    }

    if (this->m_input->GetKeyDown('S'))
    {
      this->transform.Translate(this->transform.Forward() *
                                this->m_time->deltaTime * -this->m_moveSpeed);
    }

    if (this->m_input->GetKeyDown('D'))
    {
      this->transform.Translate(this->transform.Right() *
                                this->m_time->deltaTime * this->m_moveSpeed);
    }

    if (this->m_input->GetKeyDown('A'))
    {
      this->transform.Translate(this->transform.Right() *
                                this->m_time->deltaTime * -this->m_moveSpeed);
    }

    if (this->m_input->GetKeyDown('E'))
    {
      this->transform.Translate(0.f, this->m_time->deltaTime * 5.f, 0.f);
    }

    if (this->m_input->GetKeyDown('Q'))
    {
      this->transform.Translate(0.f, this->m_time->deltaTime * -5.f, 0.f);
    }

    const float deltaX = this->m_input->GetDeltaX();
    const float deltaY = this->m_input->GetDeltaY();
    ;

    // TODO: Implement Pitch rotation lock
    /*float newPitch = m_pitch + deltaY * -0.01f;
    newPitch = glm::clamp(newPitch, -89.f, 89.f);
    float deltaPitchClamped = newPitch - this->m_pitch;
    this->m_pitch = newPitch;*/

    // this->m_pitch = glm::clamp(this->m_pitch, glm::radians(-89.0f),
    // glm::radians(89.0f));

    this->transform.Rotate(deltaY * -this->m_sensY, deltaX * -this->m_sensX,
                           0.f);

    /*glm::vec3 pos(this->transform.location.x, this->transform.location.y,
    this->transform.location.z); glm::vec3 forward = glm::normalize( glm::vec3(
            this->transform.Forward().x,
            this->transform.Forward().y,
            this->transform.Forward().z
        )
    );*/

    this->m_view = GPUMath::Mat4::Identity();
    this->m_view =
        this->m_view *
        GPUMath::RotationX(GPUMath::ToRadians(this->transform.rotation.x));
    this->m_view =
        this->m_view *
        GPUMath::RotationY(GPUMath::ToRadians(this->transform.rotation.y));
    this->m_view =
        GPUMath::Translate(this->m_view, Vector3{-this->transform.location.x,
                                                 -this->transform.location.y,
                                                 this->transform.location.z});
  }
  else
  {
    this->m_input->ShowCursor(true);
  }
}