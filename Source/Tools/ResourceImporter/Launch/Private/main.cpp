#include "Log.h"
#include "Application.h"
#include "AUI/Core.h"
#include <exception>
#include <SDL3/SDL_main.h>

using namespace AM;
using namespace AM::ResourceImporter;

// SDL needs this signature for main.
int main(int, char**)
try {
    // Set up file logging.
    Log::enableFileLogging("ResourceImporter.log");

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

    // Start the application (assumes control of the thread).
    Application app;
    app.start();

    return 0;
} catch (std::exception& e) {
    LOG_INFO("%s", e.what());
    return 1;
}
