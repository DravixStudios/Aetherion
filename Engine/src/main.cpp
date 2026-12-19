#include "Core/Core.h"
#include "Core/Logger.h"
#include "System/System.h"
#include "Utils.h"
#include <iostream>

#if defined(LOGGING_USE_SPDLOG)
#include <spdlog/spdlog.h>
#endif

Core *g_core = nullptr;

#define VERSION_MAJOR 0
#define VERSION_MINOR 2
#define VERSION_PATCH 1

#if CURRENT_PLATFORM(PLATFORM_WINDOWS)
#if IS_DEBUG_BUILD
#pragma comment(linker, "/SUBSYSTEM:console")
#else
#pragma comment(linker, "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")
#endif
#endif

void SetupExceptionHandler();

int main()
{
  g_core = Core::GetInstance();

#if defined(LOGGING_USE_SPDLOG)
  spdlog::set_level(spdlog::level::debug);
#if IS_DEBUG_BUILD
#endif // IS_DEBUG_BUILD
#endif // LOGGING_USE_SPDLOG
  Logger::Info("Aetherion debug console");
  Logger::Info("Version: {0}.{1}.{2}", VERSION_MAJOR, VERSION_MINOR,
               VERSION_PATCH);
  Logger::Info("Dravix Studios. All rights reserved");

  // SetupExceptionHandler();

  if (g_core == nullptr)
  {
    spdlog::error("Failed to get the Core instance");
    return 1;
  }

  g_core->Init();
  g_core->Update();

  return 0;
}

void SetupExceptionHandler()
{
  System::SpawnProcess(EXCEPTION_HANDLER_PATH);
  System::InstallExceptionHandler();
  System::InitializeHeartbeatSocket();
}