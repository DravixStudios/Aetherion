#pragma once
#include "Containers.h"
#include "Core/Memory/MemoryArena.h"
#include <Shared.Common.h>

static constexpr u32 GLOBAL_ARENA_SIZE = 256 * MB;
inline MemoryArena GLOBAL_ARENA(GLOBAL_ARENA_SIZE);