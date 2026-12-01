// XMVSF 87.459: F6 snapshots go to repo-root/screenshots for every screen.
#pragma once

#include "png_write.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace port::xmvsf_home {

class NativeCapture {
    bool requested_ = false;
    std::string folder_;
    std::string lastPath_; // F6 paired source-audit file base

    void Failed(const char *message) {
        requested_ = false;
        std::fprintf(stderr, "F6 visible capture FAILED: %s (%s)\n",
                     message, SDL_GetError());
    }

public:
    explicit NativeCapture(std::string folder) : folder_(std::move(folder)) {
        // Show the fixed destination immediately; no F6 or hidden player
        // folder is required just to establish where screenshots will be.
        std::error_code error;
        std::filesystem::path path = std::filesystem::absolute(
            std::filesystem::u8path(folder_), error);
        if (!error) {
            folder_ = path.generic_string();
            if (!folder_.empty() && folder_.back() != '/') folder_ += '/';
        }
        std::filesystem::create_directories(std::filesystem::u8path(folder_), error);
        if (error) std::fprintf(stderr, "F6 screenshots: folder error: %s (%s)\n",
                                folder_.c_str(), error.message().c_str());
        else std::fprintf(stderr, "F6 screenshots folder: %s\n", folder_.c_str());
        std::fflush(stderr);
    }
    void Request() {
        lastPath_.clear();
        requested_ = true;
        std::fprintf(stderr, "F6 capture requested -> %s\n", folder_.c_str());
        std::fflush(stderr);
    }
    bool Pending() const { return requested_; }
    const std::string &LastPath() const { return lastPath_; }
    void Consume() { requested_ = false; }

    // Write the supplied pixels verbatim (source or final SDL readback).
    bool SavePixels(const char *screen, const uint32_t *pixels,
                    int width, int height) {
        if (!requested_) return true;
        requested_ = false;
        if (!pixels || width < 1 || height < 1) {
            std::fprintf(stderr, "F6 visible capture: empty %s image\n", screen);
            return false;
        }
        if (!SDL_CreateDirectory(folder_.c_str()) &&
            !std::filesystem::is_directory(std::filesystem::u8path(folder_))) {
            std::fprintf(stderr, "F6 visible capture: cannot create %s\n",
                         folder_.c_str());
            return false;
        }
        char stamp[32] = {};
        const std::time_t now = std::time(nullptr);
        if (const std::tm *local = std::localtime(&now))
            std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H.%M.%S", local);
        const std::string base = std::string(GAME_ID) + " " + screen + " " + stamp;
        std::string name = base;
        for (int index = 2;
             std::filesystem::exists(std::filesystem::u8path(folder_ + name + ".png"));
             ++index) {
            name = base + " " + std::to_string(index);
        }
        const std::string path = folder_ + name + ".png";
        if (!WritePng(path.c_str(), pixels, uint32_t(width), uint32_t(height))) {
            std::fprintf(stderr, "F6 visible capture: could not write %s\n", path.c_str());
            return false;
        }
        lastPath_ = path;
        std::fprintf(stderr, "F6 VISIBLE SCREENSHOT SAVED: %s (%dx%d)\n",
                     path.c_str(), width, height);
        return true;
    }

    // Capture the already drawn window backbuffer BEFORE RenderPresent.
    // No second draw, no hidden native frame, no change to logical scaling.
    bool SaveVisible(SDL_Renderer *renderer, const char *screen) {
        if (!requested_) return false;
        if (!renderer || SDL_GetRenderTarget(renderer)) {
            Failed("visible SDL window backbuffer unavailable");
            return false;
        }
        SDL_Surface *raw = SDL_RenderReadPixels(renderer, nullptr);
        if (!raw) {
            Failed("visible frame readback failed");
            return false;
        }
        SDL_Surface *rgba = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_ABGR8888);
        SDL_DestroySurface(raw);
        if (!rgba || rgba->w < 1 || rgba->h < 1 || !rgba->pixels) {
            if (rgba) SDL_DestroySurface(rgba);
            Failed("visible frame pixel conversion failed");
            return false;
        }
        const int w=rgba->w,h=rgba->h;
        std::vector<uint32_t> pixels(size_t(w)*h);
        for(int y=0;y<h;++y)
            std::memcpy(pixels.data()+size_t(y)*w,
                        static_cast<const uint8_t*>(rgba->pixels)+size_t(y)*rgba->pitch,
                        size_t(w)*sizeof(uint32_t));
        SDL_DestroySurface(rgba);
        return SavePixels(screen,pixels.data(),w,h);
    }

};

} // namespace port::xmvsf_home
