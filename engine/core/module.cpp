#include "core/module.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
namespace dt {
module::module(const std::filesystem::path &path) {
#ifdef _WIN32
    handle = reinterpret_cast<void *>(LoadLibraryW(path.c_str()));
    if (!handle) load_error = "LoadLibrary failed: " + std::to_string(GetLastError());
#else
    handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) { const char *error = dlerror(); load_error = error ? error : "dlopen failed"; }
#endif
}
module::~module() {
    if (!handle) return;
#ifdef _WIN32
    FreeLibrary(reinterpret_cast<HMODULE>(handle));
#else
    dlclose(handle);
#endif
}
void *module::symbol(const char *name) const {
    if (!handle) return nullptr;
#ifdef _WIN32
    return reinterpret_cast<void *>(GetProcAddress(reinterpret_cast<HMODULE>(handle), name));
#else
    return dlsym(handle, name);
#endif
}
}
