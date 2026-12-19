#pragma once
#include "Core/Containers.h"
#include <iostream>

class Component
{
public:
  Component(String name);

  virtual void Start();
  virtual void Update();

protected:
  String m_name;
};