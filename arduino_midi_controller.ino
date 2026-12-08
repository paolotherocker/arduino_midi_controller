/**
 * @file arduino_midi_controller.ino
 * @brief Sketch entry point. Selects the configuration and delegates to Application.
 */
#include "src/application.h"
#include "src/config_pico.h"

namespace
{
ApplicationBase* runningApplication = nullptr;
}

void setup()
{
    // Available configurations (select by changing the template argument):
    //   config::Pico  Raspberry Pi Pico, see src/config_pico.h
    static Application<config::Pico> application;

    runningApplication = &application;
    if (runningApplication->begin() != ApplicationResult::Ok)
    {
        // The failure is latched on the display and update() then does nothing.
    }
}

void loop()
{
    if (runningApplication != nullptr)
    {
        runningApplication->update();
    }
}
