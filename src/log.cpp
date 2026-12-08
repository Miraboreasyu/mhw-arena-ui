#include "log.h"

#include <share.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>

namespace arena_ui {

namespace {

std::mutex   g_logMu;
FILE*        g_logFp = nullptr;
std::wstring g_pluginDir = L".";

std::wstring GetModuleDir(HMODULE mod) {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(mod, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return L".";
    }
    const std::wstring s(buf, n);
    const std::size_t pos = s.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : s.substr(0, pos);
}

} // namespace

void OpenLog(HMODULE selfMod) {
    std::lock_guard<std::mutex> lk(g_logMu);
    g_pluginDir = GetModuleDir(selfMod);
    if (g_logFp) {
        return;
    }
    const std::wstring path = g_pluginDir + L"\\arena_ui.log";
    g_logFp = _wfsopen(path.c_str(), L"w", _SH_DENYNO);
    if (g_logFp) {
        setvbuf(g_logFp, nullptr, _IONBF, 0);
    }
}

std::wstring GetPluginDir() {
    std::lock_guard<std::mutex> lk(g_logMu);
    return g_pluginDir.empty() ? std::wstring(L".") : g_pluginDir;
}

void CloseLog() {
    std::lock_guard<std::mutex> lk(g_logMu);
    if (g_logFp) {
        std::fclose(g_logFp);
        g_logFp = nullptr;
    }
}

void Logf(const char* fmt, ...) {
    std::lock_guard<std::mutex> lk(g_logMu);
    if (!g_logFp) {
        return;
    }
    SYSTEMTIME st{};
    GetLocalTime(&st);
    std::fprintf(g_logFp, "[%02u:%02u:%02u.%03u] ",
                 st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(g_logFp, fmt, ap);
    va_end(ap);
    std::fputc('\n', g_logFp);
    std::fflush(g_logFp);
}

} // namespace arena_ui
