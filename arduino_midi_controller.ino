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
    // On failure begin() returns false and update() then does nothing.
    runningApplication->begin();
}

void loop()
{
    if (runningApplication != nullptr)
    {
        runningApplication->update();
    }
}
