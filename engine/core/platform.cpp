/*
MIT License

Copyright (c) 2021 - 2026 Aryan Baburajan

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "core/platform.h"
#include <cstdlib>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#include <shellapi.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

namespace dt {
std::filesystem::path platform::executable_directory() {
#ifdef _WIN32
    std::vector<wchar_t> buffer(1024);
    for (;;) {
        DWORD n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (!n) throw std::runtime_error("Cannot determine executable path");
        if (n < buffer.size()) return std::filesystem::path(std::wstring(buffer.data(), n)).parent_path();
        buffer.resize(buffer.size() * 2);
    }
#elif defined(__linux__)
    std::vector<char> buffer(1024);
    for (;;) {
        auto n = readlink("/proc/self/exe", buffer.data(), buffer.size());
        if (n < 0) throw std::runtime_error("Cannot determine executable path");
        if (static_cast<size_t>(n) < buffer.size()) return std::filesystem::path(std::string(buffer.data(), n)).parent_path();
        buffer.resize(buffer.size() * 2);
    }
#else
    throw std::runtime_error("Executable path is not supported on this platform");
#endif
}

std::filesystem::path platform::user_data_directory() {
#ifdef _WIN32
    if (const wchar_t *local = _wgetenv(L"LOCALAPPDATA"); local && *local)
        return std::filesystem::path(local);
#else
    if (const char *xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg && std::filesystem::path(xdg).is_absolute())
        return std::filesystem::path(xdg);
    if (const char *home = std::getenv("HOME"); home && *home)
        return std::filesystem::path(home) / ".local" / "share";
#endif
    throw std::runtime_error("Cannot find the user data directory");
}

void platform::execute(const std::string &command) {
#ifdef _WIN32
    ShellExecuteA(nullptr, nullptr, command.c_str(), nullptr, nullptr, SW_SHOWDEFAULT);
#endif
#ifdef __linux__
    system(command.c_str());
#endif
}

std::string platform::get_last_error_as_string() {
#ifdef _WIN32
    DWORD error_message_id = ::GetLastError();
    if (error_message_id == 0)
        return std::string();

    LPSTR message_buffer = nullptr;
    size_t size = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error_message_id, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), reinterpret_cast<LPSTR>(&message_buffer), 0, nullptr);
    std::string message = size && message_buffer ? std::string(message_buffer, size) : "Windows error " + std::to_string(error_message_id);

    LocalFree(message_buffer);
    return message;
#endif
#ifdef __linux__
    return "";
#endif
}
} // namespace dt