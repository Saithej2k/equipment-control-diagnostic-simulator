#include "secs_item.hpp"

#include <stdexcept>
#include <utility>

namespace ecd {
namespace {

void appendU16(std::vector<uint8_t> &out, uint16_t value)
{
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xffu));
    out.push_back(static_cast<uint8_t>(value & 0xffu));
}

void appendU32(std::vector<uint8_t> &out, uint32_t value)
{
    out.push_back(static_cast<uint8_t>((value >> 24) & 0xffu));
    out.push_back(static_cast<uint8_t>((value >> 16) & 0xffu));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xffu));
    out.push_back(static_cast<uint8_t>(value & 0xffu));
}

uint32_t readUnsigned(const std::vector<uint8_t> &bytes, size_t offset, size_t width)
{
    uint32_t value = 0;
    for (size_t index = 0; index < width; ++index) {
        value = (value << 8u) | bytes.at(offset + index);
    }
    return value;
}

void appendHeader(std::vector<uint8_t> &out, SecsFormat format, size_t length)
{
    out.push_back(static_cast<uint8_t>(format) | 0x01u);
    if (length > 255) {
        throw std::runtime_error("SECS item length exceeds one-byte encoder limit");
    }
    out.push_back(static_cast<uint8_t>(length));
}

std::vector<uint8_t> encodePayload(const SecsItem &item)
{
    std::vector<uint8_t> payload;
    switch (item.format()) {
    case SecsFormat::List:
        for (const auto &child : item.children()) {
            auto encoded = encodeSecsItem(child);
            payload.insert(payload.end(), encoded.begin(), encoded.end());
        }
        break;
    case SecsFormat::Ascii:
        payload.assign(item.text().begin(), item.text().end());
        break;
    case SecsFormat::Binary:
    case SecsFormat::Boolean:
        payload = item.bytes();
        break;
    case SecsFormat::U1:
        for (const auto value : item.unsignedValues()) {
            payload.push_back(static_cast<uint8_t>(value & 0xffu));
        }
        break;
    case SecsFormat::U2:
        for (const auto value : item.unsignedValues()) {
            appendU16(payload, static_cast<uint16_t>(value));
        }
        break;
    case SecsFormat::U4:
        for (const auto value : item.unsignedValues()) {
            appendU32(payload, value);
        }
        break;
    case SecsFormat::I4:
        for (const auto value : item.signedValues()) {
            appendU32(payload, static_cast<uint32_t>(value));
        }
        break;
    default:
        throw std::runtime_error("unsupported SECS item format");
    }
    return payload;
}

SecsItem decodeAt(const std::vector<uint8_t> &bytes, size_t &offset)
{
    if (offset + 2 > bytes.size()) {
        throw std::runtime_error("truncated SECS item");
    }

    const uint8_t formatByte = bytes[offset++];
    const uint8_t lengthBytes = formatByte & 0x03u;
    const auto format = static_cast<SecsFormat>(formatByte & 0xFCu);
    if (lengthBytes == 0 || lengthBytes > 3 || offset + lengthBytes > bytes.size()) {
        throw std::runtime_error("invalid SECS item length field");
    }

    size_t length = 0;
    for (uint8_t index = 0; index < lengthBytes; ++index) {
        length = (length << 8u) | bytes[offset++];
    }

    if (offset + length > bytes.size()) {
        throw std::runtime_error("SECS item payload exceeds message size");
    }

    if (format == SecsFormat::List) {
        std::vector<SecsItem> children;
        const size_t end = offset + length;
        while (offset < end) {
            children.push_back(decodeAt(bytes, offset));
        }
        return SecsItem::list(std::move(children));
    }

    if (format == SecsFormat::Ascii) {
        std::string text(bytes.begin() + static_cast<std::ptrdiff_t>(offset), bytes.begin() + static_cast<std::ptrdiff_t>(offset + length));
        offset += length;
        return SecsItem::ascii(std::move(text));
    }

    if (format == SecsFormat::Binary || format == SecsFormat::Boolean) {
        std::vector<uint8_t> payload(bytes.begin() + static_cast<std::ptrdiff_t>(offset), bytes.begin() + static_cast<std::ptrdiff_t>(offset + length));
        offset += length;
        return SecsItem::binary(std::move(payload));
    }

    std::vector<uint32_t> values;
    size_t width = 1;
    if (format == SecsFormat::U2) {
        width = 2;
    } else if (format == SecsFormat::U4 || format == SecsFormat::I4) {
        width = 4;
    } else if (format != SecsFormat::U1) {
        throw std::runtime_error("unsupported SECS decode format");
    }

    if (length % width != 0) {
        throw std::runtime_error("numeric SECS item has uneven payload width");
    }

    for (size_t cursor = 0; cursor < length; cursor += width) {
        values.push_back(readUnsigned(bytes, offset + cursor, width));
    }
    offset += length;

    if (format == SecsFormat::U1 && values.size() == 1) {
        return SecsItem::u1(static_cast<uint8_t>(values.front()));
    }
    if (format == SecsFormat::U2 && values.size() == 1) {
        return SecsItem::u2(static_cast<uint16_t>(values.front()));
    }
    if (format == SecsFormat::U4 && values.size() == 1) {
        return SecsItem::u4(values.front());
    }

    return SecsItem::unsignedList(format, std::move(values));
}

} // namespace

SecsItem::SecsItem(SecsFormat format)
    : format_(format)
{
}

SecsItem SecsItem::list(std::vector<SecsItem> children)
{
    SecsItem item(SecsFormat::List);
    item.children_ = std::move(children);
    return item;
}

SecsItem SecsItem::ascii(std::string value)
{
    SecsItem item(SecsFormat::Ascii);
    item.text_ = std::move(value);
    return item;
}

SecsItem SecsItem::binary(std::vector<uint8_t> value)
{
    SecsItem item(SecsFormat::Binary);
    item.bytes_ = std::move(value);
    return item;
}

SecsItem SecsItem::u1(uint8_t value)
{
    SecsItem item(SecsFormat::U1);
    item.unsignedValues_.push_back(value);
    return item;
}

SecsItem SecsItem::u2(uint16_t value)
{
    SecsItem item(SecsFormat::U2);
    item.unsignedValues_.push_back(value);
    return item;
}

SecsItem SecsItem::u4(uint32_t value)
{
    SecsItem item(SecsFormat::U4);
    item.unsignedValues_.push_back(value);
    return item;
}

SecsItem SecsItem::i4(int32_t value)
{
    SecsItem item(SecsFormat::I4);
    item.signedValues_.push_back(value);
    return item;
}

SecsItem SecsItem::unsignedList(SecsFormat format, std::vector<uint32_t> values)
{
    if (format != SecsFormat::U1 && format != SecsFormat::U2 && format != SecsFormat::U4) {
        throw std::runtime_error("unsigned list requires U1, U2, or U4 format");
    }

    SecsItem item(format);
    item.unsignedValues_ = std::move(values);
    return item;
}

SecsFormat SecsItem::format() const
{
    return format_;
}

const std::vector<SecsItem> &SecsItem::children() const
{
    return children_;
}

const std::string &SecsItem::text() const
{
    return text_;
}

const std::vector<uint8_t> &SecsItem::bytes() const
{
    return bytes_;
}

const std::vector<uint32_t> &SecsItem::unsignedValues() const
{
    return unsignedValues_;
}

const std::vector<int32_t> &SecsItem::signedValues() const
{
    return signedValues_;
}

std::vector<uint8_t> encodeSecsItem(const SecsItem &item)
{
    std::vector<uint8_t> out;
    auto payload = encodePayload(item);
    appendHeader(out, item.format(), payload.size());
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

SecsItem decodeSecsItem(const std::vector<uint8_t> &bytes)
{
    size_t offset = 0;
    auto item = decodeAt(bytes, offset);
    if (offset != bytes.size()) {
        throw std::runtime_error("trailing bytes after SECS item");
    }
    return item;
}

} // namespace ecd
