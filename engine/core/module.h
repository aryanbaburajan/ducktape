#pragma once
#include <filesystem>
#include <string>

namespace dt {
class module {
  public:
    explicit module(const std::filesystem::path &path);
    ~module();
    module(const module &) = delete;
    module &operator=(const module &) = delete;
    bool valid() const { return handle != nullptr; }
    const std::string &error() const { return load_error; }
    void *symbol(const char *name) const;
    template <typename T> T get_symbol_address(const std::string &name) const {
        return reinterpret_cast<T>(symbol(name.c_str()));
    }
  private:
    void *handle = nullptr;
    std::string load_error;
};
}
