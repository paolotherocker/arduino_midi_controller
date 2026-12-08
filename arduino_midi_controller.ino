/**
 * @file arduino_midi_controller.ino
 * @brief Sketch entry point. Delegates to Application.
 */
#include "src/application.h"

void setup()
{
    if (application().begin() != ApplicationResult::Ok)
    {
        // The failure is latched on the display and update() then does nothing.
    }
}

void loop()
{
    application().update();
}
