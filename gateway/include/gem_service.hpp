#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "gateway_types.hpp"
#include "secs_item.hpp"

namespace ecd {

class GemService {
public:
    GemService(uint16_t port, BoundedCommandQueue &commands);
    ~GemService();

    void start();
    void stop();

    void updateSnapshot(const EquipmentSnapshot &snapshot);
    ControlState controlState() const;

    void publishEvent(uint32_t ceid, const std::string &text);
    void publishAlarm(uint32_t alarmId, const std::string &text);

private:
    struct HsmsMessage {
        uint16_t sessionId = 0xffff;
        uint8_t stream = 0;
        uint8_t function = 0;
        bool wait = false;
        uint8_t ptype = 0;
        uint8_t stype = 0;
        uint32_t systemBytes = 0;
        std::vector<uint8_t> data;
    };

    void serverLoop();
    void handleClient(int socket);
    bool readMessage(int socket, HsmsMessage &message);
    void handleMessage(int socket, const HsmsMessage &message);
    void handleDataMessage(int socket, const HsmsMessage &message);
    void sendControl(int socket, uint16_t sessionId, uint8_t stype, uint32_t systemBytes, uint8_t status = 0);
    void sendData(int socket, uint16_t sessionId, uint8_t stream, uint8_t function, bool wait, uint32_t systemBytes, const SecsItem &item);
    void sendRaw(int socket, const HsmsMessage &message);

    SecsItem handleS1F3(const SecsItem &request);
    SecsItem handleS2F41(const SecsItem &request);
    SecsItem statusValue(uint32_t svid) const;

    EquipmentSnapshot snapshot() const;
    uint32_t nextSystemBytes();

    uint16_t port_;
    BoundedCommandQueue &commands_;
    std::atomic<bool> running_{false};
    std::atomic<ControlState> controlState_{ControlState::Local};
    std::thread serverThread_;
    int serverSocket_ = -1;
    mutable std::mutex snapshotMutex_;
    EquipmentSnapshot snapshot_;
    mutable std::mutex clientMutex_;
    int clientSocket_ = -1;
    std::atomic<uint32_t> systemBytes_{1};
};

} // namespace ecd

