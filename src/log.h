#pragma once

#include <windows.h>

#include <string>

namespace arena_ui {

void         OpenLog(HMODULE selfMod);
void         CloseLog();
void         Logf(const char* fmt, ...);
std::wstring GetPluginDir();

} // namespace arena_ui
