#include "Screenshot.hpp"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace pp::test {
namespace {

using Bytes = std::vector<Uint8>;

void check(bool ok, const char* what) {
    if (!ok)
        throw std::runtime_error(std::string(what) + ": " + SDL_GetError());
}

void appendBigEndian(Bytes& out, Uint32 v) {
    for (int shift = 24; shift >= 0; shift -= 8)
        out.push_back(static_cast<Uint8>(v >> shift));
}

void appendChunk(Bytes& png, const char* tag, const Bytes& data) {
    appendBigEndian(png, static_cast<Uint32>(data.size()));
    Bytes body(tag, tag + 4);
    body.insert(body.end(), data.begin(), data.end());
    png.insert(png.end(), body.begin(), body.end());
    appendBigEndian(png, SDL_crc32(0, body.data(), body.size()));
}

// A zlib stream of uncompressed ("stored") blocks: larger files, but no compression library.
Bytes zlibStore(const Bytes& raw) {
    Bytes out = {0x78, 0x01};
    for (std::size_t at = 0; at < raw.size();) {
        const std::size_t n = std::min<std::size_t>(raw.size() - at, 0xFFFF);
        out.push_back(at + n == raw.size() ? 1 : 0); // last block?
        for (const std::size_t v : {n, n ^ 0xFFFF}) {
            out.push_back(static_cast<Uint8>(v & 0xFF));
            out.push_back(static_cast<Uint8>(v >> 8));
        }
        out.insert(out.end(), raw.begin() + static_cast<std::ptrdiff_t>(at),
                   raw.begin() + static_cast<std::ptrdiff_t>(at + n));
        at += n;
    }
    Uint32 a = 1, b = 0; // Adler-32
    for (const Uint8 byte : raw) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    appendBigEndian(out, (b << 16) | a);
    return out;
}

void writePng(const std::filesystem::path& path, const SDL_Surface& rgba) {
    Bytes raw;
    for (int y = 0; y < rgba.h; ++y) {
        const Uint8* row = static_cast<const Uint8*>(rgba.pixels) + y * rgba.pitch;
        raw.push_back(0); // no filter
        for (int x = 0; x < rgba.w; ++x) {
            raw.insert(raw.end(), row + x * 4, row + x * 4 + 3);
            raw.push_back(255); // a screenshot is opaque
        }
    }
    Bytes header;
    appendBigEndian(header, static_cast<Uint32>(rgba.w));
    appendBigEndian(header, static_cast<Uint32>(rgba.h));
    header.insert(header.end(), {8, 6, 0, 0, 0}); // 8-bit RGBA

    Bytes png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    appendChunk(png, "IHDR", header);
    appendChunk(png, "IDAT", zlibStore(raw));
    appendChunk(png, "IEND", {});

    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    if (!file)
        throw std::runtime_error("cannot write " + path.string());
}

} // namespace

void saveScreenshot(SDL_Window* window, int w, int h, const std::function<void()>& draw,
                    const std::filesystem::path& path) {
    SDL_Renderer* renderer = SDL_GetRenderer(window);
    check(renderer != nullptr, "the window has no renderer");
    const std::unique_ptr<SDL_Texture, void (*)(SDL_Texture*)> target(
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h),
        &SDL_DestroyTexture);
    check(target != nullptr, "SDL_CreateTexture failed");
    check(SDL_SetRenderTarget(renderer, target.get()), "SDL_SetRenderTarget failed");
    draw();
    const std::unique_ptr<SDL_Surface, void (*)(SDL_Surface*)> read(
        SDL_RenderReadPixels(renderer, nullptr), &SDL_DestroySurface);
    check(SDL_SetRenderTarget(renderer, nullptr), "SDL_SetRenderTarget failed");
    check(read != nullptr, "SDL_RenderReadPixels failed");
    const std::unique_ptr<SDL_Surface, void (*)(SDL_Surface*)> rgba(
        SDL_ConvertSurface(read.get(), SDL_PIXELFORMAT_RGBA32), &SDL_DestroySurface);
    check(rgba != nullptr, "SDL_ConvertSurface failed");
    writePng(path, *rgba);
}

} // namespace pp::test
