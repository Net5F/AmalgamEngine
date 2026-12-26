#include "Application.h"
#include "Timer.h"
#include "Config.h"
#include "SharedConfig.h"
#include "UserConfig.h"
#include "Paths.h"
#include "SDLHelpers.h"
#include "Log.h"
#include "AUI/Core.h"
#include <SDL3/SDL.h>
#include <memory>

namespace AM
{
namespace Client
{
Application::Application()
: sdl{SDL_INIT_VIDEO}
, userConfigInitializer{}
, sdlWindow{Config::WINDOW_TITLE, UserConfig::get().getWindowSize().w,
            UserConfig::get().getWindowSize().h, 0}
, sdlRenderer{sdlWindow.get(), nullptr}
, simEventDispatcher{}
, uiEventDispatcher{}
, networkEventDispatcher{}
, assetCache{sdlRenderer.get()}
, resourceData{}
, graphicData{resourceData.get(), assetCache}
, iconData{resourceData.get()}
, itemData{}
, castableData{graphicData}
, messageProcessorContext{networkEventDispatcher}
, network{messageProcessorContext}
, accountSession{network, networkEventDispatcher}
, chatSession{network, accountSession, networkEventDispatcher}
, simulationContext{simulation,
                    network,
                    simEventDispatcher,
                    uiEventDispatcher,
                    networkEventDispatcher,
                    graphicData,
                    iconData,
                    itemData,
                    castableData}
, simulation{simulationContext}
, uiContext{simulation,
            userInterface.getWorldObjectLocator(),
            network,
            accountSession,
            chatSession,
            uiEventDispatcher,
            simEventDispatcher,
            networkEventDispatcher,
            sdlRenderer.get(),
            graphicData,
            iconData,
            itemData}
, userInterface{uiContext}
, rendererContext{sdlRenderer.get(), simulation.getWorld(), userInterface,
                  [&]() { return simCaller.getProgress(); }, graphicData}
, renderer{rendererContext}
, networkCaller{std::bind_front(&WorldClientEndpoint::tick,
                                &network.worldEndpoint),
                SharedConfig::CLIENT_NETWORK_TICK_TIMESTEP_S, "Network", true}
, uiCaller{std::bind_front(&UserInterface::tick, &userInterface),
           Config::UI_TICK_TIMESTEP_S, "UserInterface", true}
, simCaller{std::bind_front(&Simulation::tick, &simulation),
            SharedConfig::SIM_TICK_TIMESTEP_S, "Sim", false}
, rendererCaller{std::bind_front(&Renderer::render, &renderer),
                 UserConfig::get().getFrameTimestepS(), "Renderer", true}
, callerGroup{{&simCaller, &uiCaller, &networkCaller, &rendererCaller},
              "Main loop"}
, messageProcessorExtension{}
, rendererExtension{}
, simulationExtension{}
, userInterfaceExtension{}
, eventHandlers{this, &renderer, &userInterface, &simulation}
, exitRequested{false}
{
    // Forward AmalgamUI's log messages to our log.
    // Note: We call the Log functions directly instead of using the macros, so
    //       that errors report AmalgamUI's file and line. AmalgamUI handles
    //       aborting, if necessary.
    AUI::Core::setLogCallback([](const AUI::LogMessage& message) {
        switch (message.level) {
            case AUI::LogMessage::Level::Info: {
                Log::info("%s", message.text.c_str());
                break;
            }
            case AUI::LogMessage::Level::Warning: {
                Log::warn("%s", message.text.c_str());
                break;
            }
            case AUI::LogMessage::Level::Error: {
                Log::error(message.fileName, message.line, "%s",
                           message.text.c_str());
                break;
            }
        }
    });

    // Initialize the global timer.
    Timer::getGlobalTime();

    // Set fullscreen mode.
    unsigned int fullscreenMode{UserConfig::get().getFullscreenMode()};
    switch (fullscreenMode) {
        case 0: {
            SDLHelpers::setWindowFullscreen(sdlWindow.get(), 0);
            break;
        }
        case 1: {
            SDLHelpers::setWindowFullscreen(sdlWindow.get(),
                                            SDL_WINDOW_FULLSCREEN);
            break;
        }
        // Note: We removed real fullscreen because it was behaving weirdly and
        //       causing network timeouts, and having just windowed and
        //       borderless seems fine.
        default: {
            LOG_FATAL("Invalid fullscreen value: %d", fullscreenMode);
            break;
        }
    }

    // Enable delay reporting.
    simCaller.reportDelays(Simulation::SIM_DELAYED_TIME_S);

    // Set up our event filter.
    SDL_SetEventFilter(&Application::filterEvents, this);
}

void Application::start()
{
    // If any of the extensions aren't registered, exit early.
    if (!messageProcessorExtension || !rendererExtension || !simulationExtension
        || !userInterfaceExtension) {
        LOG_FATAL("All extensions must be registered before calling start()");
    }

    // Start the network thread.
    network.start();

    // Prime the timers so they don't start at 0.
    callerGroup.initTimers();

    while (!exitRequested) {
        callerGroup.recordIteration();
        runIteration();
        callerGroup.waitForNextCall();
    }
}

bool Application::handleOSEvent(SDL_Event& event)
{
    switch (event.type) {
        case SDL_EVENT_QUIT: {
            exitRequested = true;
            return true;
        }
    }

    return false;
}

void Application::dispatchOSEvents()
{
    // Dispatch all waiting SDL events.
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        // Pass the event to each handler in order, stopping if it returns as
        // handled.
        for (OSEventHandler* handler : eventHandlers) {
            if (handler->handleOSEvent(event)) {
                break;
            }
        }
    }
}

bool Application::filterEvents(void*, SDL_Event*)
{
    // Application* app{static_cast<Application*>(userData)};

    // Currently no events that we care to filter.
    //
    // switch (event->type) {
    // }

    return true;
}

void Application::runIteration()
{
    // Let the simulation process an iteration if it needs to.
    simCaller.update();

    // Process account and chat events before the UI observes session state.
    // Note: Chat must be after account, since it follows the login state.
    accountSession.tick();
    chatSession.tick();

    // Let the UI widgets tick if they need to.
    uiCaller.update();

    // Send a heartbeat if necessary.
    networkCaller.update();

    // Let the renderer render if it needs to.
    rendererCaller.update();

    // If we have enough time, dispatch events.
    if (callerGroup.enoughTimeTillNextCall(DISPATCH_MINIMUM_TIME_S)) {
        dispatchOSEvents();
    }
}

} // End namespace Client
} // End namespace AM
