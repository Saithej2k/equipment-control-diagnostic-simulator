#include "config.hpp"

#include <fstream>
#include <stdexcept>
#include <string>

#include "can/can_ids.h"

namespace ecd {
namespace {

std::string trim(std::string value)
{
    const auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1);
}

void assign(BenchConfig &config, const std::string &key, const std::string &value)
{
    const double number = std::stod(value);
    if (key == "cycle_ms") {
        config.cycleMs = static_cast<int>(number);
    } else if (key == "command_timeout_ticks") {
        config.commandTimeoutTicks = static_cast<int>(number);
    } else if (key == "stale_measurement_ticks") {
        config.staleMeasurementTicks = static_cast<int>(number);
    } else if (key == "recovery_hold_ticks") {
        config.recoveryHoldTicks = static_cast<int>(number);
    } else if (key == "max_axis_mm") {
        config.maxAxisMm = number;
    } else if (key == "max_servo_deg") {
        config.maxServoDeg = number;
    } else if (key == "max_pump_rpm") {
        config.maxPumpRpm = number;
    } else if (key == "max_flow_lpm") {
        config.maxFlowLpm = number;
    } else if (key == "max_pressure_kpa") {
        config.maxPressureKpa = number;
    } else if (key == "max_temperature_c") {
        config.maxTemperatureC = number;
    } else if (key == "max_generator_power_w") {
        config.maxGeneratorPowerW = number;
    } else if (key == "rf_reflected_trip_w") {
        config.rfReflectedTripW = number;
    } else if (key == "rf_reflected_trip_ticks") {
        config.rfReflectedTripTicks = static_cast<int>(number);
    } else if (key == "rf_strike_timeout_ticks") {
        config.rfStrikeTimeoutTicks = static_cast<int>(number);
    } else if (key == "rf_over_temp_c") {
        config.rfOverTempC = number;
    }
}

} // namespace

BenchConfig loadBenchConfig(const std::string &path)
{
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("unable to open bench config: " + path);
    }

    BenchConfig config;
    std::string line;
    while (std::getline(input, line)) {
        const auto comment = line.find('#');
        if (comment != std::string::npos) {
            line = line.substr(0, comment);
        }

        line = trim(line);
        if (line.empty()) {
            continue;
        }

        const auto separator = line.find('=');
        if (separator == std::string::npos) {
            throw std::runtime_error("invalid config line: " + line);
        }

        assign(config, trim(line.substr(0, separator)), trim(line.substr(separator + 1)));
    }

    return config;
}

double limitForNode(const BenchConfig &config, uint8_t nodeId)
{
    switch (nodeId) {
    case ECD_NODE_AXIS:
        return config.maxAxisMm;
    case ECD_NODE_SERVO:
        return config.maxServoDeg;
    case ECD_NODE_PUMP:
        return config.maxPumpRpm;
    case ECD_NODE_FLOW:
        return config.maxFlowLpm;
    case ECD_NODE_PRESSURE:
        return config.maxPressureKpa;
    case ECD_NODE_TEMPERATURE:
        return config.maxTemperatureC;
    case ECD_NODE_RF_GENERATOR:
        return config.maxGeneratorPowerW;
    default:
        return 0.0;
    }
}

} // namespace ecd
