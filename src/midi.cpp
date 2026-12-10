/**
 * @file midi.cpp
 * @brief Implementation of MidiMessage encoding, MidiUart and MidiUsb.
 */
#include "midi.h"

namespace
{
    using midi_detail::classify;
    using midi_detail::MessageClass;

    constexpr uint8_t kChannelMask = 0x0F;
    constexpr uint8_t kStatusNibbleShift = 4;
    constexpr uint8_t kPitchBendShift = 7;
    constexpr int16_t kPitchBendCentre = 8192;
    constexpr uint8_t kRealtimeCodeIndex = 0x0F;

    constexpr size_t kLengthRealtime = 1;
    constexpr size_t kLengthTwoBytes = 2;
    constexpr size_t kLengthThreeBytes = 3;

    constexpr uint32_t kUartBaudRate = 31250;
    constexpr size_t kUsbPacketLength = 4;

    uint8_t statusByte(MidiMessageType type)
    {
        switch (type)
        {
        case MidiMessageType::NoteOff:
            return 0x80;
        case MidiMessageType::NoteOn:
            return 0x90;
        case MidiMessageType::PolyAftertouch:
            return 0xA0;
        case MidiMessageType::ControlChange:
            return 0xB0;
        case MidiMessageType::ProgramChange:
            return 0xC0;
        case MidiMessageType::ChannelAftertouch:
            return 0xD0;
        case MidiMessageType::PitchBend:
            return 0xE0;
        case MidiMessageType::Clock:
            return 0xF8;
        case MidiMessageType::Start:
            return 0xFA;
        case MidiMessageType::Continue:
            return 0xFB;
        case MidiMessageType::Stop:
            return 0xFC;
        case MidiMessageType::ActiveSensing:
            return 0xFE;
        case MidiMessageType::SystemReset:
            return 0xFF;
        case MidiMessageType::None:
            break;
        }
        return 0;
    }

    /** Encodes and maps failure to a transport status. */
    MidiResult encodeForTransport(const MidiMessage &message, uint8_t *bytes, size_t capacity, size_t &length)
    {
        if (!message.isValid())
        {
            return MidiResult::InvalidMessage;
        }
        return message.encode(bytes, capacity, length) ? MidiResult::Ok : MidiResult::BufferTooSmall;
    }
} // namespace

int16_t MidiMessage::pitchBendValue() const
{
    const int16_t raw = static_cast<int16_t>((static_cast<uint16_t>(secondData_) << kPitchBendShift) | firstData_);
    return static_cast<int16_t>(raw - kPitchBendCentre);
}

size_t MidiMessage::length() const
{
    if (!isValid())
    {
        return 0;
    }
    switch (classify(type_))
    {
    case MessageClass::ChannelTwoData:
        return kLengthThreeBytes;
    case MessageClass::ChannelOneData:
        return kLengthTwoBytes;
    case MessageClass::Realtime:
        return kLengthRealtime;
    case MessageClass::Invalid:
        break;
    }
    return 0;
}

uint8_t MidiMessage::usbCodeIndex() const
{
    if (!isValid())
    {
        return 0;
    }
    switch (classify(type_))
    {
    case MessageClass::ChannelTwoData:
    case MessageClass::ChannelOneData:
        return static_cast<uint8_t>(statusByte(type_) >> kStatusNibbleShift);
    case MessageClass::Realtime:
        return kRealtimeCodeIndex;
    case MessageClass::Invalid:
        break;
    }
    return 0;
}

bool MidiMessage::encode(uint8_t *buffer, size_t capacity, size_t &encodedLength) const
{
    if (!isValid())
    {
        return false;
    }
    const size_t needed = length();
    if (buffer == nullptr || capacity < needed)
    {
        return false;
    }
    const uint8_t status = statusByte(type_);
    buffer[0] = (classify(type_) == MessageClass::Realtime) ? status
                                                            : static_cast<uint8_t>(status | (channel_ & kChannelMask));
    if (needed > 1)
    {
        buffer[1] = firstData_;
    }
    if (needed > kLengthTwoBytes)
    {
        buffer[2] = secondData_;
    }
    encodedLength = needed;
    return true;
}

MidiUart::MidiUart(HardwareSerial &serialPort) : serialPort_(serialPort) {}

MidiResult MidiUart::begin()
{
    serialPort_.begin(kUartBaudRate);
    started_ = true;
    return MidiResult::Ok;
}

bool MidiUart::isReady() const
{
    return started_;
}

MidiResult MidiUart::send(const MidiMessage &message)
{
    if (!started_)
    {
        return MidiResult::NotReady;
    }
    uint8_t bytes[midi_limits::kMaximumMessageLength] = {};
    size_t length = 0;
    const MidiResult encoded = encodeForTransport(message, bytes, sizeof(bytes), length);
    if (encoded != MidiResult::Ok)
    {
        return encoded;
    }

    // Check space first so the write cannot block.
    const int available = serialPort_.availableForWrite();
    if (available < 0 || static_cast<size_t>(available) < length)
    {
        return MidiResult::TransmitBufferFull;
    }
    return (serialPort_.write(bytes, length) == length) ? MidiResult::Ok : MidiResult::TransmitBufferFull;
}

void MidiUart::update()
{
    while (started_ && serialPort_.available() > 0)
    {
        serialPort_.read();
    }
}

MidiUsb::MidiUsb(const char *productName, const char *manufacturerName)
    : productName_(productName), manufacturerName_(manufacturerName), usbMidi_()
{
}

MidiResult MidiUsb::begin()
{
    // Descriptor strings must be set before the host enumerates the device.
    if (productName_ != nullptr)
    {
        TinyUSBDevice.setProductDescriptor(productName_);
    }
    if (manufacturerName_ != nullptr)
    {
        TinyUSBDevice.setManufacturerDescriptor(manufacturerName_);
    }
    if (!usbMidi_.begin())
    {
        return MidiResult::BeginFailed;
    }
    started_ = true;
    return MidiResult::Ok;
}

bool MidiUsb::isReady() const
{
    return started_ && TinyUSBDevice.mounted();
}

MidiResult MidiUsb::send(const MidiMessage &message)
{
    if (!isReady())
    {
        return MidiResult::NotReady;
    }
    uint8_t bytes[midi_limits::kMaximumMessageLength] = {};
    size_t length = 0;
    const MidiResult encoded = encodeForTransport(message, bytes, sizeof(bytes), length);
    if (encoded != MidiResult::Ok)
    {
        return encoded;
    }

    // Byte 0: cable number 0 (high nibble) and code index number (low nibble).
    const uint8_t packet[kUsbPacketLength] = {message.usbCodeIndex(), bytes[0], bytes[1], bytes[2]};
    return usbMidi_.writePacket(packet) ? MidiResult::Ok : MidiResult::TransmitBufferFull;
}

void MidiUsb::update()
{
    uint8_t packet[kUsbPacketLength];
    if (started_)
    {
        while (usbMidi_.readPacket(packet))
        {
        }
    }
}
