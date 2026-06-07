#include "gem_service.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cctype>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <utility>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace ecd {
namespace {

constexpr uint8_t hsmsData = 0;
constexpr uint8_t hsmsSelectReq = 1;
constexpr uint8_t hsmsSelectRsp = 2;
constexpr uint8_t hsmsLinktestReq = 5;
constexpr uint8_t hsmsLinktestRsp = 6;
constexpr uint8_t hsmsSeparateReq = 9;

constexpr uint32_t svidChamberPressure = 101;
constexpr uint32_t svidFlowSetpoint = 102;
constexpr uint32_t svidGeneratorForwardPower = 103;
constexpr uint32_t svidLoopState = 104;

bool readExact(int socket, uint8_t *buffer, size_t length)
{
    size_t offset = 0;
    while (offset < length) {
        const ssize_t count = ::recv(socket, buffer + offset, length - offset, 0);
        if (count <= 0) {
            return false;
        }
        offset += static_cast<size_t>(count);
    }
    return true;
}

void appendU32(std::vector<uint8_t> &out, uint32_t value)
{
    out.push_back(static_cast<uint8_t>((value >> 24) & 0xffu));
    out.push_back(static_cast<uint8_t>((value >> 16) & 0xffu));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xffu));
    out.push_back(static_cast<uint8_t>(value & 0xffu));
}

uint32_t readU32(const uint8_t *bytes)
{
    return (static_cast<uint32_t>(bytes[0]) << 24u)
        | (static_cast<uint32_t>(bytes[1]) << 16u)
        | (static_cast<uint32_t>(bytes[2]) << 8u)
        | static_cast<uint32_t>(bytes[3]);
}

std::vector<uint32_t> requestedSvids(const SecsItem &request)
{
    if (request.format() == SecsFormat::List) {
        if (request.children().empty()) {
            return {svidChamberPressure, svidFlowSetpoint, svidGeneratorForwardPower, svidLoopState};
        }
        std::vector<uint32_t> values;
        for (const auto &child : request.children()) {
            const auto childValues = requestedSvids(child);
            values.insert(values.end(), childValues.begin(), childValues.end());
        }
        return values;
    }

    if (!request.unsignedValues().empty()) {
        return request.unsignedValues();
    }

    return {svidChamberPressure, svidFlowSetpoint, svidGeneratorForwardPower, svidLoopState};
}

std::string upper(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
}

} // namespace

GemService::GemService(uint16_t port, BoundedCommandQueue &commands)
    : port_(port),
      commands_(commands)
{
}

GemService::~GemService()
{
    stop();
}

void GemService::start()
{
    if (running_.exchange(true)) {
        return;
    }
    serverThread_ = std::thread(&GemService::serverLoop, this);
}

void GemService::stop()
{
    if (!running_.exchange(false)) {
        return;
    }

    if (serverSocket_ >= 0) {
        ::shutdown(serverSocket_, SHUT_RDWR);
        ::close(serverSocket_);
        serverSocket_ = -1;
    }

    {
        std::lock_guard lock(clientMutex_);
        if (clientSocket_ >= 0) {
            ::shutdown(clientSocket_, SHUT_RDWR);
            ::close(clientSocket_);
            clientSocket_ = -1;
        }
    }

    if (serverThread_.joinable()) {
        serverThread_.join();
    }
}

void GemService::updateSnapshot(const EquipmentSnapshot &snapshot)
{
    std::lock_guard lock(snapshotMutex_);
    snapshot_ = snapshot;
}

ControlState GemService::controlState() const
{
    return controlState_.load();
}

void GemService::publishEvent(uint32_t ceid, const std::string &text)
{
    std::lock_guard lock(clientMutex_);
    if (clientSocket_ < 0) {
        return;
    }

    auto payload = SecsItem::list({
        SecsItem::u4(nextSystemBytes()),
        SecsItem::u4(ceid),
        SecsItem::list({
            SecsItem::list({
                SecsItem::u4(ceid),
                SecsItem::list({SecsItem::ascii(text)})
            })
        })
    });
    sendData(clientSocket_, 0xffff, 6, 11, true, nextSystemBytes(), payload);
}

void GemService::publishAlarm(uint32_t alarmId, const std::string &text)
{
    std::lock_guard lock(clientMutex_);
    if (clientSocket_ < 0) {
        return;
    }

    auto payload = SecsItem::list({
        SecsItem::binary({0x80}),
        SecsItem::u4(alarmId),
        SecsItem::ascii(text)
    });
    sendData(clientSocket_, 0xffff, 5, 1, true, nextSystemBytes(), payload);
}

void GemService::serverLoop()
{
    serverSocket_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket_ < 0) {
        return;
    }

    int enabled = 1;
    ::setsockopt(serverSocket_, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port_);

    if (::bind(serverSocket_, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0) {
        return;
    }

    if (::listen(serverSocket_, 1) < 0) {
        return;
    }

    while (running_) {
        sockaddr_in clientAddress{};
        socklen_t length = sizeof(clientAddress);
        const int socket = ::accept(serverSocket_, reinterpret_cast<sockaddr *>(&clientAddress), &length);
        if (socket < 0) {
            continue;
        }

        {
            std::lock_guard lock(clientMutex_);
            clientSocket_ = socket;
        }
        handleClient(socket);
        {
            std::lock_guard lock(clientMutex_);
            if (clientSocket_ == socket) {
                clientSocket_ = -1;
            }
        }
        ::close(socket);
    }
}

void GemService::handleClient(int socket)
{
    while (running_) {
        HsmsMessage message;
        if (!readMessage(socket, message)) {
            return;
        }
        handleMessage(socket, message);
        if (message.stype == hsmsSeparateReq) {
            return;
        }
    }
}

bool GemService::readMessage(int socket, HsmsMessage &message)
{
    std::array<uint8_t, 4> prefix{};
    if (!readExact(socket, prefix.data(), prefix.size())) {
        return false;
    }

    const uint32_t length = readU32(prefix.data());
    if (length < 10 || length > 1024 * 1024) {
        return false;
    }

    std::vector<uint8_t> bytes(length);
    if (!readExact(socket, bytes.data(), bytes.size())) {
        return false;
    }

    message.sessionId = static_cast<uint16_t>((bytes[0] << 8u) | bytes[1]);
    message.wait = (bytes[2] & 0x80u) != 0;
    message.stream = static_cast<uint8_t>(bytes[2] & 0x7fu);
    message.function = bytes[3];
    message.ptype = bytes[4];
    message.stype = bytes[5];
    message.systemBytes = readU32(bytes.data() + 6);
    message.data.assign(bytes.begin() + 10, bytes.end());
    return true;
}

void GemService::handleMessage(int socket, const HsmsMessage &message)
{
    if (message.stype == hsmsSelectReq) {
        sendControl(socket, message.sessionId, hsmsSelectRsp, message.systemBytes, 0);
    } else if (message.stype == hsmsLinktestReq) {
        sendControl(socket, message.sessionId, hsmsLinktestRsp, message.systemBytes, 0);
    } else if (message.stype == hsmsData) {
        handleDataMessage(socket, message);
    }
}

void GemService::handleDataMessage(int socket, const HsmsMessage &message)
{
    SecsItem request = SecsItem::list({});
    if (!message.data.empty()) {
        request = decodeSecsItem(message.data);
    }

    SecsItem response = SecsItem::list({});
    uint8_t responseStream = message.stream;
    uint8_t responseFunction = static_cast<uint8_t>(message.function + 1u);

    if (message.stream == 1 && message.function == 1) {
        response = SecsItem::list({SecsItem::ascii("ECD-SIM"), SecsItem::ascii("1.0")});
    } else if (message.stream == 1 && message.function == 3) {
        response = handleS1F3(request);
    } else if (message.stream == 1 && message.function == 13) {
        controlState_.store(ControlState::Local);
        response = SecsItem::list({
            SecsItem::u1(0),
            SecsItem::list({SecsItem::ascii("ECD-SIM"), SecsItem::ascii("1.0")})
        });
    } else if (message.stream == 1 && message.function == 17) {
        controlState_.store(ControlState::Remote);
        response = SecsItem::u1(0);
    } else if (message.stream == 2 && message.function == 33) {
        response = SecsItem::u1(0);
    } else if (message.stream == 2 && message.function == 35) {
        response = SecsItem::u1(0);
    } else if (message.stream == 2 && message.function == 37) {
        response = SecsItem::u1(0);
    } else if (message.stream == 2 && message.function == 41) {
        response = handleS2F41(request);
    } else if (message.stream == 5 && message.function == 1) {
        response = SecsItem::u1(0);
    } else if (message.stream == 6 && message.function == 12) {
        return;
    } else {
        responseStream = 9;
        responseFunction = 7;
        response = SecsItem::ascii("unsupported stream/function");
    }

    sendData(socket, message.sessionId, responseStream, responseFunction, false, message.systemBytes, response);
}

void GemService::sendControl(int socket, uint16_t sessionId, uint8_t stype, uint32_t systemBytes, uint8_t status)
{
    HsmsMessage message;
    message.sessionId = sessionId;
    message.ptype = 0;
    message.stype = stype;
    message.function = status;
    message.systemBytes = systemBytes;
    sendRaw(socket, message);
}

void GemService::sendData(int socket, uint16_t sessionId, uint8_t stream, uint8_t function, bool wait, uint32_t systemBytes, const SecsItem &item)
{
    HsmsMessage message;
    message.sessionId = sessionId;
    message.stream = stream;
    message.function = function;
    message.wait = wait;
    message.ptype = 0;
    message.stype = hsmsData;
    message.systemBytes = systemBytes;
    message.data = encodeSecsItem(item);
    sendRaw(socket, message);
}

void GemService::sendRaw(int socket, const HsmsMessage &message)
{
    std::vector<uint8_t> out;
    appendU32(out, static_cast<uint32_t>(10 + message.data.size()));
    out.push_back(static_cast<uint8_t>((message.sessionId >> 8u) & 0xffu));
    out.push_back(static_cast<uint8_t>(message.sessionId & 0xffu));
    out.push_back(static_cast<uint8_t>((message.wait ? 0x80u : 0x00u) | (message.stream & 0x7fu)));
    out.push_back(message.function);
    out.push_back(message.ptype);
    out.push_back(message.stype);
    appendU32(out, message.systemBytes);
    out.insert(out.end(), message.data.begin(), message.data.end());
    (void)::send(socket, out.data(), out.size(), 0);
}

SecsItem GemService::handleS1F3(const SecsItem &request)
{
    std::vector<SecsItem> values;
    for (const auto svid : requestedSvids(request)) {
        values.push_back(statusValue(svid));
    }
    return SecsItem::list(std::move(values));
}

SecsItem GemService::handleS2F41(const SecsItem &request)
{
    uint8_t ack = 1;
    std::string command;
    std::string argument;

    if (request.format() == SecsFormat::List && !request.children().empty() && request.children().front().format() == SecsFormat::Ascii) {
        command = upper(request.children().front().text());
        if (request.children().size() > 1 && request.children()[1].format() == SecsFormat::List && !request.children()[1].children().empty()) {
            const auto &firstParameter = request.children()[1].children().front();
            if (firstParameter.format() == SecsFormat::List && firstParameter.children().size() >= 2 && firstParameter.children()[1].format() == SecsFormat::Ascii) {
                argument = firstParameter.children()[1].text();
            }
        }
    }

    GatewayCommand gatewayCommand;
    if (command == "START") {
        gatewayCommand.type = GatewayCommandType::Start;
        ack = 0;
    } else if (command == "STOP") {
        gatewayCommand.type = GatewayCommandType::Stop;
        ack = 0;
    } else if (command == "RECIPE_SELECT" || command == "RECIPE-SELECT") {
        gatewayCommand.type = GatewayCommandType::SelectRecipe;
        gatewayCommand.argument = argument;
        ack = 0;
    }

    if (ack == 0 && !commands_.tryPush(std::move(gatewayCommand))) {
        ack = 2;
    }

    return SecsItem::list({SecsItem::u1(ack), SecsItem::list({})});
}

SecsItem GemService::statusValue(uint32_t svid) const
{
    const auto snap = snapshot();
    switch (svid) {
    case svidChamberPressure:
        return SecsItem::u4(static_cast<uint32_t>(std::max(0.0, snap.chamberPressureKpa * 10.0)));
    case svidFlowSetpoint:
        return SecsItem::u4(static_cast<uint32_t>(std::max(0.0, snap.flowSetpointLpm * 100.0)));
    case svidGeneratorForwardPower:
        return SecsItem::u4(static_cast<uint32_t>(std::max(0.0, snap.generatorForwardPowerW)));
    case svidLoopState:
        return SecsItem::u4(loopPhaseCode(snap.phase));
    default:
        return SecsItem::u4(0);
    }
}

EquipmentSnapshot GemService::snapshot() const
{
    std::lock_guard lock(snapshotMutex_);
    return snapshot_;
}

uint32_t GemService::nextSystemBytes()
{
    return systemBytes_.fetch_add(1);
}

} // namespace ecd
