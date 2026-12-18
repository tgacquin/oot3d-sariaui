// SPDX-License-Identifier: GPL-2.0-or-later
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cassert>
#include "input_common/sdl/sdl_joystick.h"

int main() {
    SDL_SetMainReady();
    assert(SDL_Init(SDL_INIT_GAMECONTROLLER) == 0);
    const int device = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,
                                                 SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 1);
    assert(device >= 0 && SDL_IsGameController(device));
    const auto id = SDL_JoystickGetDeviceInstanceID(device);
    for (int cycle = 0; cycle < 32; ++cycle) {
        // Keep a separate reference so an extra close is observable without dereferencing freed memory.
        auto* retained = SDL_JoystickOpen(device);
        assert(retained);
        {
            auto* controller = SDL_GameControllerOpen(device);
            assert(controller && SDL_GameControllerGetJoystick(controller) == retained);
            InputCommon::SDL::SDLJoystick pad("virtual", 0, retained, controller);
            if (cycle % 2) {
                pad.SetSDLJoystick(nullptr, nullptr);
                assert(SDL_JoystickFromInstanceID(id) == retained);
                pad.SetSDLJoystick(SDL_JoystickOpen(device), nullptr);
                pad.SetSDLJoystick(nullptr, nullptr);
                assert(SDL_JoystickFromInstanceID(id) == retained);
                controller = SDL_GameControllerOpen(device);
                assert(controller);
                pad.SetSDLJoystick(SDL_GameControllerGetJoystick(controller), controller);
            }
        }
        assert(SDL_JoystickFromInstanceID(id) == retained);
        SDL_JoystickClose(retained);
        assert(!SDL_JoystickFromInstanceID(id));
    }
    assert(SDL_JoystickDetachVirtual(device) == 0);
    SDL_Quit();
}
