#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ecd {

struct RecipeStep {
    std::string name;
    int durationTicks = 0;
    std::array<double, 7> setpoints{};
};

struct Recipe {
    std::vector<RecipeStep> steps;
    int totalDurationTicks() const;
};

Recipe loadRecipe(const std::string &path);

} // namespace ecd

