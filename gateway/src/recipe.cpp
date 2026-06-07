#include "recipe.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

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

std::vector<std::string> splitCsvLine(const std::string &line)
{
    std::vector<std::string> fields;
    std::stringstream stream(line);
    std::string field;
    while (std::getline(stream, field, ',')) {
        fields.push_back(trim(field));
    }
    return fields;
}

} // namespace

int Recipe::totalDurationTicks() const
{
    int total = 0;
    for (const auto &step : steps) {
        total += step.durationTicks;
    }
    return total;
}

Recipe loadRecipe(const std::string &path)
{
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("unable to open recipe: " + path);
    }

    Recipe recipe;
    std::string line;
    bool header = true;
    while (std::getline(input, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }

        if (header) {
            header = false;
            continue;
        }

        const auto fields = splitCsvLine(line);
        if (fields.size() != 10) {
            throw std::runtime_error("invalid recipe row: " + line);
        }

        RecipeStep step;
        step.name = fields[0];
        step.durationTicks = std::stoi(fields[1]);
        step.setpoints[ECD_NODE_AXIS] = std::stod(fields[2]);
        step.setpoints[ECD_NODE_SERVO] = std::stod(fields[3]);
        step.setpoints[ECD_NODE_PUMP] = std::stod(fields[4]);
        step.setpoints[ECD_NODE_FLOW] = std::stod(fields[5]);
        step.setpoints[ECD_NODE_PRESSURE] = std::stod(fields[6]);
        step.setpoints[ECD_NODE_TEMPERATURE] = std::stod(fields[7]);
        step.setpoints[ECD_NODE_RF_GENERATOR] = std::stod(fields[8]);
        step.rfRampRateW = static_cast<uint16_t>(std::stoul(fields[9]));
        step.rfMode = ECD_RF_MODE_DELIVERED;
        recipe.steps.push_back(step);
    }

    if (recipe.steps.empty()) {
        throw std::runtime_error("recipe has no steps: " + path);
    }

    return recipe;
}

} // namespace ecd
