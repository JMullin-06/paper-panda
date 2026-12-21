#include "TestSupport.hpp"

#include <atomic>
#include <fstream>
#include <iterator>
#include <system_error>

#ifdef _WIN32
#include <process.h>
#define PP_GETPID _getpid
#else
#include <unistd.h>
#define PP_GETPID getpid
#endif

namespace pp::test {

std::filesystem::path assetPath(std::string_view relative) {
    return std::filesystem::path(PP_ASSET_DIR) / std::string(relative);
}

std::filesystem::path dataPath(std::string_view relative) {
    return std::filesystem::path(PP_TEST_DATA_DIR) / std::string(relative);
}

TempDir::TempDir() {
    static std::atomic<unsigned> counter{0};
    const auto base = std::filesystem::temp_directory_path();
    dir_ = base / ("paperpanda_test_" + std::to_string(PP_GETPID()) + "_" + std::to_string(counter++));
    std::filesystem::create_directories(dir_);
}

TempDir::~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(dir_, ec); // best effort; never throws from a destructor
}

std::filesystem::path TempDir::write(std::string_view name, std::string_view content) const {
    const auto file = dir_ / std::string(name);
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    return file;
}

std::string readAll(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

} // namespace pp::test
