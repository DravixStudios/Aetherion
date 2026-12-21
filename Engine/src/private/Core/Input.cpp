#include "Core/Input.h"

Input *Input::m_instance;

Input::Input()
{
  deltaX = 0.f;
  deltaY = 0.f;
  centerX = 0.f;
  centerY = 0.f;
  m_pWindow = nullptr;
}

void Input::ShowCursor(bool bShow)
{
  if (!bShow)
  {
    /* Disable cursor */
    glfwSetInputMode(m_pWindow, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    /* Get window size */
    int nWidth = 0;
    int nHeight = 0;
    glfwGetWindowSize(m_pWindow, &nWidth, &nHeight);

    /* Calculate center position */
    centerX = static_cast<float>(nWidth / 2);
    centerY = static_cast<float>(nHeight / 2);

    /* Get actual cursor position */
    double posX, posY = 0.f;
    glfwGetCursorPos(m_pWindow, &posX, &posY);

    /* Calculate delta */
    deltaX = centerX - static_cast<float>(posX);
    deltaY = centerY - static_cast<float>(posY);

    /* Move cursor to the center */
    glfwSetCursorPos(m_pWindow, centerX, centerY);
  }
  else
  {
    glfwSetInputMode(m_pWindow, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
  }
}

void Input::SetWindow(GLFWwindow *pWindow)
{
  m_pWindow = pWindow;
}

void Input::SetKey(char key, EInputState state)
{
  m_keys[key] = state;
}

void Input::SetKeyDown(char key)
{
  SetKey(key, EInputState::PRESSED);
}

void Input::SetKeyUp(char key)
{
  SetKey(key, EInputState::RELEASED);
}

void Input::SetButton(EMouseButton btn, EInputState state)
{
  m_buttons[btn] = state;
}

void Input::SetButtonDown(EMouseButton btn)
{
  SetButton(btn, EInputState::PRESSED);
}

void Input::SetButtonUp(EMouseButton btn)
{
  SetButton(btn, EInputState::RELEASED);
}

bool Input::GetKey(char key, EInputState state)
{
  if (m_keys.count(key) < 1)
    return false;

  if (m_keys[key] == state)
    return true;

  return false;
}

bool Input::GetKeyDown(char key)
{
  return GetKey(key, EInputState::PRESSED);
}

bool Input::GetKeyUp(char key)
{
  return GetKey(key, EInputState::RELEASED);
}

bool Input::GetButton(EMouseButton btn, EInputState state)
{
  if (m_buttons.count(btn) < 1)
    return false;

  if (m_buttons[btn] == state)
    return true;

  return false;
}

bool Input::GetButtonDown(EMouseButton btn)
{
  return GetButton(btn, EInputState::PRESSED);
}

bool Input::GetButtonUp(EMouseButton btn)
{
  return GetButton(btn, EInputState::RELEASED);
}

float Input::GetDeltaX()
{
  return deltaX;
}

float Input::GetDeltaY()
{
  return deltaY;
}

void Input::Callback(EInputType nEventType, int nKeyOrButton, int nAction,
                     float posX, float posY)
{
  switch (nEventType)
  {
  case EInputType::KEYBOARD:
    if (nAction == GLFW_PRESS)
      SetKeyDown(static_cast<char>(nKeyOrButton));

    if (nAction == GLFW_RELEASE)
      SetKeyUp(static_cast<char>(nKeyOrButton));

    break;
  case EInputType::MOUSE_BUTTON:
    if (nKeyOrButton == GLFW_MOUSE_BUTTON_LEFT)
    {
      if (nAction == GLFW_PRESS)
        SetButtonDown(EMouseButton::LEFT);

      if (nAction == GLFW_RELEASE)
        SetButtonUp(EMouseButton::LEFT);
    }

    if (nKeyOrButton == GLFW_MOUSE_BUTTON_RIGHT)
    {
      if (nAction == GLFW_PRESS)
        SetButtonDown(EMouseButton::RIGHT);

      if (nAction == GLFW_RELEASE)
        SetButtonUp(EMouseButton::RIGHT);
    }
    break;
  }
}

void Input::KeyCallback(GLFWwindow *pWindow, int nKey, int nScancode,
                        int nAction, int nMods)
{
  Input::GetInstance()->Callback(EInputType::KEYBOARD, nKey, nAction);
}

void Input::MouseButtonCallback(GLFWwindow *pWindow, int nButton, int nAction,
                                int nMods)
{
  Input::GetInstance()->Callback(EInputType::MOUSE_BUTTON, nButton, nAction);
}

void Input::Close()
{
  Vector<char> keysToRemove;
  for (std::pair<char, EInputState> key : m_keys)
  {
    if (key.second == EInputState::RELEASED)
      keysToRemove.push_back(key.first);
  }

  Vector<EMouseButton> buttonsToRemove;
  for (std::pair<EMouseButton, EInputState> button : m_buttons)
  {
    if (button.second == EInputState::RELEASED)
      buttonsToRemove.push_back(button.first);
  }

  for (char key : keysToRemove)
    m_keys.erase(key);

  for (EMouseButton button : buttonsToRemove)
    m_buttons.erase(button);

  deltaX = 0.f;
  deltaY = 0.f;
}

Input *Input::GetInstance()
{
  if (Input::m_instance == nullptr)
    Input::m_instance = new Input();

  return Input::m_instance;
}