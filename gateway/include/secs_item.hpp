#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace ecd {

enum class SecsFormat : uint8_t {
    List = 0x00,
    Binary = 0x20,
    Boolean = 0x24,
    Ascii = 0x40,
    I1 = 0x64,
    I2 = 0x68,
    I4 = 0x70,
    U1 = 0xA4,
    U2 = 0xA8,
    U4 = 0xB0
};

class SecsItem {
public:
    static SecsItem list(std::vector<SecsItem> children);
    static SecsItem ascii(std::string value);
    static SecsItem binary(std::vector<uint8_t> value);
    static SecsItem u1(uint8_t value);
    static SecsItem u2(uint16_t value);
    static SecsItem u4(uint32_t value);
    static SecsItem i4(int32_t value);
    static SecsItem unsignedList(SecsFormat format, std::vector<uint32_t> values);

    SecsFormat format() const;
    const std::vector<SecsItem> &children() const;
    const std::string &text() const;
    const std::vector<uint8_t> &bytes() const;
    const std::vector<uint32_t> &unsignedValues() const;
    const std::vector<int32_t> &signedValues() const;

private:
    explicit SecsItem(SecsFormat format);

    SecsFormat format_;
    std::vector<SecsItem> children_;
    std::string text_;
    std::vector<uint8_t> bytes_;
    std::vector<uint32_t> unsignedValues_;
    std::vector<int32_t> signedValues_;
};

std::vector<uint8_t> encodeSecsItem(const SecsItem &item);
SecsItem decodeSecsItem(const std::vector<uint8_t> &bytes);

} // namespace ecd
