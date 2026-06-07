#include <exception>
#include <iostream>
#include <string>

#include "gateway_controller.hpp"

namespace {

void printUsage(const char *program)
{
    std::cerr << "usage: " << program
              << " [--config path] [--recipe path] [--fault path] [--log path]"
              << " [--secs-port port] [--host-controlled]\n";
}

} // namespace

int main(int argc, char **argv)
{
    ecd::GatewayOptions options;

    for (int index = 1; index < argc; ++index) {
        const std::string arg = argv[index];
        auto requireValue = [&](const std::string &name) -> std::string {
            if (index + 1 >= argc) {
                throw std::runtime_error("missing value for " + name);
            }
            return argv[++index];
        };

        if (arg == "--config") {
            options.configPath = requireValue(arg);
        } else if (arg == "--recipe") {
            options.recipePath = requireValue(arg);
        } else if (arg == "--fault") {
            options.faultPath = requireValue(arg);
        } else if (arg == "--log") {
            options.logPath = requireValue(arg);
        } else if (arg == "--secs-port") {
            options.secsPort = static_cast<uint16_t>(std::stoul(requireValue(arg)));
        } else if (arg == "--host-controlled") {
            options.hostControlled = true;
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else {
            printUsage(argv[0]);
            return 2;
        }
    }

    try {
        ecd::GatewayController controller(options);
        return controller.run();
    } catch (const std::exception &error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
