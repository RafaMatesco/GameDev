#include "arcane_heist_app.h"
#include "engine/core/engine_loop.h"
#include "engine/platform/crash_log.h"

#include <cstdlib>
#include <ctime>

int main() {
    engine::CrashLog::Init("arcane_heist.log", "ARCANE HEIST CRASH REPORT");
    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    engine::LoopConfig config{};
    config.window.title             = "Arcane Heist";
    config.window.width             = 1280;
    config.window.height            = 720;
    config.window.targetFps         = 0;
    config.window.resizable         = true;
    config.window.startMaximized    = true;
    config.window.msaa4x            = true;
    config.window.lockCursorOnStart = true;
    config.fixedDeltaTime           = 1.0f / 60.0f;
    config.maxFrameDelta            = 0.25f;
    config.maxSubSteps              = 5;

    ArcaneHeistApp app{};
    engine::EngineLoop loop{};
    const int exitCode = loop.Run(app, config);

    engine::CrashLog::Shutdown();
    return exitCode;
}
