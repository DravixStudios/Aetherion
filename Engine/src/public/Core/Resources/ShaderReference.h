#pragma once
#include "Core/Containers.h"

struct ShaderReference
{
  Path shaderPath;

  bool operator!() const
  {
    return shaderPath.Length() <= 0;
  }
};