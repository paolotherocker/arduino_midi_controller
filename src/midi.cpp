/**
 * @file midi.cpp
 * @brief Implementation of MidiMessage encoding, MidiParser, MidiUart and MidiUsb.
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

    constexpr uint8_t kStatusBit = 0x80;
    constexpr uint8_t kRealtimeStatusMinimum = 0xF8;
    constexpr uint8_t kSystemStatusMinimum = 0xF0;
    constexpr uint8_t kStatusNibbleMask = 0xF0;
    constexpr uint8_t kProgramChangeStatus = 0xC0;
    constexpr uint8_t kChannelAftertouchStatus = 0xD0;
    constexpr size_t kOneDataByte = 1;
    constexpr size_t kTwoDataBytes = 2;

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

    MidiMessageType channelType(uint8_t status)
    {
        switch (status & kStatusNibbleMask)
        {
        case 0x80:
            return MidiMessageType::NoteOff;
        case 0x90:
            return MidiMessageType::NoteOn;
        case 0xA0:
            return MidiMessageType::PolyAftertouch;
        case 0xB0:
            return MidiMessageType::ControlChange;
        case kProgramChangeStatus:
            return MidiMessageType::ProgramChange;
        case kChannelAftertouchStatus:
            return MidiMessageType::ChannelAftertouch;
        case 0xE0:
            return MidiMessageType::PitchBend;
        default:
            return MidiMessageType::None;
        }
    }

    MidiMessageType realtimeType(uint8_t status)
    {
        switch (status)
        {
        case 0xF8:
            return MidiMessageType::Clock;
        case 0xFA:
            return MidiMessageType::Start;
        case 0xFB:
            return MidiMessageType::Continue;
        case 0xFC:
            return MidiMessageType::Stop;
        case 0xFE:
            return MidiMessageType::ActiveSensing;
        case 0xFF:
            return MidiMessageType::SystemReset;
        default:
            return MidiMessageType::None;
        }
    }

    /** Payload bytes in a USB-MIDI packet, by code index number. */
    size_t usbPayloadLength(uint8_t codeIndex)
    {
        switch (codeIndex)
        {
        case 0x5:
        case 0xF:
            return 1;
        case 0x2:
        case 0x6:
        case 0xC:
        case 0xD:
            return 2;
        case 0x3:
        case 0x4:
        case 0x7:
        case 0x8:
        case 0x9:
        case 0xA:
        case 0xB:
        case 0xE:
            return 3;
        default:
            return 0;
        }
    }
} // namespace

bool MidiParser::feed(uint8_t byte, MidiMessage &message)
{
    if (byte >= kRealtimeStatusMinimum)
    {
        // Realtime bytes may appear inside other messages and leave their state untouched.
        const MidiMessageType type = realtimeType(byte);
        if (type == MidiMessageType::None)
        {
            return false;
        }
        message = MidiMessage(type, 0);
        return true;
    }
    if (byte >= kSystemStatusMinimum)
    {
        status_ = 0;
        dataCount_ = 0;
        return false;
    }
    if ((byte & kStatusBit) != 0)
    {
        status_ = byte;
        dataCount_ = 0;
        return false;
    }
    if (status_ == 0)
    {
        return false;
    }

    data_[dataCount_++] = byte;
    const uint8_t statusNibble = status_ & kStatusNibbleMask;
    const size_t needed =
        (statusNibble == kProgramChangeStatus || statusNibble == kChannelAftertouchStatus) ? kOneDataByte : kTwoDataBytes;
    if (dataCount_ < needed)
    {
        return false;
    }
    dataCount_ = 0;
    message = MidiMessage(channelType(status_), status_ & kChannelMask, data_[0], data_[1]);
    return true;
}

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

size_t MidiMessage::encode(uint8_t (&buffer)[midi_limits::kMaximumMessageLength]) const
{
    const size_t needed = length();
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
    return needed;
}

MidiUart::MidiUart(HardwareSerial &serialPort) : serialPort_(serialPort) {}

bool MidiUart::begin()
{
    serialPort_.begin(kUartBaudRate);
    started_ = true;
    return true;
}

bool MidiUart::isReady() const
{
    return started_;
}

bool MidiUart::send(const MidiMessage &message)
{
    uint8_t bytes[midi_limits::kMaximumMessageLength] = {};
    const size_t length = message.encode(bytes);

    // Check space first so the write cannot block.
    const int available = serialPort_.availableForWrite();
    if (available < 0 || static_cast<size_t>(available) < length)
    {
        return false;
    }
    return serialPort_.write(bytes, length) == length;
}

bool MidiUart::receive(MidiMessage &message)
{
    while (started_ && serialPort_.available() > 0)
    {
        const int received = serialPort_.read();
        if (received >= 0 && parser_.feed(static_cast<uint8_t>(received), message))
        {
            return true;
        }
    }
    return false;
}

MidiUsb::MidiUsb(const char *productName, const char *manufacturerName)
    : productName_(productName), manufacturerName_(manufacturerName), usbMidi_()
{
}

bool MidiUsb::begin()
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
        return false;
    }
    started_ = true;
    return true;
}

bool MidiUsb::isReady() const
{
    return started_ && TinyUSBDevice.mounted();
}

bool MidiUsb::send(const MidiMessage &message)
{
    uint8_t bytes[midi_limits::kMaximumMessageLength] = {};
    message.encode(bytes);

    // Byte 0: cable number 0 (high nibble) and code index number (low nibble).
    const uint8_t packet[kUsbPacketLength] = {message.usbCodeIndex(), bytes[0], bytes[1], bytes[2]};
    return usbMidi_.writePacket(packet);
}

bool MidiUsb::receive(MidiMessage &message)
{
    uint8_t packet[kUsbPacketLength];
    while (started_ && usbMidi_.readPacket(packet))
    {
        const size_t payloadLength = usbPayloadLength(packet[0] & kChannelMask);
        for (size_t index = 0; index < payloadLength; ++index)
        {
            if (parser_.feed(packet[index + 1], message))
            {
                return true;
            }
        }
    }
    return false;
}
