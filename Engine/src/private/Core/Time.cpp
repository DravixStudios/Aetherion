#include "Core/Time.h"

Time *Time::m_instance;

Time::Time()
{
  deltaTime = 0.f;
  m_startTime = std::chrono::high_resolution_clock::now();
  m_currentTime = m_startTime;
  m_lastTime = m_startTime;
}

void Time::Start()
{
}

void Time::PreUpdate()
{
  m_currentTime = std::chrono::high_resolution_clock::now();
  const std::chrono::duration<float> duration =
      m_currentTime - m_lastTime;
  deltaTime = duration.count();
}

void Time::Update()
{
}

void Time::PostUpdate()
{
  m_lastTime = m_currentTime;
}

Time *Time::GetInstance()
{
  if (Time::m_instance == nullptr)
    Time::m_instance = new Time();
  return Time::m_instance;
}