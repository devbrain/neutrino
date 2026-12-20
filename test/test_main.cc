#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <cstdlib>

#ifdef _WIN32
namespace {
    void set_env(const char* name, const char* value) {
        _putenv_s(name, value);
    }
}
#else
namespace {
    void set_env(const char* name, const char* value) {
        setenv(name, value, 1);
    }
}
#endif

int main(int argc, char** argv) {
    set_env("SDL_AUDIODRIVER", "dummy");
    set_env("SDL_AUDIO_DRIVER", "dummy");
    set_env("SDL_VIDEODRIVER", "dummy");
    set_env("SDL_VIDEO_DRIVER", "dummy");
    // The dummy video driver starts SDL's raw evdev input backend, which logs
    // a permission error for every /dev/input/event* device it cannot open.
    set_env("SDL_LOGGING", "input=critical");
    // Tests keep off the desktop session: SDL connects to the D-Bus session bus at every
    // SDL_Init and asks the desktop portal for realtime priority for every audio thread,
    // about 0.12 s each time an application starts. An address libdbus refuses at once
    // makes SDL go without D-Bus for the whole run.
    set_env("DBUS_SESSION_BUS_ADDRESS", "disabled:");
    // Closing the dummy audio device waits for two buffers to play out: 46 ms with SDL's
    // default buffer at every application's shutdown, 3 ms with this one.
    set_env("SDL_AUDIO_DEVICE_SAMPLE_FRAMES", "64");

    return doctest::Context(argc, argv).run();
}
