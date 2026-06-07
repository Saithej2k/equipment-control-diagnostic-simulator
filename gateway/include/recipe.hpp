#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ecd {

struct RecipeStep {
    std::string name;
    int durationTicks = 0;
    std::array<double, 8> setpoints{};
    uint16_t rfRampRateW = 80;
    uint8_t rfMode = 1;
};

struct Recipe {
    std::vector<RecipeStep> steps;
    int totalDurationTicks() const;
};

Recipe loadRecipe(const std::string &path);

} // namespace ecd
