// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of cps2recomp.
//
// The window: SDL3 picture, sound and controls around Port::RunFrame().
#include "game_info.h"

#include "bindings.h"
#include "xmvsf_training_menu.h"
#include "xmvsf_frame_pane.h"
#include "xmvsf_replay.h"
#include "xmvsf_character_select_rewrite.h"
#include "xmvsf_selection_palette.h"
#include "xmvsf_home.h" // XMVSF_RECOMP_HOME_87_435
#include "xmvsf_menu_audio.h" // XMVSF_RECOMP_HOME_87_437
#include "xmvsf_versus_audio.h" // 87.482: FBNeo native VS timing and one-shot song
#include "xmvsf_combat_hud.h"
#include "mshvsf_fx_overlay.h"
#include "xmvsf_stun_bar.h" // 87.526: verified native resistance, original stun artwork
#include "../model/model.h"
#include "xmvsf_window.h"
#include "xmvsf_menu_textures.h" // XMVSF_RECOMP_MENU_TEXTURES_87_441
#include "xmvsf_stage_picker.h" // XMVSF_RECOMP_STAGES_87_455
#include "xmvsf_custom_stages.h"
#include "xmvsf_stage_audio.h"
#include "xmvsf_select_reveal.h" // XMVSF_RECOMP_SELECT_REVEAL_87_468
#include "xmvsf_native_capture.h" // XMVSF_NATIVE_CAPTURE_87_458
#include "xmvsf_m68k_capture.h" // XMVSF_NATIVE_M68K_F10_87_472
#include "xmvsf_options.h" // XMVSF_RECOMP_OPTIONS_87_442
#include "xmvsf_pad_owners.h" // XMVSF_RECOMP_PAD_OWNER_87_443
#include "../fight/session.h"
#include "port.h"
#include "png_write.h"
#include "present.h"
#include "sound_filter.h"
#include "touch.h"

#include "../runtime/game.h"
#include "../runtime/spare.h"
#include "../recomp-common/gamepads.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

// Read-only visual identity from the 87.500 chooser; never changes input,
// native audio or character assignment.
namespace cps2recomp {
uint16_t ChoosingVisualCharacterId(unsigned side);
uint16_t ChoosingVisualCommittedId(unsigned side, unsigned pick);
int ChoosingMatchPalette(unsigned side,unsigned pick,unsigned id);
void StartLocalVersusBoot(Machine& machine);
bool LocalVersusBooting();
void CancelLocalVersusBoot();
unsigned XmvsfHudClock(unsigned nativeBcd);
unsigned XmvsfTrainingPoints();
}

using namespace cps2recomp;

namespace port {

#ifdef __APPLE__
void HandFrontToLauncher(); // (front_macos.mm)
#endif

namespace {

    // What each player's keys and gamepad buttons do: the player's choices (bindings.h; the launcher's
    // Controllers page), or the usual layout. A game started from the collection's launcher has the table every
    // game there shares; one with a launcher of its own, its own table.
    const BoundTable &Table() {
        static const BoundTable &table = MakeBoundTable(GamePlayers(), GameButtons(), InCollection());
        return table;
    }
    Bindings g_bindings = recomp::DefaultBindings(Table().table);
    int Players() {
        return Table().table.players;
    }

    static_assert(kBoundActions[0].bit == kUp && kBoundActions[1].bit == kDown && kBoundActions[2].bit == kLeft &&
                  kBoundActions[3].bit == kRight && kBoundActions[4].bit == kPunch1 && kBoundActions[9].bit == kKick3 &&
                  kBoundActions[10].bit == kStart && kBoundActions[11].bit == kCoin &&
                  kBoundActions[12].bit == (kPunch1 | kPunch2 | kPunch3) && kBoundActions[13].bit == (kKick1 | kKick2 | kKick3));

    constexpr int kDead = 16000; // how far a stick or a trigger must go to count

    bool KeyBound(SDL_Scancode key) {
        for (int player = 0; player < Players(); player++) {
            for (int action = 0; action < Table().table.count; action++) {
                if (g_bindings.key[player][action] == key) {
                    return true;
                }
            }
        }
        return false;
    }
    bool ButtonBound(SDL_GamepadButton button) {
        return PadInputBound(g_bindings, Table(), {button, -1});
    }

    // The camera's zoom (zoom.h) is the left stick's click held and a shoulder pressed: left for player 1, right for
    // player 2, the right stick's click for both fighters at once; the d-pad (or the stick) moves the camera. While the
    // click is held (and is not the game's), the shoulders and the directions are not the game's. On the keyboard,
    // Left Shift held, Q, E and W, and the arrows.
    bool ZoomHeld(SDL_Gamepad *gp) {
        return Zoom::Possible() && gp && !ButtonBound(SDL_GAMEPAD_BUTTON_LEFT_STICK) && SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_LEFT_STICK);
    }
    bool Shoulder(int button) {
        return button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER || button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
    }
    bool DPad(int button) {
        return button == SDL_GAMEPAD_BUTTON_DPAD_UP || button == SDL_GAMEPAD_BUTTON_DPAD_DOWN || button == SDL_GAMEPAD_BUTTON_DPAD_LEFT ||
               button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
    }
    bool KeyZoomHeld(const bool *keys) {
        return Zoom::Possible() && keys[SDL_SCANCODE_LSHIFT] && !KeyBound(SDL_SCANCODE_LSHIFT);
    }
    bool KeyZoom(SDL_Scancode key) {
        return key == SDL_SCANCODE_Q || key == SDL_SCANCODE_E || key == SDL_SCANCODE_W || key == SDL_SCANCODE_UP || key == SDL_SCANCODE_DOWN ||
               key == SDL_SCANCODE_LEFT || key == SDL_SCANCODE_RIGHT;
    }

    uint16_t ReadKeyboard(const bool *keys, int player, uint16_t *combined = nullptr) {
        uint16_t pad = 0;
        const bool zoomHeld = KeyZoomHeld(keys);
        for (int action = 0; action < Table().table.count; action++) {
            const SDL_Scancode key = g_bindings.key[player][action];
            // SDL_GetKeyboardState still sees a consumed key-down. Never
            // let a reserved replay key leak through persisted bindings.
            if(!std::strcmp(GAME_ID,"xmvsf") && key==SDL_SCANCODE_F9)continue;
            if (zoomHeld && KeyZoom(key)) {
                continue;
            }
            if (key != SDL_SCANCODE_UNKNOWN && keys[key]) {
                const uint16_t bit = Table().bits[action];
                if (combined && (bit == (7u << 4) || bit == (7u << 7)))
                    *combined |= bit;
                else
                    pad |= bit;
            }
        }
        // (Return starts player 1's game too, unless it has been given something to do)
        if (player == 0 && keys[SDL_SCANCODE_RETURN] && !KeyBound(SDL_SCANCODE_RETURN)) {
            pad |= kStart;
        }
        return pad;
    }

    uint16_t ReadGamepad(SDL_Gamepad *gp, int player, uint16_t *combined = nullptr) {
        uint16_t pad = 0;
        const bool zoomHeld = ZoomHeld(gp);
        for (int action = 0; action < Table().table.count; action++) {
            const PadInput input = g_bindings.pad[player][action];
            if (zoomHeld && (Shoulder(input.button) || DPad(input.button))) {
                continue;
            }
            if ((input.button >= 0 && SDL_GetGamepadButton(gp, static_cast<SDL_GamepadButton>(input.button))) ||
                (input.axis >= 0 && SDL_GetGamepadAxis(gp, static_cast<SDL_GamepadAxis>(input.axis)) > kDead)) {
                const uint16_t bit = Table().bits[action];
                if (combined && (bit == (7u << 4) || bit == (7u << 7)))
                    *combined |= bit;
                else
                    pad |= bit;
            }
        }
        const int x = zoomHeld ? 0 : SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTX);
        const int y = zoomHeld ? 0 : SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTY);
        if (x < -kDead) pad |= kLeft;
        if (x > kDead) pad |= kRight;
        if (y < -kDead) pad |= kUp;
        if (y > kDead) pad |= kDown;
        return pad;
    }

    // A Multi game run's window: where the game before left it (each game is a program of its own, and its window
    // would open where the system puts a new one). The game ending for the next writes it down; the next game reads
    // it, if it was written moments ago (not a run before), and opens its window there, as tall.
    struct Placement {
        int x = 0, y = 0, height = 0;
        bool maximized = false;
    };
    std::filesystem::path PlacementFile() {
        std::error_code error;
        const std::filesystem::path folder = std::filesystem::temp_directory_path(error);
        return error ? std::filesystem::path() : folder / "cps2recomp-multi-window.txt";
    }
    void KeepPlacement(SDL_Window *window) {
        const std::filesystem::path file = PlacementFile();
        if (file.empty() || (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN)) {
            return;
        }
        Placement at;
        int width = 0;
        SDL_GetWindowPosition(window, &at.x, &at.y);
        SDL_GetWindowSize(window, &width, &at.height);
        at.maximized = SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED;
        std::ofstream(file) << at.x << ' ' << at.y << ' ' << at.height << ' ' << at.maximized << '\n';
    }
    bool TakePlacement(Placement &at) {
        const std::filesystem::path file = PlacementFile();
        std::error_code error;
        if (file.empty() || !std::filesystem::exists(file, error)) {
            return false;
        }
        const auto age = std::filesystem::file_time_type::clock::now() - std::filesystem::last_write_time(file, error);
        bool fresh = !error && age < std::chrono::minutes(1);
        {
            std::ifstream in(file);
            fresh = fresh && (in >> at.x >> at.y >> at.height >> at.maximized) && at.height > 0;
        }
        std::filesystem::remove(file, error);
        return fresh;
    }

} // namespace

int RunWindowed(Port &port) {
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "256");
    if (!port.opt.settingsPath.empty()) {
        g_bindings = LoadBindings(port.opt.settingsPath, Table());
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    // (Show pictures folder, the model viewer's: the folder as a file:// address, its bytes outside the plain ones as %XX)
    SetFolderOpener([](const std::string &folder) {
        std::string url = "file://";
#ifdef _WIN32
        url += '/';
#endif
        for (const unsigned char c : folder) {
            const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '-' ||
                               c == '_' || c == '.' || c == '~' || c == ':';
            if (plain) {
                url += static_cast<char>(c);
            } else if (c == '\\') {
                url += '/';
            } else {
                static const char kHex[] = "0123456789ABCDEF";
                url += '%';
                url += kHex[c >> 4];
                url += kHex[c & 15];
            }
        }
        SDL_OpenURL(url.c_str());
    });
    // (controllers SDL doesn't know, issue #213: gamecontrollerdb.txt beside the program, in the launcher's folder or in
    // the game's own; recomp-common/gamepads.h)
    {
        const char *base = SDL_GetBasePath();
        const std::string mine = port.PlayerFolder();
        recomp::AddGamepadMappings({base ? std::filesystem::u8path(base) : std::filesystem::path(), LauncherFolder(),
                                    mine.empty() ? std::filesystem::path() : std::filesystem::u8path(mine)});
    }
    // (the window: so many times the board's 224 lines, --scale's or the Display page's)
    const bool homeEnabled = !std::strcmp(GAME_ID, "xmvsf") && port.opt.frames == 0 && !port.net &&
                             MultiGame().empty() && std::getenv("XMVSF_RECOMP_HOME_OFF") == nullptr;
    // Native artwork only: retain chooser, routing, cancellation and F9.
    const bool nativeSelectDiagnostic=homeEnabled&&std::getenv("XMVSF_NATIVE_SELECT_DIAGNOSTIC")!=nullptr;
    if(nativeSelectDiagnostic)std::fprintf(stderr,"XMVSF NATIVE_SELECT_DIAGNOSTIC enabled (presentation only)\n");
    // Migrate the previous Training menu's generic display preference once.
    if(homeEnabled&&(FeatureSetting("frame_data")||FeatureSetting("frame_meter"))){
        SetFeature("xmvsf_training_frame_data",true);
        SetFeature("frame_data",false);SetFeature("frame_meter",false);
    }
    // Use the saved frame-pane preference before creating the window.
    constexpr float framePaneRatio=240.f/540.f;
    // Normal XMVSF II always owns the authored HUD. Never silently fall
    // back to shocking the ROM's old HUD when an asset fails validation.
    xmvsf_combat::Hud combatHud;
    if(homeEnabled && !combatHud.Configure(true)){
        std::fprintf(stderr,"XMVSF COMBAT_HUD FATAL: authored HUD initialization failed; native fallback forbidden.\n");
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"XMVSF II",
            "The authored combat HUD could not load. Check recomp-runtime.log for the asset dimensions and paths. The native HUD fallback is disabled.",nullptr);
        SDL_Quit();
        return 1;
    }
    const int scale = port.opt.scale > 0 ? port.opt.scale : WindowSize();
    // (the window's name: game.cfg's "title" where a game has one, else its name)
#ifdef GAME_TITLE
    const char *title = GAME_TITLE;
#else
    const char *title = GAME_NAME;
#endif
    // (the picture's shape: the board's 384 x 224 shown 4:3 unless the Display page says otherwise, and as
    // much wider as the widest picture the game's sources may ask for; 4:3 for a picture that fills it)
    const int columns = TheGame().widestPicture ? std::clamp(TheGame().widestPicture(), +Video::kWidth, +Video::kMaxWidth) : Video::kWidth;
    auto windowShape = [](int across) {
        // (a vertical game's picture turned upright: Turned)
        return Turned() ? PictureShape(Video::kHeight, across, DisplayShape(), 3.0f / 4.0f * Video::kWidth / across)
                        : PictureShape(across, Video::kHeight, DisplayShape(), 4.0f / 3.0f * across / Video::kWidth);
    };
    // (the window's height for so many times the board's lines: a third more for a picture stood upright, its rows the
    // board's columns)
    auto windowTall = [](int times) { return Turned() ? Video::kHeight * times * 4 / 3 : Video::kHeight * times; };
    // (in a Multi game run, a window where the game before's was: a full screen one is full screen as asked)
    Placement placed;
    const bool carried = !MultiGame().empty() && TakePlacement(placed) && !port.opt.fullscreen;
    const int windowHeight = carried ? placed.height : windowTall(scale);
    // The window, as an OpenGL window for a shader (shading.h: nothing else draws to it), `at` a place for it (`width`
    // 0: as wide as the picture's shape makes it)
    auto makeWindow = [&](bool opengl, const Placement *at, int width, int height, bool fullscreen) {
        const SDL_PropertiesID properties = SDL_CreateProperties();
        SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title);
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, width > 0 ? width : std::lround(height * windowShape(columns)));
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
        if (at) {
            SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_X_NUMBER, at->x);
            SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_Y_NUMBER, at->y);
        }
#ifdef __ANDROID__
        fullscreen = true; // (a phone's whole screen, its bars hidden)
#endif
        SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER,
                              SDL_WINDOW_RESIZABLE | (fullscreen ? SDL_WINDOW_FULLSCREEN : 0) | (at && at->maximized ? SDL_WINDOW_MAXIMIZED : 0) |
                                  (opengl ? SDL_WINDOW_OPENGL : 0) | (getenv("CPS2RECOMP_HIDDEN_WINDOW") ? SDL_WINDOW_HIDDEN : 0)); // (hidden: for tests)
        SDL_Window *made = SDL_CreateWindowWithProperties(properties);
        SDL_DestroyProperties(properties);
        // (in front: on macOS a program started by one that is not, as the launcher is behind a Multi game run's
        // last game, opens behind the other windows)
        if (made && !getenv("CPS2RECOMP_HIDDEN_WINDOW")) {
            SDL_RaiseWindow(made);
        }
        return made;
    };
    // The picture goes to the window through SDL's GPU API, or through SDL's renderer where there is no
    // device for that (and the dummy video driver of the tests has none) or when asked: --renderer sdl. With a
    // shader preset chosen (the Display page's Shader, or --shader) it goes through the preset with OpenGL instead,
    // where librashader is beside the game and makes the preset; else as without one.
    Presenter presenter;
    std::string presentError;
    // XMVSF_RECOMP_CLASSIC_87_440: SDL3's accelerated 2D renderer,
    // not the recomp's custom GPU shader/linear sampler.
    const bool xmvsfClassic = !std::strcmp(GAME_ID, "xmvsf") &&
                              port.opt.frames == 0 && !port.net && MultiGame().empty() &&
                              (nativeSelectDiagnostic||std::getenv("XMVSF_RECOMP_CLASSIC_OFF") == nullptr);
    const bool wantGpu = !xmvsfClassic && port.opt.renderer != "sdl" &&
                         strcmp(SDL_GetCurrentVideoDriver(), "dummy") != 0;
    const bool canShade = !xmvsfClassic &&
                          strcmp(SDL_GetCurrentVideoDriver(), "dummy") != 0;
    std::string preset = canShade ? port.ShaderPreset() : "";
    int shaderValue = FeatureValue("display_shader");
    std::string shaderError;
    if (!preset.empty() && !Shading::Available(shaderError)) {
        fprintf(stderr, "shader: %s; the picture is drawn without it\n", shaderError.c_str());
        preset.clear();
    }
    const bool initialPane=homeEnabled&&!Turned()&&FeatureSetting("xmvsf_training_frame_data");
    const int initialWidth=initialPane?int(std::ceil(windowHeight*(windowShape(columns)+framePaneRatio)))+1:0;
    SDL_Window *window = makeWindow(!preset.empty(), carried ? &placed : nullptr, initialWidth, windowHeight, port.opt.fullscreen);
    // (opened as the preset says, or as without one when that fails)
    presenter.SetClassicPixels(xmvsfClassic);
    auto openPresenter = [&]() {
        if (!preset.empty()) {
            if (presenter.OpenShaded(window, preset, shaderError)) {
                return true;
            }
            fprintf(stderr, "shader %s: %s; the picture is drawn without it\n", preset.c_str(), shaderError.c_str());
            preset.clear();
            // (an OpenGL window is drawn to by nothing else: one that is not, where this one is)
            Placement at;
            int width = 0;
            SDL_GetWindowPosition(window, &at.x, &at.y);
            SDL_GetWindowSize(window, &width, &at.height);
            at.maximized = SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED;
            const bool fullscreen = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
            SDL_DestroyWindow(window);
            window = makeWindow(false, &at, width, at.height, fullscreen);
            if (!window) {
                presentError = SDL_GetError();
                return false;
            }
        }
        return presenter.Open(window, wantGpu, presentError);
    };
    // SDL2 boot always used PRESENTVSYNC when accelerated.
    presenter.SetVsync(xmvsfClassic ? true : FeatureOn("display_vsync")); // (kept when it is opened again)
    if (!window || !openPresenter()) {
        fprintf(stderr, "SDL window: %s\n", window ? presentError.c_str() : SDL_GetError());
        return 1;
    }
    if (wantGpu && !presenter.UsesGpu() && !presenter.Shaded()) {
        fprintf(stderr, "no GPU device (%s): the picture goes through SDL's renderer\n", presentError.c_str());
    }
    auto sayPresenter = [&]() {
        if (presenter.Shaded() && getenv("CPS2RECOMP_SHADER_SHOT")) {
            presenter.Shader()->keepLast = true;
        }
        if (port.opt.stats) {
            fprintf(stderr, "picture: %s\n", presenter.Shaded()  ? ("OpenGL, shader " + preset).c_str()
                                             : presenter.UsesGpu() ? SDL_GetGPUDeviceDriver(presenter.Device())
                                                                   : SDL_GetRendererName(presenter.Renderer()));
        }
    };
    sayPresenter();
    if (xmvsfClassic) {
        std::fprintf(stderr,
            "XMVSF 87.440 CLASSIC_RENDER SDL3_2D nearest=true menu=960x540/letterbox vsync=true backend=%s\n",
            presenter.Renderer() ? SDL_GetRendererName(presenter.Renderer()) : "missing");
    }
    // The Display page's Shader changed in the menu: another preset in the same window, or the window made again
    // for or without OpenGL, where it is and as large
    auto followShader = [&]() {
        const int value = FeatureValue("display_shader");
        if (value == shaderValue || !port.opt.shader.empty() || !canShade) {
            return;
        }
        shaderValue = value;
        std::string next = port.ShaderPreset();
        if (!next.empty() && !Shading::Available(shaderError)) {
            fprintf(stderr, "shader: %s; the picture is drawn without it\n", shaderError.c_str());
            next.clear();
        }
        if (next == preset) {
            return;
        }
        if (!next.empty() && presenter.Shaded()) {
            if (presenter.SetPreset(next, shaderError)) {
                preset = next;
                sayPresenter();
            } else {
                fprintf(stderr, "shader %s: %s; the one before is kept\n", next.c_str(), shaderError.c_str());
            }
            return;
        }
        Placement at;
        int width = 0;
        SDL_GetWindowPosition(window, &at.x, &at.y);
        SDL_GetWindowSize(window, &width, &at.height);
        at.maximized = SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED;
        const bool fullscreen = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
        port.gpuPicture.Close(); // (its resources are the presenter's device's)
        for (auto &g : port.guestPictures) {
            g.picture->Close();
        }
        presenter.Close();
        SDL_DestroyWindow(window);
        preset = next;
        window = makeWindow(!preset.empty(), &at, width, at.height, fullscreen);
        if (!window || !openPresenter()) {
            fprintf(stderr, "SDL window: %s\n", window ? presentError.c_str() : SDL_GetError());
            port.quit = true;
            return;
        }
        sayPresenter();
    };

    // Sound: how much is kept waiting to be played (seconds), and how much is too much. The device is asked
    // for small buffers, so that little waits there either. (CPS2RECOMP_AUDIO_LOG: what is waiting, printed
    // once a second, and nothing heard.)
    constexpr double kAudioWaiting = 0.028, kAudioMost = 0.11;
    const bool audioLog = getenv("CPS2RECOMP_AUDIO_LOG") != nullptr;
    double audioLeast = 1;
    int audioDropped = 0;
    // (--mute starts with no sound; the menu's Sound row switches it on, so the device is opened all the same)
    SDL_AudioStream *audio = nullptr;
    SoundFilter soundFilter; // (the menu's Sound filter: sound_filter.h)
    port.menu.muted = port.opt.mute;
    bool silent = false;
    {
        const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, QSound::kSampleRate};
        audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (audio) {
            SDL_ResumeAudioStreamDevice(audio);
            if (audioLog) {
                SDL_AudioSpec device{};
                int frames = 0;
                SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(audio), &device, &frames);
                fprintf(stderr, "audio: device %d Hz, %d channels, %d frames a buffer (%s)\n", device.freq, device.channels, frames, SDL_GetCurrentAudioDriver());
            }
        } else {
            fprintf(stderr, "Audio: %s\n", SDL_GetError());
        }
    }
    // The custom soundtrack (soundtrack.h): a stream of its own, at its files' rate, opened when it first plays
    SDL_AudioStream *music = nullptr;
    SDL_AudioSpec musicSpec{SDL_AUDIO_F32, 2, 0};
    std::vector<float> musicMade;
    bool musicSilent = false;

    // XMVSF_RECOMP_HOME_87_435: our native front end is off for headless/automation runs.
    if(homeEnabled){
        const bool ok=xmvsf_select_palette::Current().Load(port.opt.settingsPath);
        std::fprintf(stderr,"XMVSF SELECT_PALETTES %s\n",ok?"READY":"catalog missing or invalid; run Palette Studio Save All");
    }
    if(homeEnabled)combatHud.LoadPortraits(port.roms.graphics,port.roms.program);
    mshvsf_fx::Layer hitFx;
    if(homeEnabled&&xmvsfClassic&&(!std::getenv("XMVSF_MSHVSF_FX")||std::strcmp(std::getenv("XMVSF_MSHVSF_FX"),"0")!=0)){
        std::fprintf(stderr,"MSHVSF FX SDL3 overlay %s\n",hitFx.Load(presenter.Renderer())?"READY":"unavailable; native effects retained");
    }
    xmvsf_home::Menu home(homeEnabled);
    xmvsf_home::TrainingMenu trainingMenu;
    bool trainingCoinHeld=false;
    unsigned previousTrainingButtons=0;
    auto trainingLive=[&](){return homeEnabled&&port.machine&&session::InSession()&&
        port.machine->ram.size()>=0x10000u&&port.machine->ram[0x5000]==8u;};
    const bool stunEnabled = homeEnabled &&
        !(std::getenv("XM8733_DIZZY_BAR") && std::strcmp(std::getenv("XM8733_DIZZY_BAR"),"0")==0);
    const auto stunArt = stunEnabled ? xmvsf_home::LoadPng("stunbar_base.png") : xmvsf_home::Image{};
    const XM8733::BarArt stunBase{reinterpret_cast<const unsigned char*>(stunArt.pixels.data()),
        stunArt.width,stunArt.height,stunArt.width*4};
    // Local Versus has independent selector ownership after hidden native boot.
    bool localVersus=false;
    uint16_t versusSelectLatch[2]={0,0};
    bool versusSelectReady[2]={false,false};

    xmvsf_stun::Meter stunBar;
    stunBar.Configure(port.roms.program,stunBase,stunEnabled,
                      std::getenv("XMVSF_STUN_TRACE")!=nullptr);
    const auto stunShockStep = [&]() -> unsigned {
        const auto &video=port.machine->video;
        return video.hudShock ? xmvsf_vs::HudStep(
            static_cast<unsigned>(xmvsf_vs::HudObjectPhase(video.hudShockPhase,video.hudShockGameStep)),
            video.hudShockFrame) : XM87392::RevealFrames;
    };
    xmvsf_home::MenuAudio homeAudio(homeEnabled);
    xmvsf_home::VersusAudio versusAudio;
    std::uint64_t versusSeen = 0;
    bool versusAwaitFreshCombat=false;
    // The request filter is XMVSF-only and music-only: native SFX remain.
    port.machine->soundtrack.suppressXmvsfVsMusic = homeEnabled;
    port.machine->video.hudShock = combatHud.Ready(); // timing/first-source clock only
    port.machine->video.customCombatHud = combatHud.Ready();
    port.machine->video.customHyperHud = combatHud.HasHyperArt();
    xmvsf_home::TexturedMenu homeTextures(home);
    xmvsf_home::StagePicker stagePicker; // XMVSF_RECOMP_STAGES_87_455
    xmvsf_home::CustomStage customStage;
    xmvsf_home::StageAudio stageAudio;
    bool selectTailPending=false;
    uint64_t selectTailStart=~uint64_t(0);
    xmvsf_home::SelectReveal selectReveal;
    bool characterSelectWasActive = false;
    bool selectionGridVisited=false;
    uint64_t selectionAnnouncementFrame=~uint64_t(0);
    std::array<uint64_t,2> fighterRevealSince{{~uint64_t(0),~uint64_t(0)}};
    xmvsf_select::SelectionPresentation selectionPresentation;
    unsigned selectTraceState[7]={~0u,~0u,~0u,~0u,~0u,~0u,~0u};
    std::array<unsigned,10> nativeSelectState{};
    nativeSelectState.fill(~0u);
    const auto selectTrace=[](){return xmvsf_replay::Current().Active()||std::getenv("XMVSF_SELECT_TRACE")!=nullptr;};
    std::uint64_t characterSelectEnteredFrame = 0;
    bool trainingSelectSongOverride = false;
    const auto ensureSelectMusic = [&]() {
        // Use the existing song-02 Ogg through the established custom
        // soundtrack player in Training, Arcade and Versus alike.
        if (!trainingSelectSongOverride && !FeatureValue("custom_soundtrack") &&
            port.opt.soundtrack.empty() &&
            std::filesystem::is_regular_file("../audio/music/characterselect.ogg")) {
            port.opt.soundtrack = "../audio/music";
            SetFeatureForNow("custom_soundtrack", 1);
            trainingSelectSongOverride = true;
        }
    };
    bool trainingWaitingFight = false; // 87.469: stage image holds until the voice finishes
    // F10 feedback is visual and independent of the diagnostic's file I/O.
    bool f10PreviousActive = false;
    if(homeEnabled)std::fprintf(stderr,"XMVSF F9_REPLAY_ONLY_V4 READY (F9 record; Shift+F5 load; HUD Ink viewer retired)\n");
    std::string f10Notice;
    uint64_t f10NoticeUntil = 0;
    std::string f10LastTitle = title;
    const bool autoSelectReplay=std::getenv("XMVSF_REPLAY_AUTO_SELECT")!=nullptr;
    bool autoSelectStarted=false;
    unsigned autoCombatFrames=0;
    int stageBeforeTraining = -1; // restore the former stage when Arcade/Versus starts
    xmvsf_home::stage_nav::Edges stageDirectionEdges; // 87.487 stage-only inputs
    xmvsf_home::stage_nav::Edges stagePageEdges; // LB/RB, Q/E conflict recovery
    // Always write F6 PNGs to the repo's screenshots folder, never to
    // the EEPROM/player directory. RECOMP_RUN.bat supplies its absolute path.
    const char *f6Folder = std::getenv("XMVSF_SCREENSHOT_DIR");
    xmvsf_home::NativeCapture nativeCapture(
        f6Folder && *f6Folder ? f6Folder : "../screenshots/");
    const char* f6Screen="gameplay";
    bool f6Audit=false;
    const auto captureVisible=[&](SDL_Renderer* renderer){
        if(!nativeCapture.Pending())return;
        if(!nativeCapture.SaveVisible(renderer,f6Screen))return;
        // Native graphics inventory remains separate, paired with this
        // displayed frame. It is not the screenshot's pixel source.
        if(f6Audit&&homeEnabled&&port.machine&&!nativeCapture.LastPath().empty()){
            auto sources=std::filesystem::u8path(nativeCapture.LastPath());
            sources.replace_extension(".graphics.tsv");
            if(!port.machine->video.ExportGraphicsSources(sources.string().c_str(),
                    static_cast<uint64_t>(port.machine->frame)))
                std::fprintf(stderr,"F6 graphics sources unavailable; visible PNG remains saved\n");
        }
    };
    const auto finishF6=[&](){
        if(nativeCapture.Pending()){
            nativeCapture.Consume();
            std::fprintf(stderr,"F6 visible readback unavailable on this presentation backend; no hidden native PNG written\n");
        }
    };
    // Separate persistent key-edge evidence, even when GUI stdout/stderr
    // is unavailable. No render/CPU state changes on this path.
    const auto replayKeyEvidence=[&](const char* event){
        const auto dir=std::filesystem::path(f6Folder&&*f6Folder?f6Folder:"../screenshots/")/"replay";
        std::error_code ec;std::filesystem::create_directories(dir,ec);
        if(ec)return;
        if(FILE* out=std::fopen((dir/"key-route.log").string().c_str(),"a")){
            const auto& r=port.machine->ram;
            std::fprintf(out,"%s frame=%llu step=%02X%02X phase=%02X/%02X count=%u/%u record=%u\n",event,
                static_cast<unsigned long long>(port.machine->frame),r[0x5104],r[0x5105],r[0x5180],r[0x51a0],r[0x5183],r[0x51a3],
                unsigned(xmvsf_replay::Current().Active()));
            std::fclose(out);
        }
    };
    xmvsf_home::OptionsPanel options; // XMVSF_RECOMP_OPTIONS_87_442
    xmvsf_home::PadOwners owners; // XMVSF_RECOMP_PAD_OWNER_87_443
    owners.Init(port.opt.settingsPath);
    owners.LoadSavedProfiles(g_bindings, Table());
    bool homeReturnFromOptions = false;
    std::vector<uint32_t> homePicture;
    std::vector<SDL_Gamepad *> gamepads;
    // The in-game menu: opened and closed by Esc, F1, a gamepad stick's click or its Start and Select
    // together (the game is left from its "Quit game"). While it is open the game stands still and the
    // controls work the menu; buttons held as it closes do not reach the game until let go.
    std::vector<uint32_t> menuBase, menuPicture, shown;
    uint32_t menuWidth = 0, menuHeight = 0;
    bool menuDirty = false;
    uint16_t previousPad = 0;
    // Menu navigation can use the union of buttons, but each player must
    // release only their OWN held buttons. Never mask another player's panel.
    uint16_t previousPlayerPad[Machine::kMaxPlayers]={};
    uint16_t heldAtClose[Machine::kMaxPlayers]={};
    // A 3K binding that is held at menu exit must not latch LK/MK/HK.
    // Latch each macro source separately and expand it ONLY at output.
    uint16_t previousCombinedPad[Machine::kMaxPlayers]={};
    uint16_t heldCombinedAtClose[Machine::kMaxPlayers]={};
    auto latchMenuInput=[&](){
        for(int p=0;p<Machine::kMaxPlayers;++p){
            heldAtClose[p]=previousPlayerPad[p];
            heldCombinedAtClose[p]=previousCombinedPad[p];
        }
    };
    // XMVSF_RECOMP_PAD_OWNER_87_443: one deliberate key/button press
    // per menu action. Releasing all bits rearms the corresponding input.
    unsigned previousMenuButtons = 0;
    int triggerHeld = 0;
    bool bothHeld = false; // a gamepad's Start and Select (Back) together: the menu
    // (with a zoom to work, the left stick's click opens the menu when it is let go, unless a shoulder was pressed
    // while it was held: then it was the zoom's)
    bool stickWaiting = false;
    auto toggleMenu = [&]() {
        if(trainingMenu.Active()){trainingMenu.Close();latchMenuInput();return;}
        if(trainingLive()&&!home.Visible()&&!port.menu.IsOpen()){
            trainingMenu.Open();latchMenuInput();return;
        }
        CancelLocalVersusBoot();
        trainingWaitingFight = false; // explicit menu navigation cancels a pending reveal hold
        if (selectReveal.Active()) {
            selectReveal.Cancel();
            presenter.SetOverlay(nullptr, 0, 0);
        }
        if (port.net) {
            // (online: no menu, the game goes on for both players; Esc gives up a wait, and in a match asks whether to
            // leave it: Port::leaving)
            if (port.connecting && !port.net->Arcade()) {
                port.LeaveOnline();
            } else {
                port.leaving = !port.leaving;
            }
            return;
        }
        if (stagePicker.Active()) {
            stagePicker.Close(); // shortcut/back returns to HOME, never hides the game
            return;
        }
        if (options.Active()) {
            options.Close();
            home.Open();
        } else if (port.menu.IsOpen()) {
            port.menu.Close();
        } else if (home.Enabled()) {
            home.Toggle(); // XMVSF_RECOMP_HOME_87_435: Esc / gamepad returns to the XMVSF menu.
        } else {
            port.MenuPicture(menuBase, menuWidth, menuHeight);
            port.menu.Open(true);
            menuDirty = true;
        }
    };
    // Online, the chat (Port::typing): T on the keyboard, the right stick's click or the touch screen's Chat button
    // opens a line to type, and the system's text input with it (on a Steam Deck or a phone, its own on-screen
    // keyboard); Enter sends it, Esc (or the click again) puts it away. Meanwhile the keyboard is the chat's, and after
    // it, not the game's until every key is let go (the Enter that sent it is not the game's Start).
    uint64_t openedByT = 0; // (when T opened it: its own letter, if the system sends it as text too, is not the line's)
    bool keysAfterChat = false;
    auto chatOpen = [&](bool open) {
        if (open == port.typing || (open && (!port.net || port.connecting || port.leaving))) {
            return;
        }
        port.typing = open;
        port.typed.clear();
        if (open) {
            int w = 0, h = 0;
            SDL_GetWindowSize(window, &w, &h);
            const SDL_Rect area{0, h * 3 / 4, w / 2, h / 12};
            SDL_SetTextInputArea(window, &area, 0);
            SDL_StartTextInput(window);
        } else {
            SDL_StopTextInput(window);
            keysAfterChat = true;
        }
    };
    auto quickState = [&](bool save) {
        if (port.net) {
            return; // (online: no save states)
        }
        std::string error;
        const std::string path = port.StatePath(port.menu.Slot());
        if (!(save ? port.SaveState(path, error) : port.LoadState(path, error))) {
            fprintf(stderr, "state %d: %s\n", port.menu.Slot(), error.c_str());
        }
    };
    // A Multi game run (the launcher's Multi game page): N or a gamepad's left shoulder for the next game, F or
    // the left trigger held to fast-forward (each when the player has not given it to the game)
    const bool multi = !MultiGame().empty();
    // (a touch screen's controls: touch.h)
    TouchControls touch;
    std::vector<uint32_t> touchPicture;
    // (the menu's Zoom row, as last seen: a change there is the camera's, and a zoom's press is the row's)
    int zoomRow = port.zoom.Choice();
    const double kFrameNs = 1e9 / Machine::kFramesPerSecond;
    uint64_t nextFrame = SDL_GetTicksNS();
    const bool profileStage = std::getenv("XMVSF_STAGE_PROFILE")!=nullptr;
    unsigned priorDizzyMask=0;
    uint64_t lastStageSlow=0;
    double stageTickMax=0,stagePresentMax=0;
    unsigned stageProfileFrames=0;
    bool running = true;
    while (running && !port.quit && (port.opt.frames == 0 || port.frame < port.opt.frames)) {
        SDL_Event ev;
        if (port.typing && (!port.net || port.connecting)) {
            chatOpen(false); // (the match over, or waited for again)
        }
        while (SDL_PollEvent(&ev)) {
            // F6 captures the next rendered frame, regardless of home,
            // Options, in-game menu, gameplay, chat, or button assignment.
            if (ev.type == SDL_EVENT_KEY_DOWN &&
                ev.key.scancode == SDL_SCANCODE_F6) {
                if (!ev.key.repeat) {
                    if(selectTrace()&&port.machine)std::fprintf(stderr,"XMVSF SELECT_TRACE F6_MARK frame=%llu\n",static_cast<unsigned long long>(port.machine->frame));
                    nativeCapture.Request();
                }
                continue;
            }
            // 87.472: F10 toggles a native M68K/OAM capture. This is independent
            // of SDL presentation, so fast-forward/hidden selection is included.
            if (ev.type == SDL_EVENT_KEY_DOWN &&
                ev.key.scancode == SDL_SCANCODE_F9 && homeEnabled) {
                if (!ev.key.repeat && homeEnabled && port.machine) {
                    auto &f10 = xmvsf_f10::Capture::Get();
                    auto& replay=xmvsf_replay::Current();
                    replayKeyEvidence("F9 BEFORE");
                    const bool wasRecording=replay.Active();
                    const std::string root=f6Folder&&*f6Folder?f6Folder:"../screenshots/";
                    if(wasRecording){replay.Stop("F9 stop");f10.Stop("F9 stop");}
                    else if(replay.Start(root,nativeSelectDiagnostic))f10.Start(*port.machine,root,nativeSelectDiagnostic);
                    std::fprintf(stderr,"XMVSF F9 KEY frame=%llu mod=%04X recording=%u\n",static_cast<unsigned long long>(port.machine->frame),unsigned(ev.key.mod),unsigned(replay.Active()));
                    f10PreviousActive=replay.Active();
                    if (wasRecording) {
                        f10Notice = "F9 SAVED";
                        f10NoticeUntil = SDL_GetTicks() + 3500;
                    } else if (!replay.Active()) {
                        f10Notice = "F9 FAILED";
                        f10NoticeUntil = SDL_GetTicks() + 3500;
                    } else {
                        f10Notice.clear();
                    }
                    const std::string immediate=replay.Active()?"F9 REC  0 FRAMES":f10Notice;
                    presenter.SetF10Status(replay.Active(),immediate);
                    f10LastTitle=std::string(title)+" ["+immediate+"]";
                    SDL_SetWindowTitle(window,f10LastTitle.c_str());
                    replayKeyEvidence("F9 AFTER");
                }
                continue;
            }
            if (touch.Event(ev)) {
                continue;
            }
            if (port.typing && ev.type == SDL_EVENT_TEXT_INPUT) {
                if (openedByT && SDL_GetTicks() - openedByT < 250 && (!strcmp(ev.text.text, "t") || !strcmp(ev.text.text, "T"))) {
                    openedByT = 0;
                    continue;
                }
                openedByT = 0;
                for (const char *c = ev.text.text; *c; c++) {
                    if (*c >= 32 && *c < 127 && port.typed.size() < Netplay::kChatMost) {
                        port.typed += *c;
                    }
                }
                continue;
            }
            if (port.typing && ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.scancode == SDL_SCANCODE_RETURN || ev.key.scancode == SDL_SCANCODE_KP_ENTER) {
                    port.Say();
                    chatOpen(false);
                } else if (ev.key.scancode == SDL_SCANCODE_ESCAPE || ev.key.scancode == SDL_SCANCODE_AC_BACK) {
                    chatOpen(false);
                } else if (ev.key.scancode == SDL_SCANCODE_BACKSPACE && !port.typed.empty()) {
                    port.typed.pop_back();
                }
                continue; // (every other key the line's, as text)
            }
            // XMVSF_RECOMP_PAD_OWNER_87_443: hotplug raw HID sticks;
            // event capture uses assigned SDL instance ID, not vector index.
            owners.Event(ev);
            // XMVSF_RECOMP_OPTIONS_87_442: capture key / pad remaps
            // before game shortcuts. Captured inputs never reach the game.
            if (options.Active() && options.HandleEvent(
                    ev, g_bindings, Table(), port.opt.settingsPath, owners)) {
                if (!options.Active()) home.Open();
                continue;
            }
            // Honda editing is explicit and never changes the guest camera.
            if(ev.type==SDL_EVENT_KEY_DOWN&&!home.Visible()&&!options.Active()&&
               !trainingMenu.Active()&&!stagePicker.Active()&&!port.menu.IsOpen()&&
               customStage.HondaKeyEvent(ev.key.scancode,ev.key.repeat))continue;
            switch (ev.type) {
            case SDL_EVENT_QUIT: running = false; break;
            case SDL_EVENT_KEY_DOWN:
                if(trainingMenu.Active()){
                    if(!ev.key.repeat&&(ev.key.scancode==SDL_SCANCODE_ESCAPE||ev.key.scancode==SDL_SCANCODE_F1||ev.key.scancode==SDL_SCANCODE_AC_BACK)){
                        trainingMenu.Close();latchMenuInput();
                    }
                    break;
                }
                if (stagePicker.Active()) {
                    // Navigation is handled by the edge-filtered menu poll below.
                    // In particular, Backspace must NOT reach port.Key('k') / restart.
                    if (!ev.key.repeat &&
                        (ev.key.scancode == SDL_SCANCODE_ESCAPE ||
                         ev.key.scancode == SDL_SCANCODE_AC_BACK ||
                         ev.key.scancode == SDL_SCANCODE_F1)) {
                        stagePicker.Close(); // Escape/F1 return to HOME
                    }
                    break; // no gameplay/debug key side effects while picking
                }
                if (home.Enabled() && !ev.key.repeat &&
                    xmvsf_home::WindowShortcut(window, ev.key.scancode, ev.key.mod)) {
                    break; // native window shortcut, not an arcade input
                }
                if (!port.menu.IsOpen() && !ev.key.repeat &&
                    (ev.key.scancode == SDL_SCANCODE_Q || ev.key.scancode == SDL_SCANCODE_E || ev.key.scancode == SDL_SCANCODE_W) &&
                    KeyZoomHeld(SDL_GetKeyboardState(nullptr))) {
                    if (ev.key.scancode == SDL_SCANCODE_W) {
                        port.zoom.Both();
                    } else {
                        port.zoom.Press(ev.key.scancode == SDL_SCANCODE_E ? 1 : 0);
                    }
                } else if (home.Enabled() && ev.key.scancode == SDL_SCANCODE_F1 &&
                           home.Visible() && !ev.key.repeat) {
                    // 87.442 F1 = our Options; Shift+F1 retains the separate
                    // upstream diagnostics as an explicit engineering escape.
                    home.Hide();
                    if (presenter.Renderer() && !(ev.key.mod & SDL_KMOD_SHIFT)) {
                        options.Open();
                    } else {
                        homeReturnFromOptions = true;
                        port.MenuPicture(menuBase, menuWidth, menuHeight);
                        port.menu.Open(true);
                        menuDirty = true;
                    }
                } else if (ev.key.scancode == SDL_SCANCODE_ESCAPE || ev.key.scancode == SDL_SCANCODE_F1 || ev.key.scancode == SDL_SCANCODE_AC_BACK ||
                           (ev.key.scancode == SDL_SCANCODE_TAB && !KeyBound(SDL_SCANCODE_TAB))) {
                    // (AC_BACK: a phone's Back)
                    toggleMenu();
                } else if (KeyBound(ev.key.scancode)) {
                    // (a key the player has given to the game does only that)
                } else if (port.net && ev.key.scancode == SDL_SCANCODE_T && !ev.key.repeat) {
                    chatOpen(true);
                    openedByT = port.typing ? SDL_GetTicks() : 0;
                } else if (multi && !port.menu.IsOpen() && ev.key.scancode == SDL_SCANCODE_N && !ev.key.repeat) {
                    port.Key('n');
                } else if (ev.key.scancode == SDL_SCANCODE_F5 || ev.key.scancode == SDL_SCANCODE_F9) {
                    // XMVSF F9 is exclusively recording. Shift+F5 loads.
                    // Non-XMVSF games retain their original F5/F9 binding.
                    if (!port.menu.IsOpen() && (!homeEnabled || ev.key.scancode==SDL_SCANCODE_F5)) {
                        quickState(ev.key.scancode == SDL_SCANCODE_F5 &&
                            (!homeEnabled || !(ev.key.mod & SDL_KMOD_SHIFT)));
                    }
                } else if (ev.key.scancode == SDL_SCANCODE_F7) {
                    // F6 is reserved for visible screenshots. Shift+F7 keeps
                    // the previous save-state slot shortcut available.
                    port.menu.SetSlot(port.menu.Slot() + ((ev.key.mod & SDL_KMOD_SHIFT) ? -1 : 1));
                } else if (!port.menu.IsOpen() && ev.key.scancode == SDL_SCANCODE_P && !ev.key.repeat) {
                    port.Key('p'); // stops the game, and starts it again
                } else if (!port.menu.IsOpen() && ev.key.scancode == SDL_SCANCODE_O) {
                    port.Key('o'); // on by one frame (held: frame after frame)
                } else if (ev.key.scancode == SDL_SCANCODE_MINUS || ev.key.scancode == SDL_SCANCODE_EQUALS) {
                    port.Key(ev.key.scancode == SDL_SCANCODE_MINUS ? '-' : '='); // slower, faster
                } else if (!port.menu.IsOpen() && ev.key.scancode == SDL_SCANCODE_BACKSPACE && !ev.key.repeat) {
                    port.Key('k', kKeyRestart);
                } else if (!port.menu.IsOpen() && ev.key.scancode == SDL_SCANCODE_BACKSLASH && !ev.key.repeat) {
                    port.Key('k', kKeyExtra);
                } else if (ev.key.scancode == SDL_SCANCODE_F12 && !ev.key.repeat && (ev.key.mod & SDL_KMOD_SHIFT)) {
                    port.SaveScene(); // (the scene export: scene.h)
                } else if (ev.key.scancode == SDL_SCANCODE_F12 && !ev.key.repeat && (ev.key.mod & SDL_KMOD_CTRL)) {
                    port.SceneClip();
                } else if (ev.key.scancode == SDL_SCANCODE_F12 && !ev.key.repeat) {
                    port.Screenshot();
                } else if (ev.key.scancode == SDL_SCANCODE_F2) {
                    port.test = !port.test; // the operator's test switch
                } else if (ev.key.scancode == SDL_SCANCODE_F11 ||
                           (ev.key.scancode == SDL_SCANCODE_RETURN && (ev.key.mod & SDL_KMOD_ALT))) {
                    SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
                }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                if(trainingMenu.Active())break;
                if (stagePicker.Active() && Shoulder(ev.gbutton.button)) {
                    break; // selector LB/RB; must not trigger in-game restart or zoom
                }
                if (!port.menu.IsOpen() && Shoulder(ev.gbutton.button) && ZoomHeld(SDL_GetGamepadFromID(ev.gbutton.which))) {
                    port.zoom.Press(ev.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER ? 1 : 0);
                    stickWaiting = false;
                } else if (!port.menu.IsOpen() && ev.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK &&
                           !ButtonBound(SDL_GAMEPAD_BUTTON_RIGHT_STICK) && ZoomHeld(SDL_GetGamepadFromID(ev.gbutton.which))) {
                    port.zoom.Both(); // (not the right stick's own pause)
                    stickWaiting = false;
                } else if (ButtonBound(static_cast<SDL_GamepadButton>(ev.gbutton.button))) {
                    // (a button the player has given to the game does only that)
                } else if (ev.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK && Zoom::Possible() && !port.menu.IsOpen()) {
                    stickWaiting = true;
                } else if (ev.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK || ev.gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE) {
                    toggleMenu();
                } else if (port.menu.IsOpen()) {
                    break;
                } else if (ev.gbutton.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK) {
                    if (port.net) {
                        chatOpen(!port.typing);
                    } else {
                        port.Key('p');
                    }
                } else if (ev.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) {
                    port.Key(multi ? 'n' : 'k', kKeyRestart);
                }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_UP:
                if (ev.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK && stickWaiting) {
                    stickWaiting = false;
                    if (!port.menu.IsOpen()) {
                        toggleMenu();
                    }
                }
                break;
            case SDL_EVENT_GAMEPAD_ADDED:
                if (SDL_Gamepad *gp = SDL_OpenGamepad(ev.gdevice.which)) {
                    gamepads.push_back(gp);
                }
                break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                for (auto it = gamepads.begin(); it != gamepads.end(); ++it) {
                    if (SDL_GetGamepadID(*it) == ev.gdevice.which) {
                        SDL_CloseGamepad(*it);
                        gamepads.erase(it);
                        break;
                    }
                }
                break;
            default: break;
            }
        }

        if (touch.TakeMenuPress()) {
            toggleMenu();
        }
        port.PumpHost(); // (a match hosted from the menu, listened for, the menu open or not)
        touch.Chat(port.net != nullptr); // (online, from the start or a match hosted from the menu)
        if (touch.TakeZoomPress()) {
            if (port.net) {
                chatOpen(!port.typing);
            } else {
                port.zoom.Both();
            }
        }
        if (Zoom::Possible()) {
            const int asked = FeatureValue("zoom");
            if (asked != zoomRow) {
                port.zoom.Choose(asked);
            }
            zoomRow = port.zoom.Choice();
            if (asked != zoomRow) {
                SetFeatureForNow("zoom", zoomRow);
                menuDirty = true;
            }
        }
        // XMVSF_RECOMP_PAD_OWNER_87_443: resolve identities once per
        // frame. Live instance pins P1/P2 against SDL hotplug reordering.
        owners.Refresh(gamepads, g_bindings, Table());
        if (port.opt.moviePlay.empty() && !port.opt.autoPlay) {
            // The keyboard is every player's (each has the keys chosen for it); the first gamepad is player
            // 1's, a second player 2's, and so on
            uint16_t pads[Machine::kMaxPlayers] = {};
            uint16_t combinedPads[Machine::kMaxPlayers] = {};
            int keyCount = 0;
            const bool *keys = SDL_GetKeyboardState(&keyCount);
            if (keysAfterChat) {
                keysAfterChat = std::any_of(keys, keys + keyCount, [](bool down) { return down; });
            }
            if (!(SDL_GetModState() & SDL_KMOD_ALT) && !port.typing && !keysAfterChat && !customStage.HondaAligning()) {
                for (int player = 0; player < Players(); player++) {
                    // Stage13: a controller-owned player only
                    // receives explicitly bound physical/K actions,
                    // not the recomp's default keyboard at the same time.
                    if (player >= 2 || !owners.Physical(player))
                        pads[player] |= ReadKeyboard(keys, player, &combinedPads[player]);
                }
                port.service = keys[SDL_SCANCODE_9] && !KeyBound(SDL_SCANCODE_9);
            }
            bool hurry = multi && keys[SDL_SCANCODE_F] && !KeyBound(SDL_SCANCODE_F);
            // (the camera moved by the arrows with Left Shift held, and by each gamepad's d-pad or stick with its click held)
            if (!port.menu.IsOpen()) {
                int across = 0, down = 0;
                if (KeyZoomHeld(keys) && !(SDL_GetModState() & SDL_KMOD_ALT) && !customStage.HondaAligning()) {
                    across += keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT];
                    down += keys[SDL_SCANCODE_DOWN] - keys[SDL_SCANCODE_UP];
                }
                for (SDL_Gamepad *gp : gamepads) {
                    if (ZoomHeld(gp)) {
                        const int x = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTY);
                        const int right = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || x > kDead;
                        const int left = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_LEFT) || x < -kDead;
                        const int lower = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_DOWN) || y > kDead;
                        const int higher = SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_UP) || y < -kDead;
                        across += right - left;
                        down += lower - higher;
                        // (the click was the camera's, not the menu's, once it has been moved with it)
                        if (right || left || lower || higher) {
                            stickWaiting = false;
                        }
                    }
                }
                port.zoom.Pan(std::clamp(across, -1, 1), std::clamp(down, -1, 1));
            }
            pads[0] |= touch.Read(port.menu.IsOpen());
            bool trigger = false, both = false;
            const bool stepOnTrigger = !PadInputBound(g_bindings, Table(), {-1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER});
            for (int p = 0; p < Players(); ++p) {
                // Saved P1/P2 identities are authoritative. P3/P4 retain
                // remaining unclaimed gamepads for the recomp's co-op modes.
                SDL_Gamepad *gp = p < 2 ? owners.Gamepad(p) : owners.AdditionalGamepad(p - 2);
                if (p < 2 && (owners.Physical(p) || owners.Raw(p))) {
                    if(homeEnabled)
                        pads[p] |= owners.ReadRaw(p, Table(), &combinedPads[p]);
                    else
                        pads[p] |= owners.ReadRaw(p, Table());
                }
                if (!gp) continue;
                // Once a physical device is explicitly assigned, do NOT
                // also apply its generic SDL semantic pad mapping.
                if (p >= 2 || !owners.Physical(p))
                    pads[p] |= ReadGamepad(gp, p, &combinedPads[p]);
                const bool left = stepOnTrigger && SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kDead;
                trigger = trigger || left;
                hurry = hurry || (multi && left);
                if (left && !port.paused && !multi) pads[p] |= kTag;
                both = both || (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_START) &&
                                SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_BACK));
            }
            // The left trigger goes on by one frame (held: frame after frame, after a moment), once the game
            // has been stopped: it does not stop it, so a touch of it while playing does nothing
            port.hurry = hurry && !port.menu.IsOpen();
            triggerHeld = trigger && port.paused ? triggerHeld + 1 : 0;
            if (!port.menu.IsOpen() && (triggerHeld == 1 || (triggerHeld > 24 && triggerHeld % 4 == 0))) {
                port.Key('o');
            }
            uint16_t all = 0;
            for(int p=0;p<Machine::kMaxPlayers;++p)all|=pads[p]|combinedPads[p];
            uint16_t pressed = all & ~previousPad;
            previousPad = all;
            for(int p=0;p<Machine::kMaxPlayers;++p){
                previousPlayerPad[p]=pads[p];
                previousCombinedPad[p]=combinedPads[p];
            }
            // Start and Select held together open and close the menu, whatever they are bound to (the second
            // of them to go down is not also a press in the menu; neither reaches the game until let go)
            const bool liveTraining=trainingLive()&&!home.Visible()&&!options.Active()&&!stagePicker.Active()&&!port.menu.IsOpen();
            const bool coinNow=(all&kCoin)!=0||keys[SDL_SCANCODE_5];
            const bool coinEdge=coinNow&&!trainingCoinHeld;
            trainingCoinHeld=coinNow;
            if(!liveTraining&&trainingMenu.Active())trainingMenu.Close();
            const bool trainingCoinAction=liveTraining&&coinEdge;
            if(trainingCoinAction){
                if(trainingMenu.Active())trainingMenu.Close();else trainingMenu.Open();
                latchMenuInput();pressed=0;
                if(!port.menu.muted&&!audioLog)homeAudio.Select();
            }
            if(liveTraining)for(auto& pad:pads)pad&=static_cast<uint16_t>(~kCoin);
            if (both && !bothHeld && !liveTraining) {
                toggleMenu();
                pressed = 0;
                latchMenuInput();
            }
            bothHeld = both;
            // The menu's buttons are the same whatever the game's are set to: the arrows, the d-pad and the
            // left stick (and the game's own directions); Space, Enter and A choose; Backspace and B go back
            unsigned menuNow = 0;
            menuNow |= (previousPad & kUp) || keys[SDL_SCANCODE_UP] ? recomp::kMenuUp : 0;
            menuNow |= (previousPad & kDown) || keys[SDL_SCANCODE_DOWN] ? recomp::kMenuDown : 0;
            menuNow |= (previousPad & kLeft) || keys[SDL_SCANCODE_LEFT] ? recomp::kMenuLeft : 0;
            menuNow |= (previousPad & kRight) || keys[SDL_SCANCODE_RIGHT] ? recomp::kMenuRight : 0;
            menuNow |= keys[SDL_SCANCODE_SPACE] || (keys[SDL_SCANCODE_RETURN] && !(SDL_GetModState() & SDL_KMOD_ALT)) ? recomp::kMenuConfirm : 0;
            menuNow |= keys[SDL_SCANCODE_BACKSPACE] ? recomp::kMenuBack : 0;
            for (SDL_Gamepad *gp : gamepads) {
                menuNow |= SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_UP) ? recomp::kMenuUp : 0;
                menuNow |= SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_DOWN) ? recomp::kMenuDown : 0;
                menuNow |= SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_LEFT) ? recomp::kMenuLeft : 0;
                menuNow |= SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) ? recomp::kMenuRight : 0;
                menuNow |= SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_SOUTH) ? recomp::kMenuConfirm : 0;
                menuNow |= SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_EAST) ? recomp::kMenuBack : 0;
            }
            menuNow |= owners.RawMenu(Table());
            menuNow |= touch.Menu();
            // 87.443: no auto-repeat in any menu. Key/button must be
            // released before another action, irrespective of frame rate.
            unsigned menuPressed = menuNow & ~previousMenuButtons;
            previousMenuButtons = menuNow;
            if (both) {
                menuPressed = 0;
            }
            // Stage23 UI owner: P1's saved controller, physical A/B only.
            // Do not let P2 or remapped LP accidentally accept a row.
            unsigned trainingButtons=0;
            if(keys[SDL_SCANCODE_UP]||(pads[0]&kUp))trainingButtons|=recomp::kMenuUp;
            if(keys[SDL_SCANCODE_DOWN]||(pads[0]&kDown))trainingButtons|=recomp::kMenuDown;
            if(keys[SDL_SCANCODE_SPACE]||keys[SDL_SCANCODE_RETURN])trainingButtons|=recomp::kMenuConfirm;
            if(keys[SDL_SCANCODE_BACKSPACE])trainingButtons|=recomp::kMenuBack;
            if(auto* gp=owners.Gamepad(0)){
                if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_SOUTH))trainingButtons|=recomp::kMenuConfirm;
                if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_EAST))trainingButtons|=recomp::kMenuBack;
                const int y=SDL_GetGamepadAxis(gp,SDL_GAMEPAD_AXIS_LEFTY);
                if(y<-kDead||SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_DPAD_UP))trainingButtons|=recomp::kMenuUp;
                if(y>kDead||SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_DPAD_DOWN))trainingButtons|=recomp::kMenuDown;
            }else if(auto* js=owners.RawJoystick(0)){
                if(SDL_GetNumJoystickButtons(js)>0&&SDL_GetJoystickButton(js,0))trainingButtons|=recomp::kMenuConfirm;
                if(SDL_GetNumJoystickButtons(js)>1&&SDL_GetJoystickButton(js,1))trainingButtons|=recomp::kMenuBack;
            }
            const unsigned trainingPressed=trainingButtons&~previousTrainingButtons;
            previousTrainingButtons=trainingButtons;
            // Stage picker has its own directional edge and ambiguity
            // handling, independent from HOME/Options button histories.
            unsigned stageRaw = 0u;
            if (menuNow & recomp::kMenuLeft) stageRaw |= xmvsf_home::stage_nav::Left;
            if (menuNow & recomp::kMenuRight) stageRaw |= xmvsf_home::stage_nav::Right;
            if (menuNow & recomp::kMenuUp) stageRaw |= xmvsf_home::stage_nav::Up;
            if (menuNow & recomp::kMenuDown) stageRaw |= xmvsf_home::stage_nav::Down;
            const unsigned stageDirection = stageDirectionEdges.Press(
                stageRaw, stagePicker.Active() && !both);
            unsigned stagePressed = menuPressed & ~(recomp::kMenuLeft |
                recomp::kMenuRight | recomp::kMenuUp | recomp::kMenuDown);
            if (stageDirection & xmvsf_home::stage_nav::Left) stagePressed |= recomp::kMenuLeft;
            if (stageDirection & xmvsf_home::stage_nav::Right) stagePressed |= recomp::kMenuRight;
            if (stageDirection & xmvsf_home::stage_nav::Up) stagePressed |= recomp::kMenuUp;
            if (stageDirection & xmvsf_home::stage_nav::Down) stagePressed |= recomp::kMenuDown;

            bool stageLeftNow = stagePicker.Active() && keys[SDL_SCANCODE_Q];
            bool stageRightNow = stagePicker.Active() && keys[SDL_SCANCODE_E];
            if (stagePicker.Active()) {
                for (SDL_Gamepad *gp : gamepads) {
                    stageLeftNow |= SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
                    stageRightNow |= SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
                }
            }
            unsigned stagePagesNow = 0u;
            if (stageLeftNow) stagePagesNow |= xmvsf_home::stage_nav::Left;
            if (stageRightNow) stagePagesNow |= xmvsf_home::stage_nav::Right;
            const unsigned stagePagePressed = stagePageEdges.Press(
                stagePagesNow, stagePicker.Active() && !both);
            const bool stageLeftEdge = (stagePagePressed & xmvsf_home::stage_nav::Left) != 0u;
            const bool stageRightEdge = (stagePagePressed & xmvsf_home::stage_nav::Right) != 0u;
            if(trainingMenu.Active()||trainingCoinAction){
                const auto action=trainingMenu.Press(trainingCoinAction?0u:trainingPressed);
                using TrainingAction=xmvsf_home::TrainingMenu::Action;
                if(!port.menu.muted&&!audioLog){
                    if(action==TrainingAction::Move)homeAudio.Move();
                    else if(action!=TrainingAction::None)homeAudio.Select();
                }
                if(action==TrainingAction::Main){
                    EndSessionFeatures();
                    if(stageBeforeTraining>=0){SetFeatureForNow(session::kStageFeature,stageBeforeTraining);stageBeforeTraining=-1;}
                    if(trainingSelectSongOverride){SetFeatureForNow("custom_soundtrack",0);port.opt.soundtrack.clear();trainingSelectSongOverride=false;}
                    customStage.Clear();stageAudio.Clear();selectTailPending=false;selectTailStart=~uint64_t(0);
                    versusAudio.Stop();port.machine->Reset();home.Open();
                }
                latchMenuInput();
                for(auto& pad:pads)pad=0;
                for(auto& pad:combinedPads)pad=0;
            } else if (home.Visible()) { // XMVSF_RECOMP_HOME_87_435: main choices in the native SDL3 loop
                if (stagePicker.Active()) {
                    const auto stageAction = stagePicker.Press(stagePressed, stageLeftEdge, stageRightEdge);
                    if (stageAction == xmvsf_home::StagePicker::Action::Move) homeAudio.Move();
                    if (stageAction == xmvsf_home::StagePicker::Action::Back) homeAudio.Select();
                    if (stageAction == xmvsf_home::StagePicker::Action::Confirm) {
                        // Stage feature 1..11 maps to native 0..10 at FF5113.
                        // No INI write. Do not let training's stage leak into later modes.
                        if (stageBeforeTraining < 0)
                            stageBeforeTraining = FeatureSetting(session::kStageFeature);
                        if(stagePicker.Original()){
                            customStage.Clear();
                            SetFeatureForNow(session::kStageFeature, stagePicker.Selected() + 1);
                        }else{
                            if(!customStage.Select(unsigned(stagePicker.Selected()-xmvsf_home::StagePicker::kOriginals+1))){
                                homeAudio.Move();
                                continue;
                            }
                            SetFeatureForNow(session::kStageFeature,6); // native stage 05, original collision/camera
                        }
                        stageAudio.Configure(customStage.Id());
                        selectTailPending=true;selectTailStart=~uint64_t(0);
                        if(audio)SDL_ClearAudioStream(audio);
                        // Capture this exact last visible stage-picker frame
                        // before resetting the ROM. The film and pixel box remain.
                        if (presenter.Renderer()) {
                            const uint64_t at = SDL_GetTicks();
                            if (!selectReveal.Capture(presenter.Renderer(), at, [&]() {
                                    return homeTextures.RenderStagePicker(
                                        presenter.Renderer(), at, stagePicker, false);
                                })) {
                                std::fprintf(stderr, "87.468: no stage capture, normal select presentation\n");
                            }
                        }
                        // The native ROM asks for song 02 at character select.
                        // Use our existing Ogg only when no custom soundtrack
                        // was configured; all other songs remain native.
                        ensureSelectMusic();
                        // Sound "Fight!" on THIS level-confirm edge, not when
                        // the native character-select picture appears.
                        // A dedicated output stream survives homeAudio.Step(false).
                        trainingWaitingFight = homeAudio.Fight(!port.menu.muted && !audioLog);
                        if (!trainingWaitingFight && !port.menu.muted && !audioLog)
                            homeAudio.Select(); // missing WAV/device: retain button feedback
                        combatHud.SetMode(xmvsf_combat::Mode::Training);
                        CancelLocalVersusBoot();
                        localVersus=false;
                        session::StartSession(*port.machine);
                        stagePicker.Close();
                        home.Hide();
                    }
                } else {
                const int oldMenuRow = home.Selection();
                const xmvsf_home::Action choice = home.Press(menuPressed);
                if (home.Selection() != oldMenuRow) homeAudio.Move();
                if (choice != xmvsf_home::Action::None) homeAudio.Select();
                switch (choice) {
                case xmvsf_home::Action::Arcade:
                    customStage.Clear();stageAudio.Clear();selectTailPending=false;selectTailStart=~uint64_t(0);
                    combatHud.SetMode(xmvsf_combat::Mode::Arcade);
                    CancelLocalVersusBoot();
                    localVersus=false;
                    if (stageBeforeTraining >= 0) {
                        SetFeatureForNow(session::kStageFeature, stageBeforeTraining);
                        stageBeforeTraining = -1;
                    }
                    if (trainingSelectSongOverride) {
                        SetFeatureForNow("custom_soundtrack", 0);
                        port.opt.soundtrack.clear();
                        trainingSelectSongOverride = false;
                    }
                    EndSessionFeatures();
                    ensureSelectMusic();
                    port.machine->Reset();
                    home.Hide();
                    break;
                case xmvsf_home::Action::Training:
                    stagePicker.Open(); // select before training resets the machine
                    break;
                case xmvsf_home::Action::Versus:
                    customStage.Clear();stageAudio.Clear();selectTailPending=true;selectTailStart=~uint64_t(0);
                    if(audio)SDL_ClearAudioStream(audio);
                    combatHud.SetMode(xmvsf_combat::Mode::Versus);
                    if (stageBeforeTraining >= 0) {
                        SetFeatureForNow(session::kStageFeature, stageBeforeTraining);
                        stageBeforeTraining = -1;
                    }
                    if (trainingSelectSongOverride) {
                        SetFeatureForNow("custom_soundtrack", 0);
                        port.opt.soundtrack.clear();
                        trainingSelectSongOverride = false;
                    }
                    // Capture HOME before hiding it, as Training captures its stage picker.
                    if(presenter.Renderer()){
                        const uint64_t at=SDL_GetTicks();
                        selectReveal.Capture(presenter.Renderer(),at,[&](){
                            return homeTextures.Render(presenter.Renderer(),at,false);
                        });
                    }
                    localVersus=true;
                    versusSelectReady[0]=versusSelectReady[1]=false;
                    versusSelectLatch[0]=versusSelectLatch[1]=0;
                    ensureSelectMusic();
                    StartLocalVersusBoot(*port.machine);
                    home.Hide();
                    break;
                case xmvsf_home::Action::Options:
                    home.Hide();
                    if (presenter.Renderer()) {
                        options.Open(); // XMVSF_RECOMP_OPTIONS_87_442
                    } else {
                        // GPU/headless diagnostic fallback only. Our ordinary
                        // SDL3 2D path always uses the real custom Options.
                        homeReturnFromOptions = true;
                        port.MenuPicture(menuBase, menuWidth, menuHeight);
                        port.menu.Open(true);
                        menuDirty = true;
                    }
                    break;
                case xmvsf_home::Action::None: break;
                }
                }
                latchMenuInput();
            } else if (options.Active()) {
                const int optionAction = options.Press(
                    menuPressed, window, g_bindings, Table(),
                    port.opt.settingsPath, owners);
                if (optionAction == 1) homeAudio.Move();
                if (optionAction == 2 || optionAction == 3) homeAudio.Select();
                if (!options.Active()) home.Open();
                latchMenuInput();
            } else if (port.menu.IsOpen()) {
                if (menuPressed) {
                    port.MenuAct(port.menu.Press(menuPressed));
                    menuDirty = true;
                } else if (pressed) {
                    port.menu.Note(""); // (a press of something else still takes the note away)
                    menuDirty = true;
                }
                if (!port.menu.IsOpen()) {
                    latchMenuInput();
                }
            } else if (port.leaving) {
                // (online, Esc's overlay: the host's mode, this player's fighters, leaving: Port::OnlineMenu; this side's
                // player stands still meanwhile)
                if (menuPressed) {
                    port.OnlineMenu(menuPressed);
                }
                latchMenuInput();
            }
            if (homeReturnFromOptions && !port.menu.IsOpen()) {
                homeReturnFromOptions = false;
                home.Open();
            }
            for(int p=0;p<Machine::kMaxPlayers;++p){
                heldAtClose[p]&=previousPlayerPad[p];
                heldCombinedAtClose[p]&=previousCombinedPad[p];
            }
            // Character selection uses physical A/B independently of combat
            // remapping. Leave Training's established owner path untouched.
            if(homeEnabled&&!session::InSession()&&!home.Visible()&&!options.Active()&&
               !port.menu.IsOpen()&&port.machine->ram[0x5104]==0&&port.machine->ram[0x5105]==4){
                for(int p=0;p<2;++p){
                    if(auto* gp=owners.Gamepad(p)){
                        pads[p]&=static_cast<uint16_t>(~(kKick1|kKick2));
                        if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_SOUTH))pads[p]|=kKick1;
                        if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_EAST))pads[p]|=kKick2;
                    }
                }
            }
            for (int player = 0; player < Machine::kMaxPlayers; player++) {
                port.pad[player] = static_cast<uint16_t>((pads[player] & ~heldAtClose[player]) |
                    (combinedPads[player] & ~heldCombinedAtClose[player]));
            }
            // Independent physical selector input. In the capture, native
            // phases were ready for 525 frames, but the routed panel was
            // always zero. Do not depend on combat bindings or the shared
            // menu-close mask for this local two-controller screen.
            const bool nativeVersusSelect=localVersus&&!home.Visible()&&!options.Active()&&
                !stagePicker.Active()&&!port.menu.IsOpen()&&
                port.machine->ram[0x5104]==0&&port.machine->ram[0x5105]==4;
            for(int p=0;p<2;++p){
                const unsigned phase=port.machine->ram[0x5180+0x20*p];
                if(!nativeVersusSelect||phase==0){
                    versusSelectReady[p]=false;
                    continue;
                }
                constexpr uint16_t directions=kLeft|kRight|kUp|kDown;
                constexpr uint16_t selectMask=directions|kPunch1|kPunch2|kPunch3|kKick1|kKick2|kKick3;
                uint16_t ui=pads[p]&(directions|kKick1|kKick2|kPunch1|kPunch2);
                if(auto* gp=owners.Gamepad(p)){
                    const int x=SDL_GetGamepadAxis(gp,SDL_GAMEPAD_AXIS_LEFTX);
                    const int y=SDL_GetGamepadAxis(gp,SDL_GAMEPAD_AXIS_LEFTY);
                    if(x<-kDead||SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_DPAD_LEFT))ui|=kLeft;
                    if(x>kDead||SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_DPAD_RIGHT))ui|=kRight;
                    if(y<-kDead||SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_DPAD_UP))ui|=kUp;
                    if(y>kDead||SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_DPAD_DOWN))ui|=kDown;
                    if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_SOUTH))ui|=kKick1;
                    if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_EAST))ui|=kKick2;
                    if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_WEST))ui|=kPunch1;
                    if(SDL_GetGamepadButton(gp,SDL_GAMEPAD_BUTTON_NORTH))ui|=kPunch2;
                }else if(auto* js=owners.RawJoystick(p)){
                    const int x=SDL_GetNumJoystickAxes(js)>0?SDL_GetJoystickAxis(js,0):0;
                    const int y=SDL_GetNumJoystickAxes(js)>1?SDL_GetJoystickAxis(js,1):0;
                    const Uint8 hat=SDL_GetNumJoystickHats(js)>0?SDL_GetJoystickHat(js,0):0;
                    if(x<-9000||(hat&SDL_HAT_LEFT))ui|=kLeft;
                    if(x>9000||(hat&SDL_HAT_RIGHT))ui|=kRight;
                    if(y<-9000||(hat&SDL_HAT_UP))ui|=kUp;
                    if(y>9000||(hat&SDL_HAT_DOWN))ui|=kDown;
                    if(SDL_GetNumJoystickButtons(js)>0&&SDL_GetJoystickButton(js,0))ui|=kKick1;
                    if(SDL_GetNumJoystickButtons(js)>1&&SDL_GetJoystickButton(js,1))ui|=kKick2;
                    if(SDL_GetNumJoystickButtons(js)>2&&SDL_GetJoystickButton(js,2))ui|=kPunch1;
                    if(SDL_GetNumJoystickButtons(js)>3&&SDL_GetJoystickButton(js,3))ui|=kPunch2;
                }
                if(!versusSelectReady[p]){
                    // Keep held directions live; do not let a held menu
                    // confirmation become an accidental first character.
                    versusSelectLatch[p]=ui&(kKick1|kKick2|kPunch1|kPunch2);
                    versusSelectReady[p]=true;
                }
                versusSelectLatch[p]&=ui;
                port.pad[p]=static_cast<uint16_t>((port.pad[p]&~selectMask)|(ui&~versusSelectLatch[p]));
                if(xmvsf_replay::Current().Active()){
                    static uint16_t lastUi[2]={0xffff,0xffff},lastOut[2]={0xffff,0xffff};
                    if(lastUi[p]!=ui||lastOut[p]!=port.pad[p]){
                        lastUi[p]=ui;lastOut[p]=port.pad[p];
                        std::fprintf(stderr,"XMVSF VERSUS_INPUT frame=%llu P%d device=%u ui=%04X mapped=%04X latch=%04X out=%04X phase=%u\n",
                            static_cast<unsigned long long>(port.machine->frame),p+1,
                            unsigned(owners.AssignedInstance(p)),unsigned(ui),unsigned(pads[p]),
                            unsigned(versusSelectLatch[p]),unsigned(port.pad[p]),phase);
                    }
                }
            }
            if(localVersus&&xmvsf_replay::Current().Active()&&port.machine->ram[0x5105]==8){
                // Capture the missing boundary: mapped device words before
                // the release latch, and the actual words sent to the board.
                static uint16_t lastMapped[2]={0xffff,0xffff},lastMacro[2]={0xffff,0xffff},lastSent[2]={0xffff,0xffff};
                for(int p=0;p<2;++p){
                    if(lastMapped[p]!=pads[p]||lastMacro[p]!=combinedPads[p]||lastSent[p]!=port.pad[p]){
                        lastMapped[p]=pads[p];lastMacro[p]=combinedPads[p];lastSent[p]=port.pad[p];
                        std::fprintf(stderr,"XMVSF VERSUS_COMBAT_INPUT frame=%llu P%d device=%u individual=%04X macro=%04X latch=%04X macro_latch=%04X sent=%04X\n",
                            static_cast<unsigned long long>(port.machine->frame),p+1,unsigned(owners.AssignedInstance(p)),
                            unsigned(pads[p]),unsigned(combinedPads[p]),unsigned(heldAtClose[p]),unsigned(heldCombinedAtClose[p]),unsigned(port.pad[p]));
                    }
                }
            }
        }

        // Recording feedback survives native frame skipping, SDL menu
        // navigation, and the automatic compact capture stop (900 frames / size cap).
        const bool f10Recording = xmvsf_replay::Current().Active();
        if(!f10Recording&&xmvsf_f10::Capture::Get().Active())xmvsf_f10::Capture::Get().Stop("F9 replay ended");
        if (f10PreviousActive && !f10Recording) {
            f10Notice = "F9 SAVED"; // auto-stop, not an F10 key press
            f10NoticeUntil = SDL_GetTicks() + 3500;
        }
        f10PreviousActive = f10Recording;
        if (!f10Recording && !f10Notice.empty() &&
            SDL_GetTicks() >= f10NoticeUntil)
            f10Notice.clear();
        const std::string f10Label = f10Recording
            ? "F9 REC  " +
              std::to_string(xmvsf_replay::Current().Frames()) + " FRAMES"
            : f10Notice;
        presenter.SetF10Status(f10Recording, f10Label);
        const std::string f10Title = f10Recording
            ? std::string(title) + " [F9 RECORDING]"
            : (f10Notice.empty() ? std::string(title)
                                 : std::string(title) + " [" + f10Notice + "]");
        if (f10Title != f10LastTitle) {
            SDL_SetWindowTitle(window, f10Title.c_str());
            f10LastTitle = f10Title;
        }

        // Reserve the pane layout as soon as the training preference is on,
        // including selection and round intro. Visibility is a separate gate.
        const bool framePaneReserved=homeEnabled&&session::InSession()&&
            FeatureSetting("xmvsf_training_frame_data")&&presenter.Renderer()&&!Turned();
        const bool framePaneWanted=framePaneReserved&&trainingLive()&&!home.Visible()&&
            !options.Active()&&!port.menu.IsOpen();
        // The window takes the picture's shape again when that changes (widescreen, or the Display page's
        // shape), and its size when the Display page's size does: a window only, not full screen or maximized
        {
            static int shownColumns = columns, shownSize = scale;
            static Shape shownShape = DisplayShape();
            static bool shownTurned = Turned();
            const int now = port.FramedColumns() ? port.FramedColumns()
                            : TheGame().widestPicture ? std::clamp(TheGame().widestPicture(), +Video::kWidth, +Video::kMaxWidth) : columns;
            const int size = port.opt.scale > 0 ? port.opt.scale : WindowSize();
            if (now != shownColumns || DisplayShape() != shownShape || size != shownSize || Turned() != shownTurned) {
                if (!(SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED))) {
                    int windowWidth = 0, windowHeight = 0;
                    SDL_GetWindowSize(window, &windowWidth, &windowHeight);
                    if (size != shownSize || Turned() != shownTurned) {
                        windowHeight = windowTall(size);
                    }
                    const int gutter=homeEnabled&&!Turned()&&FeatureSetting("xmvsf_training_frame_data")
                        ?int(std::ceil(windowHeight*framePaneRatio))+1:0;
                    SDL_SetWindowSize(window, static_cast<int>(std::lround(windowHeight * windowShape(now)))+gutter, windowHeight);
                }
                shownColumns = now;
                shownShape = DisplayShape();
                shownSize = size;
                shownTurned = Turned();
            }
        }
        followShader();
        presenter.SetVsync(xmvsfClassic ? true : FeatureOn("display_vsync")); // 87.440 SDL2-style VSync
        if (port.quit) {
            break;
        }
        // The picture in the window as the Display page says (present.h)
        int width = 0, height = 0;
        presenter.Size(width, height);
        presenter.SetScaling(DisplayScaling());
        // (a vertical game's picture turned upright: as many columns as the board's lines, as many rows as its columns;
        // the menu stays as it is, over the turned picture in its middle: Port::MenuPicture)
        const bool turned = Turned();
        // (a framed picture, Port::Framed: in the shape of its columns)
        const int shapeColumns = port.FramedColumns() ? port.FramedColumns() : port.ShownWidth();
        const bool framePane=framePaneWanted&&presenter.Renderer()&&!turned;
        // Fit a single game+pane composition in the existing output.
        // Never move/resize the OS window on pane visibility or toggle.
        // Limit height first so the pane keeps its 240:540 aspect ratio.
        int gameWidth=width,gameHeight=height;
        if(framePaneReserved){
            const float ratio=std::max(0.01f,windowShape(shapeColumns));
            gameHeight=std::max(1,std::min(height,int(std::floor(width/(ratio+framePaneRatio)))));
            gameWidth=std::max(1,width-int(std::ceil(gameHeight*framePaneRatio)));
        }
        SDL_FRect where = turned ? FitPicture(width, height, Video::kHeight, port.ShownWidth(), DisplayShape(), DisplayScaling())
                                 : FitPicture(gameWidth, gameHeight, shapeColumns, Video::kHeight, DisplayShape(), DisplayScaling());
        const float paneWidth=where.h*framePaneRatio;
        if(framePaneReserved){
            where.x=std::max(0.f,std::floor((width-where.w-paneWidth)/2.f));
            where.y=std::floor((height-where.h)/2.f);
        }
        f6Screen="gameplay";f6Audit=true;
        if(framePane||nativeCapture.Pending()){
            const SDL_FRect pane{where.x+where.w,where.y,paneWidth,where.h};
            // Presenter calls this after the actual image, zoom and
            // transition/touch overlay, immediately before SDL present.
            // Reuse the existing hook: no alternate render or game Tick.
            presenter.SetSidePane([&,pane,framePane](SDL_Renderer* r){
                if(framePane)xmvsf_home::frame_pane::Draw(r,pane);
                captureVisible(r);
            });
        }else presenter.SetSidePane({});
        const SDL_FRect menuWhere = turned ? FitPicture(width, height, port.ShownWidth(), Video::kHeight, DisplayShape(), DisplayScaling()) : where;
        touch.Layout(width, height, where);
        int touchWidth = 0, touchHeight = 0;
        if (touch.TakePicture(touchPicture, touchWidth, touchHeight)) {
            presenter.SetOverlay(touchPicture.empty() ? nullptr : touchPicture.data(), touchWidth, touchHeight);
        }

        homeAudio.Step(home.Visible() || options.Active()); // XMVSF_RECOMP_OPTIONS_87_442
        if (home.Visible()) { hitFx.Reset(); cps2recomp::xmvsf_fx::Reset(); versusAudio.Stop(); stageAudio.Clear(); stunBar.Reset(); combatHud.Reset(); CancelLocalVersusBoot(); }
        if(options.Active()||port.menu.IsOpen())stageAudio.Hold();
        if (options.Active()) { // XMVSF_RECOMP_OPTIONS_87_442: three native tabs
            if (presenter.Renderer()) {
                presenter.UseClassicMenuCanvas(true);
                const uint64_t menuTick = SDL_GetTicks();
                f6Screen="options";f6Audit=false;
                const bool painted=homeTextures.RenderOptions(presenter.Renderer(), menuTick,
                                           options, g_bindings, Table(), owners,false);
                if(painted){captureVisible(presenter.Renderer());SDL_RenderPresent(presenter.Renderer());}
                finishF6();
            } else if (nativeCapture.Pending()) {
                nativeCapture.Consume();
                std::fprintf(stderr, "F6 native capture: Options renderer unavailable\n");
            }
            SDL_Delay(8);
            nextFrame = SDL_GetTicksNS();
            continue;
        }
        if (stagePicker.Active()) { // XMVSF_RECOMP_STAGES_87_455: no game Tick while choosing
            if (presenter.Renderer()) {
                presenter.UseClassicMenuCanvas(true);
                const uint64_t menuTick = SDL_GetTicks();
                f6Screen="stages";f6Audit=false;
                if(homeTextures.RenderStagePicker(presenter.Renderer(),menuTick,stagePicker,false)){
                    captureVisible(presenter.Renderer());SDL_RenderPresent(presenter.Renderer());
                }
                finishF6();
            } else if (nativeCapture.Pending()) {
                nativeCapture.Consume();
                std::fprintf(stderr, "F6 native capture: stage picker renderer unavailable\n");
            }
            SDL_Delay(8);
            nextFrame = SDL_GetTicksNS();
            continue;
        }
        if (home.Visible()) { // XMVSF_RECOMP_HOME_87_435: present our menu, no game Tick.
            // XMVSF_RECOMP_MENU_TEXTURES_87_441: actual SDL texture layers,
            // matching our original SDL2 frontend. No CPU full-menu blending.
            if (homeTextures.Renderable(presenter.Renderer(), xmvsfClassic)) {
                presenter.UseClassicMenuCanvas(true);
                const uint64_t menuTick = SDL_GetTicks();
                f6Screen="home";f6Audit=false;
                if(homeTextures.Render(presenter.Renderer(),menuTick,false)){
                    captureVisible(presenter.Renderer());SDL_RenderPresent(presenter.Renderer());
                }else {
                    home.Draw(homePicture, SDL_GetTicks());
                    f6Screen="home-fallback";f6Audit=false;
                    const float fallbackScale = std::max(0.001f, std::min(
                        float(width) / 960.0f, float(height) / 540.0f));
                    const SDL_FRect fallbackRect{
                        (float(width) - 960.0f * fallbackScale) * 0.5f,
                        (float(height) - 540.0f * fallbackScale) * 0.5f,
                        960.0f * fallbackScale, 540.0f * fallbackScale};
                    presenter.Show(homePicture.data(), 960, 540, fallbackRect, nullptr, false);
                }
            } else {
                home.Draw(homePicture, SDL_GetTicks());
                f6Screen="home-fallback";f6Audit=false;
                const float fallbackScale = std::max(0.001f, std::min(
                    float(width) / 960.0f, float(height) / 540.0f));
                const SDL_FRect fallbackRect{
                    (float(width) - 960.0f * fallbackScale) * 0.5f,
                    (float(height) - 540.0f * fallbackScale) * 0.5f,
                    960.0f * fallbackScale, 540.0f * fallbackScale};
                presenter.Show(homePicture.data(), 960, 540, fallbackRect, nullptr, false);
            }
            finishF6();
            SDL_Delay(8);
            nextFrame = SDL_GetTicksNS();
            continue;
        }
        if (port.menu.IsOpen()) {
            // The game's picture as it was, with the menu over it
            if (menuDirty) {
                menuDirty = false;
                menuPicture = menuBase;
                port.menu.Draw(menuPicture.data(), static_cast<int>(menuWidth), static_cast<int>(menuHeight));
            }
            f6Screen="ingame-menu";f6Audit=false;
            // (not through a shader: the menu is drawn three times the board's size, and is not the game's picture)
            presenter.Show(menuPicture.data(), static_cast<int>(menuWidth), static_cast<int>(menuHeight), menuWhere, nullptr, false);
            finishF6();
            SDL_Delay(8);
            nextFrame = SDL_GetTicksNS();
            continue;
        }

        // (the game's time to the screen's: under 1 slowed, over 1 faster than the board)
        const auto rate = port.menu.GameRate();
        const double pace = port.paused ? 1.0 : static_cast<double>(rate.frames) / rate.ticks;
        // Live HUD Ink viewer retired; F6/F9 are passive evidence only.
        // Capture the primary raster pass even on the transition into combat.
        // Do not rely on F9 or recalculate object bounds after the frame.
        const bool stunVisible=stunEnabled && !FeatureOn("xmvsf_hide_stun");
        if (port.machine) {
            port.machine->video.hudShock= combatHud.Ready();
            port.machine->video.customCombatHud= combatHud.Ready();
            port.machine->video.customHyperHud= combatHud.HasHyperArt();
            port.machine->captureStunDepth=stunVisible || combatHud.Ready();
            port.machine->soundtrack.customXmvsfStageMusic=stageAudio.Ready();
            customStage.SetTraining(session::InSession()&&!localVersus);
            port.machine->video.customStageUser=customStage.Id()?&customStage:nullptr;
            port.machine->video.customStageLine=customStage.Id()?&xmvsf_home::CustomStage::Scanline:nullptr;
            port.machine->video.customStageForeground=(customStage.Id()==11||customStage.Id()==13)?&xmvsf_home::CustomStage::ForegroundScanline:nullptr;
            port.machine->video.customStageLatch=customStage.Id()?&xmvsf_home::CustomStage::Latch:nullptr;
            port.machine->video.customStageObjectY=(customStage.Id()==9||customStage.Id()==10||customStage.Id()==11)?&xmvsf_home::CustomStage::ObjectY:nullptr;
        }
        // Optional one-shot automatic diagnostic: begin before the next
        // native selection tick. Never use a keyboard event to arm it.
        if(autoSelectReplay&&!autoSelectStarted&&homeEnabled&&port.machine&&
           port.machine->ram[0x5104]==0&&port.machine->ram[0x5105]==4){
            autoSelectStarted=true;
            if(!xmvsf_replay::Current().Active()){
                const std::string root=f6Folder&&*f6Folder?f6Folder:"../screenshots/";
                if(xmvsf_replay::Current().Start(root,nativeSelectDiagnostic))xmvsf_f10::Capture::Get().Start(*port.machine,root,nativeSelectDiagnostic);
                replayKeyEvidence("AUTO SELECT START");
            }
        }
        const bool stageTiming=profileStage&&customStage.Id()!=0;
        const uint64_t stageTickBegin=stageTiming?SDL_GetTicksNS():0;
        const bool ran = port.Tick();
        if(hitFx.Ready()&&port.machine)hitFx.Observe(*port.machine);
        const uint64_t stageTickEnd=stageTiming?SDL_GetTicksNS():0;
        if(!nativeSelectDiagnostic&&autoSelectStarted&&xmvsf_replay::Current().Active()&&port.machine->ram[0x5000]==8){
            if(++autoCombatFrames>=120){
                xmvsf_replay::Current().Stop("auto selection completed");
                xmvsf_f10::Capture::Get().Stop("auto selection completed");
                replayKeyEvidence("AUTO SELECT STOP");
            }
        }
        std::array<int,4> matchPalette{{-1,-1,-1,-1}};
        if(homeEnabled){
            const auto& ram=port.machine->ram;
            for(unsigned side=0;side<2;++side)for(unsigned pick=0;pick<2;++pick){
                const unsigned at=0x50b0u+side*4u+pick*2u;
                matchPalette[side*2u+pick]=ChoosingMatchPalette(side,pick,
                    unsigned(ram[at])*256u+ram[at+1]);
            }
        }
        combatHud.Observe(port.machine->ram,static_cast<std::uint64_t>(port.machine->frame),
                          homeEnabled&&!cps2recomp::model::On(),XmvsfHudClock(port.machine->ram[0x5008]),XmvsfTrainingPoints(),matchPalette);
        stunBar.Observe(port.machine->ram,static_cast<std::uint64_t>(port.machine->frame),
                        stunVisible && !cps2recomp::model::On());
        // The captured ROM stays in step 04 throughout the VS screen.
        // Keep the custom grid even after both teams finish, until the
        // native versus raster coordinates are actually published.
        const auto& chooseRam=port.machine->ram;
        const unsigned step=unsigned(chooseRam[0x5104])*256u+chooseRam[0x5105];
        const unsigned joined=chooseRam[0x5101];
        const bool laterMatchup=xmvsf_select::MatchupWithoutChooser(
            chooseRam[0x5180],chooseRam[0x51a0],chooseRam[0x5140],chooseRam[0x5000]);
        const bool picksPending=xmvsf_select::SelectionPicksPending(joined,
            chooseRam[0x5183],chooseRam[0x51a3],chooseRam[0x5180],chooseRam[0x51a0],
            chooseRam[0x5140],chooseRam[0x5000]);
        const bool twoTeamAnnouncement=xmvsf_select::TwoTeamAnnouncement(joined,picksPending,
            chooseRam[0x5180],chooseRam[0x51a0],chooseRam[0x5183],chooseRam[0x51a3],chooseRam[0x5000]);
        const auto word=[&](unsigned at){return unsigned(chooseRam[at])*256u+chooseRam[at+1];};
        const bool customChoosing=homeEnabled&&selectionPresentation.ShowCharacterGrid(
            step,chooseRam[0x5100]!=0,picksPending,chooseRam[0x5140],chooseRam[0x5149],
            port.machine->cpsA[9],port.machine->cpsA[10],word(0x53c6),word(0x53c8));
        // Retain the real ownership gate above: diagnostic presentation
        // does not alter the cancellation window or native guest timing.
        const bool nativeSelectPicture=nativeSelectDiagnostic&&chooseRam[0x5100]!=0&&
            (step==4u||(step>=5u&&step<=8u&&chooseRam[0x5000]<8u));
        if(nativeSelectPicture){
            const std::array<unsigned,10> state{{step,chooseRam[0x5140],chooseRam[0x5149],
                chooseRam[0x5183],chooseRam[0x51a3],chooseRam[0x5113],
                word(0x50b0),word(0x50b2),word(0x50b4),word(0x50b6)}};
            if(state!=nativeSelectState){
                nativeSelectState=state;
                std::fprintf(stderr,"XMVSF NATIVE_SELECT frame=%llu step=%04X transition=%02X/%02X count=%u/%u stage_raw=%02X picks_raw=%04X/%04X/%04X/%04X grid=%u cpsA=%04X/%04X shadow=%04X/%04X\n",
                    static_cast<unsigned long long>(port.machine->frame),state[0],state[1],state[2],state[3],state[4],state[5],
                    state[6],state[7],state[8],state[9],unsigned(customChoosing),
                    unsigned(port.machine->cpsA[9]),unsigned(port.machine->cpsA[10]),word(0x53c6),word(0x53c8));
            }
        }else nativeSelectState.fill(~0u);
        // Trace actual frontend ownership alongside native phase changes.
        // No per-frame OAM dumps; the F6 marks correlate visible artwork.
        if(selectTrace()&&homeEnabled&&port.machine&&port.machine->ram.size()>0x51adu){
            const auto& r=port.machine->ram;
            const unsigned state[7]={unsigned(r[0x5104])*256u+r[0x5105],r[0x5180],r[0x51a0],
                r[0x5183],r[0x51a3],r[0x5000],unsigned(customChoosing)};
            bool changed=false;
            for(unsigned i=0;i<7;++i)if(state[i]!=selectTraceState[i])changed=true;
            if(changed){
                for(unsigned i=0;i<7;++i)selectTraceState[i]=state[i];
                std::fprintf(stderr,"XMVSF SELECT_TRACE PRESENT frame=%llu step=%04X phase=%02X/%02X count=%u/%u fight=%02X custom=%u joined=%02X progress=%02X/%02X versus=%llu\n",
                    static_cast<unsigned long long>(port.machine->frame),state[0],state[1],state[2],state[3],state[4],state[5],state[6],r[0x5101],r[0x5185],r[0x51a5],
                    static_cast<unsigned long long>(xmvsf_vs::Current().sequence));
            }
        }
        if(characterSelectWasActive&&!customChoosing){
            // Raster handoff changes only presentation. The original
            // native game-step edge owns the VS song and shock clock.
            if(xmvsf_replay::Current().Active())replayKeyEvidence("CUSTOM SELECT EXIT");
            const auto& ram=port.machine->ram;
            std::fprintf(stderr,"XMVSF SELECT NATIVE_PRESENTATION_HANDOFF frame=%llu step=%02X joined=%02X phase=%02X/%02X count=%u/%u\n",
                static_cast<unsigned long long>(port.machine->frame),ram[0x5105],ram[0x5101],
                ram[0x5180],ram[0x51a0],ram[0x5183],ram[0x51a3]);
            selectReveal.Cancel();
            presenter.SetOverlay(touchPicture.empty()?nullptr:touchPicture.data(),touchWidth,touchHeight);
        }
        if (customChoosing && !characterSelectWasActive)
            characterSelectEnteredFrame = static_cast<std::uint64_t>(port.machine->frame);
        characterSelectWasActive = customChoosing;
        const bool matchupAnnouncement=customChoosing&&
            (laterMatchup||twoTeamAnnouncement||xmvsf_select::SelectionAnnouncement(picksPending,chooseRam[0x5140]));
        if(!customChoosing){
            selectionGridVisited=false;
            selectionAnnouncementFrame=~uint64_t(0);
            fighterRevealSince.fill(~uint64_t(0));
        }else if(!matchupAnnouncement){
            selectionGridVisited=true;
            selectionAnnouncementFrame=~uint64_t(0);
        }else if(selectionAnnouncementFrame==~uint64_t(0)){
            selectionAnnouncementFrame=port.machine->frame;
        }
        const unsigned gridCoverage=matchupAnnouncement?
            xmvsf_select::GridDissolveCoverage(selectionGridVisited&&!laterMatchup,
                unsigned(std::min<uint64_t>(24u,port.machine->frame-selectionAnnouncementFrame))):64u;
        if (homeEnabled) {
            const std::uint64_t sequence = xmvsf_vs::Current().sequence;
            if (sequence != versusSeen) {
                versusSeen = sequence;
                // Challenger keeps FF5000=08 until two frames AFTER
                // entering step 08. Wait for the new intro before
                // interpreting 08 as actual combat.
                versusAwaitFreshCombat=step!=8u||chooseRam[0x5000]==8u;
                const bool cueOpened = versusAudio.Start(sequence);
                if (cueOpened) {
                    if (music) SDL_ClearAudioStream(music);
                } else {
                    // If the audio device/file is unavailable, do not leave
                    // the native HUD permanently masked. Keep the same
                    // original 120+30 clock as an explicit fallback.
                    XM87392::timeline().startWithSong(
                        static_cast<unsigned>(sequence),
                        static_cast<unsigned>(port.machine->frame));
                }
            }
            // The exact original native FIGHT status ends VS playback.
            // Keep source Ogg one-shot; no restart on repeated frames.
            if(step==8u&&chooseRam[0x5000]!=8u)versusAwaitFreshCombat=false;
            // The custom HUD is a presentation overlay. Native HP tiles
            // may exist during the wall/intro long before that overlay is
            // drawable. Anchor first ink to authored readiness instead.
            // Latest(3): no authored HUD through 821; first ready at 822.
            if(combatHud.Active()&&port.machine->video.customCombatHud&&
               step==8u&&!versusAwaitFreshCombat)
                xmvsf_vs::NoteCombatHudInk(8u,static_cast<unsigned>(port.machine->frame));
            const bool combat = step==8u&&chooseRam[0x5000u]==0x08u&&!versusAwaitFreshCombat;
            if (combat) {
                versusAudio.Stop();
                // The native character theme takes over at combat. Never
                // let selection song 02 leak back after the VS stream stops.
                if (port.machine->soundtrack.state.song == 0x02) {
                    port.machine->soundtrack.state.song = -1;
                    if (music) SDL_ClearAudioStream(music);
                }
            } else if (ran) {
                versusAudio.Step(static_cast<unsigned>(port.machine->frame),
                                 port.menu.muted || audioLog);
            }
        }
        // Versus holds HOME until BOTH selectors are truly ready. Its
        // native boot has already stopped fast-forward at that exact frame.
        if(LocalVersusBooting()){
            port.machine->audio.clear();
            nextFrame=SDL_GetTicksNS();
            continue;
        }
        // XMVSF_RECOMP_TRAINING_ENTRY_87_467: fast boot runs up to 120
        // native frames per Tick. Keep the last stage-picker presentation
        // until character select; never display the ROM's disclaimer/title.
        // Keep the established Training guard independently tested.
        if (session::EnteringTraining()) {
            // The original 87.467 startup guard stays independently tested.
            port.machine->audio.clear();
            nextFrame = SDL_GetTicksNS();
            continue;
        }
        if (trainingWaitingFight) {
            // The ROM is already at character select, but the previous
            // stage screen stays visible until the 1-second cue has finished.
            // Do not restart Fight! or cut it on the first select frame.
            if (homeAudio.FightPlaying()) {
                port.machine->audio.clear();
                SDL_Delay(8);
                nextFrame = SDL_GetTicksNS();
                continue;
            }
            homeAudio.FinishFight(); // no Fight! tail over character select
            trainingWaitingFight = false;
        }
        if(nativeSelectPicture&&selectReveal.Active()){
            selectReveal.Cancel();
            presenter.SetOverlay(touchPicture.empty()?nullptr:touchPicture.data(),touchWidth,touchHeight);
        }
        if (selectReveal.Active()) {
            // This starts only after 87.467's hidden fast boot is finished.
            // The new native character select keeps updating below the
            // opaque/transparent noise mask; no gameplay timing changes.
            if (selectReveal.Frame(SDL_GetTicks())) {
                presenter.SetOverlay(selectReveal.Pixels(),
                                     selectReveal.Width(), selectReveal.Height());
            } else {
                presenter.SetOverlay(touchPicture.empty() ? nullptr : touchPicture.data(),
                                     touchWidth, touchHeight);
            }
        }

        const unsigned stageStatus=port.machine->ram[0x5000];
        const bool stageScene=customStage.Id()&&port.machine->ram[0x5113]==5u&&step>=5u&&step<=8u&&stageStatus>=2u&&stageStatus<=12u;
        stageAudio.Step(stageStatus==8u,stageScene,ran&&!port.paused&&!FastForward()&&!port.hurry,port.menu.muted||audioLog);
        if (audio && silent != (port.menu.muted || audioLog)) {
            silent = port.menu.muted || audioLog;
            SDL_SetAudioStreamGain(audio, silent ? 0.0f : 1.0f);
        }
        std::vector<int16_t> &made = port.machine->audio;
        // Quiet the native QSound Fight! tail on the first visible selection
        // frame. Do not touch the separate custom song or intentional WAV cue.
        if(customChoosing && selectTailPending){
            selectTailPending=false;selectTailStart=uint64_t(port.machine->frame);
            if(audio)SDL_ClearAudioStream(audio);
        }
        if(customChoosing && selectTailStart!=~uint64_t(0)){
            const uint64_t now=uint64_t(port.machine->frame);
            const uint64_t age=now>=selectTailStart?now-selectTailStart:0;
            // First 24 frames silent; then restore native SFX over 18 frames.
            if(age<42u){
                const int gain=age<24u?0:int((age-24u)*100u/18u);
                for(auto& sample:made)sample=int16_t(int(sample)*gain/100);
            }else selectTailStart=~uint64_t(0);
        }else if(!customChoosing)selectTailStart=~uint64_t(0);
        if (audio && ran && !made.empty()) {
            // The game makes sound at its own pace and the sound device takes it at its own, and the two
            // clocks never quite agree. So the sound is played a touch faster when it is piling up and a
            // touch slower when it is running out (a fraction of a percent, far too little to hear), which
            // keeps a frame or two of it waiting: no gaps, no growing delay.
            // (Slowed, the sound is played slower by as much; faster, faster.)
            double waiting = SDL_GetAudioStreamQueued(audio) / (4.0 * QSound::kSampleRate) / pace;
            // (When much more than that is waiting (the game caught up after being held up, say) what waits
            // is thrown away: a click once, rather than sound that stays late for the seconds it would take
            // to play it off.)
            const bool droppedAudio=waiting > kAudioMost;
            if (droppedAudio) {
                SDL_ClearAudioStream(audio);
                waiting = 0;
                audioDropped++;
            }
            const double ratio = (1.0 + std::clamp((waiting - kAudioWaiting) * 0.5, -0.02, 0.02)) * pace;
            SDL_SetAudioStreamFrequencyRatio(audio, static_cast<float>(ratio));
            audioLeast = std::min(audioLeast, waiting);
            if (audioLog && port.frame % 60 == 0) {
                fprintf(stderr, "audio: frame %llu, %.0f ms waiting (least %.0f), ratio %.4f, thrown away %d times\n",
                        static_cast<unsigned long long>(port.frame), waiting * 1000, audioLeast * 1000, ratio, audioDropped);
                audioLeast = 1;
            }
            soundFilter.Apply(made.data(), made.size() / 2, FeatureValue("sound_filter"), QSound::kSampleRate);
            const bool submitted=SDL_PutAudioStreamData(audio, made.data(), static_cast<int>(made.size() * sizeof(int16_t)));
            xmvsf_replay::Current().PCM(port.machine->frame,made.data(),made.size(),QSound::kSampleRate,
                unsigned(silent)|(unsigned(droppedAudio)<<1)|(unsigned(submitted)<<2));
        }
        made.clear();
        if (ran && port.soundtrackOn && port.soundtrack.Any()) {
            // (fed as the game's sound is: the game's time's worth each frame, kept a frame or two ahead of the device)
            port.soundtrack.Make(port.machine->soundtrack.state, !FastForward() && !port.hurry, musicMade);
            if (!musicMade.empty()) {
                const int rate = port.soundtrack.Rate();
                if (!music) {
                    musicSpec.freq = rate;
                    music = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &musicSpec, nullptr, nullptr);
                    if (music) {
                        SDL_ResumeAudioStreamDevice(music);
                    } else {
                        fprintf(stderr, "Audio (soundtrack): %s\n", SDL_GetError());
                    }
                } else if (rate != musicSpec.freq) {
                    musicSpec.freq = rate;
                    SDL_SetAudioStreamFormat(music, &musicSpec, nullptr);
                }
            }
            if (music && !musicMade.empty()) {
                // Keep song 02's decoder position, but mute it while the
                // original FBNeo-timed VS cue owns the music channel.
                const bool hideSelect = versusAudio.Active() &&
                                        port.machine->soundtrack.state.song == 0x02;
                const bool intendedSilent = port.menu.muted || audioLog || hideSelect;
                if (musicSilent != intendedSilent) {
                    musicSilent = intendedSilent;
                    SDL_SetAudioStreamGain(music, musicSilent ? 0.0f : 1.0f);
                }
                double waiting = SDL_GetAudioStreamQueued(music) / (8.0 * musicSpec.freq) / pace;
                if (waiting > kAudioMost) {
                    SDL_ClearAudioStream(music);
                    waiting = 0;
                }
                const double ratio = (1.0 + std::clamp((waiting - kAudioWaiting) * 0.5, -0.02, 0.02)) * pace;
                SDL_SetAudioStreamFrequencyRatio(music, static_cast<float>(ratio));
                SDL_PutAudioStreamData(music, musicMade.data(), static_cast<int>(musicMade.size() * sizeof(float)));
            }
        }

        // (zoomed: the part of the picture the camera looks at, the readout's panels as they are)
        Zoomed zoomed;
        // (--video gpu: the game's picture drawn on the GPU from the native records, with the readouts over it, when the
        // presenter draws with SDL_GPU and the GPU can draw the frame: gpu_picture.h; else the CPU's picture)
        bool drawn = false;
        // The 384x224 source canvas is sent through the normal Presenter,
        // preserving nearest-neighbour sizing, the 87.468 dither transition,
        // F10 status and regular video/device lifecycle. The ROM still ticks.
        if(nativeSelectPicture&&!turned&&!port.menu.IsOpen()&&presenter.Renderer()){
            const auto* pixels=port.machine->Picture();
            const int width=port.machine->PictureWidth();
            if(pixels&&width>0){
                presenter.UseClassicMenuCanvas(false);
                auto& replay=xmvsf_replay::Current();
                replay.Picture(port.machine->frame,xmvsf_replay::NativePicture,pixels,width,Video::kHeight);
                replay.Picture(port.machine->frame,xmvsf_replay::ShownPicture,pixels,width,Video::kHeight);
                f6Screen="native-selection-diagnostic";
                presenter.Show(pixels,width,Video::kHeight,where,nullptr);
                drawn=true;
            }
        }
        if (customChoosing && !turned && !nativeSelectPicture &&
            !port.menu.IsOpen() && presenter.Renderer()) {
            const auto &ram = port.machine->ram;
            // F10 87.504: the ROM sometimes leaves cursor FF518C/FF51AC
            // pointing at a different character than the accepted ID.
            // The custom grid remains the authoritative visual location.
            const bool announcement=matchupAnnouncement;
            const bool cpuOpponent=announcement&&(ram[0x5101u]&2u)==0u;
            const bool retainedP1=xmvsf_select::RetainedTeam(joined,0u,ram[0x5180],ram[0x51a0],ram[0x5000]);
            const bool retainedP2=xmvsf_select::RetainedTeam(joined,1u,ram[0x51a0],ram[0x5180],ram[0x5000]);
            const bool p1Show = (joined&1u)!=0u||announcement;
            const bool p2Show = announcement||((ram[0x5101u] & 2u) != 0u &&
                (!session::InSession() || ram[0x5183u] >= 2u));
            const auto nativePick=[&](unsigned side,unsigned pick){
                const unsigned at=0x50b0u+side*4u+pick*2u;
                return std::uint16_t((unsigned(ram[at])<<8)|ram[at+1]);
            };
            static std::vector<uint32_t> selectFighters;
            const bool revealTeam[2]={announcement||retainedP1,announcement||retainedP2};
            std::array<unsigned,2> fighterCoverage{};
            for(unsigned side=0;side<2;++side){
                if(!revealTeam[side])fighterRevealSince[side]=~uint64_t(0);
                else{
                    if(fighterRevealSince[side]==~uint64_t(0))fighterRevealSince[side]=port.machine->frame;
                    fighterCoverage[side]=xmvsf_select::FighterRevealCoverage(
                        unsigned(std::min<uint64_t>(24u,port.machine->frame-fighterRevealSince[side])));
                }
            }
            if(revealTeam[0]||revealTeam[1]){
                selectFighters.assign(384u*224u,0u);
                // Four source banks, each assigned to its accepted team slot.
                // Unjoined sides retain the native CPU colors verbatim.
                std::array<std::array<uint16_t,16>,4> fighterPens{};
                unsigned customBanks=0;
                for(unsigned side=0;side<2;++side)for(unsigned pick=0;pick<2;++pick){
                    const unsigned i=side*2u+pick;
                    const int slot=matchPalette[i];
                    const auto* chosen=slot>=0?xmvsf_select_palette::Current().Get(nativePick(side,pick),unsigned(slot)):nullptr;
                    if(chosen){
                        std::copy_n(chosen->pens.begin(),16,fighterPens[i].begin());
                        customBanks|=1u<<i;
                    }
                }
                port.machine->video.PaintSelectionFighters(selectFighters.data(),fighterPens,customBanks,fighterCoverage);
            }
            // Real ROM acceptance counts: the selector's inversion/blink
            // ends as soon as a side accepts its second character, while
            // the chosen portrait remains visible.
            const bool p1CursorActive = !announcement && !retainedP1 && ram[0x5180u]>=1u&&ram[0x5180u]<=3u&&ram[0x5183u]<2u;
            const bool p2CursorActive = !announcement && !retainedP2 && ram[0x51A0u]>=1u&&ram[0x51A0u]<=3u&&ram[0x51A3u]<2u;
            const std::uint64_t elapsed =
                static_cast<std::uint64_t>(port.machine->frame) -
                characterSelectEnteredFrame;
            if (const auto *image = homeTextures.ComposeCharacterSelect(
                    presenter.Renderer(), elapsed,
                    announcement?nativePick(0u,1u):retainedP1?nativePick(0u,0u):cps2recomp::ChoosingVisualCharacterId(0u),
                    announcement?nativePick(1u,1u):retainedP2?nativePick(1u,0u):cps2recomp::ChoosingVisualCharacterId(1u),
                    p1Show, p2Show,
                    p1CursorActive, p2CursorActive,
                    announcement?nativePick(0u,0u):cps2recomp::ChoosingVisualCommittedId(0u, 0u),
                    announcement?nativePick(1u,0u):cps2recomp::ChoosingVisualCommittedId(1u, 0u),
                    (ram[0x5101u]&1u)!=0u&&ram[0x5180u]>=1u&&ram[0x5180u]<=3u,
                    (ram[0x5101u]&2u)!=0u&&ram[0x51A0u]>=1u&&ram[0x51A0u]<=3u,
                    session::InSession()&&!localVersus,announcement,cpuOpponent,
                    (revealTeam[0]||revealTeam[1])?selectFighters.data():nullptr,gridCoverage,retainedP1,retainedP2,
                    matchPalette[0],matchPalette[2])) {
                presenter.UseClassicMenuCanvas(false);
                if(xmvsf_replay::Current().Active()){
                    // Read the completed machine framebuffer directly. Windowed()
                    // mutates camera/zoom/readout state and must never be run
                    // a second time merely to observe the native picture.
                    xmvsf_replay::Current().Picture(port.machine->frame,xmvsf_replay::NativePicture,port.machine->Picture(),port.machine->PictureWidth(),Video::kHeight);
                    xmvsf_replay::Current().Picture(port.machine->frame,xmvsf_replay::ShownPicture,image->pixels.data(),image->width,image->height);
                }
                f6Screen="character-select";
                presenter.Show(image->pixels.data(), image->width,
                               image->height, where, nullptr);
                drawn = true;
            }
        }
        if (!drawn && !customStage.Id() && !framePane && !trainingMenu.Active() && port.gpuWanted &&
            !(stunBar.Active() && port.ShownWidth()==384) &&
            !(combatHud.Ready() && (combatHud.Active() || (step>=5u && step<=8u))) &&
            presenter.UsesGpu() && !presenter.Shaded() &&
            !turned && !port.FramedColumns()) {
            if (port.gpuPicture.Device() != presenter.Device()) {
                port.gpuPicture.Close();
                for (auto &g : port.guestPictures) {
                    g.picture->Close();
                }
                std::string gpuError;
                bool guestsOpen = true;
                for (auto &g : port.guestPictures) {
                    guestsOpen = guestsOpen && g.picture->Open(presenter.Device(), g.roms->graphics.data(), g.roms->graphics.size(), gpuError);
                }
                if (!guestsOpen ||
                    !port.gpuPicture.Open(presenter.Device(), port.roms.graphics.data(), port.roms.graphics.size(), gpuError) ||
                    (!port.extraRoms.graphics.empty() &&
                     !port.gpuPicture.SetExtraGraphics(port.extraRoms.graphics.data(), port.extraRoms.graphics.size(), gpuError))) {
                    fprintf(stderr, "--video gpu: %s; the CPU's picture is shown\n", gpuError.c_str());
                    port.gpuWanted = false;
                }
            }
            // (not with the panel drawn apart, which the GPU's picture does not do: zoom.h, by distance)
            if (port.gpuWanted && port.gpuPicture.CanDrawKept() && port.gpuPicture.KeptWidth() == port.ShownWidth() &&
                !cps2recomp::PictureMade() && !port.zoom.KeepsPanel()) {
                static std::vector<uint32_t> readouts;
                const bool isZoomed = port.Windowed(readouts, zoomed, true);
                drawn = presenter.ShowDrawn(
                    [&](SDL_GPUCommandBuffer *commands) { return port.gpuPicture.DrawKept(commands, readouts.data(), isZoomed); },
                    port.ShownWidth(), Video::kHeight, where, isZoomed ? &zoomed : nullptr);
            }
        }
        if(drawn&&!customChoosing&&xmvsf_replay::Current().Active())
            xmvsf_replay::Current().Picture(port.machine->frame,xmvsf_replay::NativePicture,port.machine->Picture(),port.machine->PictureWidth(),Video::kHeight);
        if (!drawn && turned) {
            // (the camera's zoom is a fighting game's: not with the picture turned)
            static std::vector<uint32_t> upright;
            port.Windowed(shown, zoomed);
            TurnPicture(shown.data(), port.ShownWidth(), upright);
            xmvsf_replay::Current().Picture(port.machine->frame,xmvsf_replay::ShownPicture,upright.data(),Video::kHeight,port.ShownWidth());
            presenter.Show(upright.data(), Video::kHeight, port.ShownWidth(), where, nullptr);
        } else if (!drawn) {
            const bool isZoomed = port.Windowed(shown, zoomed);
            if (!combatHud.HasStunArt() && !zoomed.columns && port.machine->StunDepth()) {
                if (!isZoomed)
                    stunBar.Paint(shown.data(),shown.size(),port.ShownWidth(),Video::kHeight,stunShockStep(),port.machine->StunDepth());
                else if (zoomed.panel && port.ShownWidth()==384 && shown.size()>=2*xmvsf_stun::kPixels)
                    stunBar.Paint(shown.data()+xmvsf_stun::kPixels,shown.size()-xmvsf_stun::kPixels,
                                  port.ShownWidth(),Video::kHeight,stunShockStep(),port.machine->StunDepth());
            }
            if(!zoomed.columns){
                if(!isZoomed)combatHud.Paint(shown.data(),shown.size(),port.ShownWidth(),Video::kHeight,stunShockStep(),port.machine->video,stunBar,port.machine->CombatHudDepth());
                else if(zoomed.panel&&port.ShownWidth()==384&&shown.size()>=2*xmvsf_stun::kPixels)
                    combatHud.Paint(shown.data()+xmvsf_stun::kPixels,shown.size()-xmvsf_stun::kPixels,384,Video::kHeight,stunShockStep(),port.machine->video,stunBar,port.machine->CombatHudDepth());
            }
            // Shopping District fog is above the final combat HUD and HC meters.
            if(!zoomed.columns){
                if(!isZoomed)customStage.PaintTopFog(shown.data(),shown.size(),port.ShownWidth(),Video::kHeight);
                else if(zoomed.panel&&port.ShownWidth()==384&&shown.size()>=2*xmvsf_stun::kPixels)
                    customStage.PaintTopFog(shown.data()+xmvsf_stun::kPixels,shown.size()-xmvsf_stun::kPixels,384,Video::kHeight);
            }
            // Frame data belongs exclusively to the external side pane;
            // do not rasterize the old floating S:xxF text in combat.
            if(trainingMenu.Active()){
                const int w=zoomed.columns?zoomed.width:port.ShownWidth();
                const int h=zoomed.columns?zoomed.height:Video::kHeight;
                trainingMenu.Draw(shown,w,h);
            }
            xmvsf_replay::Current().Picture(port.machine->frame,xmvsf_replay::ShownPicture,shown.data(),zoomed.columns?zoomed.width:port.ShownWidth(),zoomed.columns?zoomed.height:Video::kHeight);
            if (zoomed.columns) {
                presenter.Show(shown.data(), zoomed.width, zoomed.height, where, nullptr); // (framed: Port::Framed)
            } else {
                if(hitFx.Ready()&&!trainingMenu.Active()&&!port.menu.IsOpen()&&port.ShownWidth()==384){
                    presenter.SetCombatFx([&](SDL_Renderer*){
                        int dy=port.machine->video.customStageObjectY?port.machine->video.customStageObjectY(port.machine->video.customStageUser):0;
                        hitFx.Paint(*port.machine,where,isZoomed?&zoomed:nullptr,port.ShownWidth(),Video::kHeight,dy);
                    });
                }
                presenter.Show(shown.data(), port.ShownWidth(), Video::kHeight, where, isZoomed ? &zoomed : nullptr);
                presenter.SetCombatFx({});
            }
        }

        finishF6();

        if(stageTiming&&ran&&port.machine->ram[0x5000]==8u){
            const auto& ram=port.machine->ram;
            unsigned dizzyMask=0;
            for(unsigned side=0;side<2;++side){
                const unsigned b=0x4000u+side*0x400u;
                const unsigned act=unsigned(ram[b+0x60])*256u+ram[b+0x61];
                if(ram[b+0x135]==0xffu&&(act==0x1c38u||act==0x1c3au||act==0x1c36u))dizzyMask|=1u<<side;
            }
            const double tickMs=double(stageTickEnd-stageTickBegin)/1e6;
            const double afterTickMs=double(SDL_GetTicksNS()-stageTickEnd)/1e6;
            const auto frame=port.machine->frame;
            stageTickMax=std::max(stageTickMax,tickMs);
            stagePresentMax=std::max(stagePresentMax,afterTickMs);
            const bool edge=dizzyMask!=priorDizzyMask;
            const bool slow=(tickMs+afterTickMs)>1000.0/Machine::kFramesPerSecond;
            const bool report=++stageProfileFrames>=120;
            if(edge||report||(slow&&(frame<lastStageSlow||frame-lastStageSlow>=30))){
                std::fprintf(stderr,"XMVSF_STAGE_TIMING id=%u frame=%llu dizzy=%u edge=%u replay=%u tick_ms=%.3f paint_ms=%.3f after_tick_ms=%.3f tick_max_ms=%.3f after_tick_max_ms=%.3f\n",
                    customStage.Id(),static_cast<unsigned long long>(frame),dizzyMask,unsigned(edge),
                    unsigned(xmvsf_replay::Current().Active()),tickMs,customStage.LastPaintMs(),afterTickMs,stageTickMax,stagePresentMax);
                if(slow)lastStageSlow=frame;
                if(report){stageProfileFrames=0;stageTickMax=stagePresentMax=0;}
            }
            priorDizzyMask=dizzyMask;
        }else if(!stageTiming||port.machine->ram[0x5000]!=8u){
            priorDizzyMask=0;stageProfileFrames=0;stageTickMax=stagePresentMax=0;
        }

        if (!port.opt.unthrottled && !FastForward()) {
            nextFrame += static_cast<uint64_t>(kFrameNs);
            const uint64_t now = SDL_GetTicksNS();
            if (nextFrame > now) {
                SDL_DelayPrecise(nextFrame - now);
            } else if (now - nextFrame > 100000000ull) {
                nextFrame = now; // (fell far behind: start counting again)
            }
        }
    }
    // (for the checks: what a shaded window showed last, CPS2RECOMP_SHADER_SHOT=FILE.png)
    if (const char *shot = getenv("CPS2RECOMP_SHADER_SHOT"); shot && presenter.Shaded()) {
        std::vector<uint32_t> pixels;
        int width = 0, height = 0;
        if (presenter.Shader()->ReadBack(pixels, width, height)) {
            WritePng(shot, pixels.data(), static_cast<uint32_t>(width), static_cast<uint32_t>(height));
        }
    }
    for (SDL_Gamepad *gp : gamepads) {
        SDL_CloseGamepad(gp);
    }
    stageAudio.Clear();
    versusAudio.Stop();
    if (audio) {
        SDL_DestroyAudioStream(audio);
    }
    if (music) {
        SDL_DestroyAudioStream(music);
    }
    // (on to a Multi game run's next game: its window where this one is; on macOS the launcher starts it, and must
    // be in front for it to come forward)
    if (ProgramEnded() == kNextGame && !MultiGame().empty()) {
        KeepPlacement(window);
#ifdef __APPLE__
        HandFrontToLauncher();
#endif
    }
    port.gpuPicture.Close();
    for (auto &g : port.guestPictures) {
        g.picture->Close();
    }
    // XMVSF_RECOMP_MENU_TEXTURES_87_441: release SDL objects before
    // upstream closes the renderer/window and calls SDL_Quit.
    xmvsf_replay::Current().Stop("frontend shutdown");
    xmvsf_f10::Capture::Get().Stop("frontend shutdown");
    CancelLocalVersusBoot();
    selectReveal.Cancel();
    hitFx.Release(); // SDL textures before renderer destruction
    stagePicker.Release(); // before SDL3 renderer shutdown
    homeTextures.Release();
    homeAudio.Close();
    owners.Close(); // 87.443 raw SDL_Joystick resources before SDL_Quit.
    presenter.Close();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace port
