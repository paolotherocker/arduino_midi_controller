/**
 * @file arduino_midi_controller.ino
 * @brief Sketch entry point. Delegates to Application. The board is selected in src/config.h.
 */
#include "src/application.h"

namespace
{
Application* runningApplication = nullptr;
}

void setup()
{
    static Application application;

    runningApplication = &application;
    if (runningApplication->begin() != ApplicationResult::Ok)
    {
        // The failure is latched on the display (if fitted) and update() then does nothing.
    }
}

void loop()
{
    if (runningApplication != nullptr)
    {
        runningApplication->update();
    }
}
