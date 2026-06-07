#include "fault_injector.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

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

uint32_t parseFrameId(const std::string &value)
{
    return static_cast<uint32_t>(std::stoul(value, nullptr, 0));
}

} // namespace

FaultInjector FaultInjector::load(const std::string &path)
{
    FaultInjector injector;
    if (!path.empty()) {
        injector.rules_ = loadFaultRules(path);
    }
    return injector;
}

bool FaultInjector::enabled() const
{
    return !rules_.empty();
}

std::vector<CanFrame> FaultInjector::transmit(int tick, CanFrame frame, const std::string &source, EventLogger &logger)
{
    for (const auto &rule : rules_) {
        if (rule.tick != tick || !matches(rule, frame)) {
            continue;
        }

        if (rule.action == "drop") {
            logger.log(
                tick,
                "fault_replay",
                "FAULT_INJECTED",
                "dropped " + source + " frame " + hexId(frame.id) + " " + rule.notes,
                frame.nodeId,
                frame.state,
                frame.id,
                "warn");
            return {};
        }

        if (rule.action == "delay") {
            delayed_.push_back(DelayedFrame{tick + static_cast<int>(rule.value), frame, rule.notes});
            logger.log(
                tick,
                "fault_replay",
                "FAULT_INJECTED",
                "delayed " + source + " frame " + hexId(frame.id) + " by " + std::to_string(static_cast<int>(rule.value)) + " ticks",
                frame.nodeId,
                frame.state,
                frame.id,
                "warn");
            return {};
        }

        if (rule.action == "corrupt") {
            frame.value += rule.value;
            frame.data[6] = static_cast<uint8_t>(frame.data[6] + 1u);
            logger.log(
                tick,
                "fault_replay",
                "FAULT_INJECTED",
                "corrupted " + source + " frame " + hexId(frame.id) + " " + rule.notes,
                frame.nodeId,
                frame.state,
                frame.id,
                "warn");
        }
    }

    return {frame};
}

std::vector<CanFrame> FaultInjector::release(int tick, EventLogger &logger)
{
    std::vector<CanFrame> ready;
    std::vector<DelayedFrame> pending;

    for (const auto &delayed : delayed_) {
        if (delayed.releaseTick <= tick) {
            logger.log(
                tick,
                "fault_replay",
                "DELAY_RELEASED",
                "released delayed frame " + hexId(delayed.frame.id) + " " + delayed.notes,
                delayed.frame.nodeId,
                delayed.frame.state,
                delayed.frame.id,
                "info");
            ready.push_back(delayed.frame);
        } else {
            pending.push_back(delayed);
        }
    }

    delayed_ = std::move(pending);
    return ready;
}

std::vector<FaultRule> FaultInjector::rulesAt(int tick, const std::string &action) const
{
    std::vector<FaultRule> found;
    for (const auto &rule : rules_) {
        if (rule.tick == tick && rule.action == action) {
            found.push_back(rule);
        }
    }
    return found;
}

bool FaultInjector::matches(const FaultRule &rule, const CanFrame &frame) const
{
    const bool frameMatches = rule.frameId == 0u || rule.frameId == frame.id;
    const bool nodeMatches = rule.nodeId == 0u || rule.nodeId == frame.nodeId;
    return frameMatches && nodeMatches;
}

std::vector<FaultRule> loadFaultRules(const std::string &path)
{
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("unable to open fault profile: " + path);
    }

    std::vector<FaultRule> rules;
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
        if (fields.size() < 5) {
            throw std::runtime_error("invalid fault rule: " + line);
        }

        FaultRule rule;
        rule.tick = std::stoi(fields[0]);
        rule.action = fields[1];
        rule.frameId = parseFrameId(fields[2]);
        rule.nodeId = static_cast<uint8_t>(std::stoi(fields[3]));
        rule.value = std::stod(fields[4]);
        if (fields.size() > 5) {
            rule.notes = fields[5];
        }
        rules.push_back(rule);
    }

    return rules;
}

} // namespace ecd
