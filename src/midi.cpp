/**
 * @file midi.cpp
 * @brief Implementation of MidiMessage, MidiUart and MidiUsb.
 */
#include "midi.h"

namespace
{
constexpr uint8_t kChannelMask = 0x0F;
constexpr uint8_t kStatusNibbleShift = 4;
constexpr uint8_t kPitchBendShift = 7;
constexpr int16_t kPitchBendCentre = 8192;
constexpr uint8_t kRealtimeCodeIndex = 0x0F;
constexpr uint8_t kRealtimeChannel = 0;

constexpr size_t kLengthRealtime = 1;
constexpr size_t kLengthTwoBytes = 2;
constexpr size_t kLengthThreeBytes = 3;

constexpr uint32_t kUartBaudRate = 31250;
constexpr size_t kUsbPacketLength = 4;

enum class MessageClass : uint8_t
{
    Invalid,
    ChannelTwoData,
    ChannelOneData,
    Realtime,
};

MessageClass classify(MidiMessageType type)
{
    switch (type)
    {
        case MidiMessageType::NoteOff:
        case MidiMessageType::NoteOn:
        case MidiMessageType::PolyAftertouch:
        case MidiMessageType::ControlChange:
        case MidiMessageType::PitchBend:
            return MessageClass::ChannelTwoData;
        case MidiMessageType::ProgramChange:
        case MidiMessageType::ChannelAftertouch:
            return MessageClass::ChannelOneData;
        case MidiMessageType::Clock:
        case MidiMessageType::Start:
        case MidiMessageType::Continue:
        case MidiMessageType::Stop:
        case MidiMessageType::ActiveSensing:
        case MidiMessageType::SystemReset:
            return MessageClass::Realtime;
        case MidiMessageType::None:
            break;
    }
    return MessageClass::Invalid;
}

uint8_t statusByte(MidiMessageType type)
{
    switch (type)
    {
        case MidiMessageType::NoteOff: return 0x80;
        case MidiMessageType::NoteOn: return 0x90;
        case MidiMessageType::PolyAftertouch: return 0xA0;
        case MidiMessageType::ControlChange: return 0xB0;
        case MidiMessageType::ProgramChange: return 0xC0;
        case MidiMessageType::ChannelAftertouch: return 0xD0;
        case MidiMessageType::PitchBend: return 0xE0;
        case MidiMessageType::Clock: return 0xF8;
        case MidiMessageType::Start: return 0xFA;
        case MidiMessageType::Continue: return 0xFB;
        case MidiMessageType::Stop: return 0xFC;
        case MidiMessageType::ActiveSensing: return 0xFE;
        case MidiMessageType::SystemReset: return 0xFF;
        case MidiMessageType::None: break;
    }
    return 0;
}
}  // namespace

MidiMessage::MidiMessage(MidiMessageType type, uint8_t channel, uint8_t firstData, uint8_t secondData)
{
    const MessageClass messageClass = classify(type);
    if (messageClass == MessageClass::Invalid)
    {
        return;
    }

    const bool hasChannel = messageClass != MessageClass::Realtime;
    if (hasChannel && channel > midi_limits::kMaximumChannel)
    {
        status_ = MidiResult::InvalidChannel;
        return;
    }

    const bool usesFirst = messageClass != MessageClass::Realtime;
    const bool usesSecond = messageClass == MessageClass::ChannelTwoData;
    if ((usesFirst && firstData > midi_limits::kMaximumDataValue) ||
        (usesSecond && secondData > midi_limits::kMaximumDataValue))
    {
        status_ = MidiResult::InvalidDataValue;
        return;
    }

    type_ = type;
    status_ = MidiResult::Ok;
    channel_ = hasChannel ? channel : 0;
    firstData_ = usesFirst ? firstData : 0;
    secondData_ = usesSecond ? secondData : 0;
}

MidiMessage::MidiMessage(MidiResult failure) : status_(failure) {}

MidiMessage MidiMessage::noteOff(uint8_t channel, uint8_t note, uint8_t velocity)
{
    return MidiMessage(MidiMessageType::NoteOff, channel, note, velocity);
}

MidiMessage MidiMessage::noteOn(uint8_t channel, uint8_t note, uint8_t velocity)
{
    return MidiMessage(MidiMessageType::NoteOn, channel, note, velocity);
}

MidiMessage MidiMessage::polyAftertouch(uint8_t channel, uint8_t note, uint8_t pressure)
{
    return MidiMessage(MidiMessageType::PolyAftertouch, channel, note, pressure);
}

MidiMessage MidiMessage::controlChange(uint8_t channel, uint8_t controller, uint8_t value)
{
    return MidiMessage(MidiMessageType::ControlChange, channel, controller, value);
}

MidiMessage MidiMessage::programChange(uint8_t channel, uint8_t program)
{
    return MidiMessage(MidiMessageType::ProgramChange, channel, program);
}

MidiMessage MidiMessage::channelAftertouch(uint8_t channel, uint8_t pressure)
{
    return MidiMessage(MidiMessageType::ChannelAftertouch, channel, pressure);
}

MidiMessage MidiMessage::pitchBend(uint8_t channel, int16_t value)
{
    if (channel > midi_limits::kMaximumChannel)
    {
        return MidiMessage(MidiResult::InvalidChannel);
    }
    if (value < midi_limits::kPitchBendMinimum || value > midi_limits::kPitchBendMaximum)
    {
        return MidiMessage(MidiResult::InvalidDataValue);
    }
    const uint16_t raw = static_cast<uint16_t>(value + kPitchBendCentre);
    const uint8_t leastSignificant = static_cast<uint8_t>(raw & midi_limits::kMaximumDataValue);
    const uint8_t mostSignificant = static_cast<uint8_t>(raw >> kPitchBendShift);
    return MidiMessage(MidiMessageType::PitchBend, channel, leastSignificant, mostSignificant);
}

MidiMessage MidiMessage::clock()
{
    return MidiMessage(MidiMessageType::Clock, kRealtimeChannel);
}

MidiMessage MidiMessage::start()
{
    return MidiMessage(MidiMessageType::Start, kRealtimeChannel);
}

MidiMessage MidiMessage::continuePlayback()
{
    return MidiMessage(MidiMessageType::Continue, kRealtimeChannel);
}

MidiMessage MidiMessage::stop()
{
    return MidiMessage(MidiMessageType::Stop, kRealtimeChannel);
}

MidiMessage MidiMessage::activeSensing()
{
    return MidiMessage(MidiMessageType::ActiveSensing, kRealtimeChannel);
}

MidiMessage MidiMessage::systemReset()
{
    return MidiMessage(MidiMessageType::SystemReset, kRealtimeChannel);
}

int16_t MidiMessage::pitchBendValue() const
{
    const int16_t raw = static_cast<int16_t>((static_cast<uint16_t>(secondData_) << kPitchBendShift) | firstData_);
    return static_cast<int16_t>(raw - kPitchBendCentre);
}

size_t MidiMessage::length() const
{
    switch (classify(type_))
    {
        case MessageClass::ChannelTwoData: return kLengthThreeBytes;
        case MessageClass::ChannelOneData: return kLengthTwoBytes;
        case MessageClass::Realtime: return kLengthRealtime;
        case MessageClass::Invalid: break;
    }
    return 0;
}

uint8_t MidiMessage::usbCodeIndex() const
{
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

MidiResult MidiMessage::encode(uint8_t* buffer, size_t capacity, size_t& encodedLength) const
{
    if (!isValid())
    {
        return MidiResult::InvalidMessage;
    }
    const size_t needed = length();
    if (buffer == nullptr || capacity < needed)
    {
        return MidiResult::BufferTooSmall;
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
    return MidiResult::Ok;
}

MidiUart::MidiUart(HardwareSerial& serialPort) : serialPort_(serialPort) {}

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

MidiResult MidiUart::send(const MidiMessage& message)
{
    if (!started_)
    {
        return MidiResult::NotReady;
    }
    uint8_t bytes[midi_limits::kMaximumMessageLength] = {};
    size_t length = 0;
    const MidiResult encoded = message.encode(bytes, sizeof(bytes), length);
    if (encoded != MidiResult::Ok)
    {
        return message.isValid() ? encoded : message.status();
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

MidiUsb::MidiUsb(const char* productName, const char* manufacturerName)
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

MidiResult MidiUsb::send(const MidiMessage& message)
{
    if (!isReady())
    {
        return MidiResult::NotReady;
    }
    uint8_t bytes[midi_limits::kMaximumMessageLength] = {};
    size_t length = 0;
    const MidiResult encoded = message.encode(bytes, sizeof(bytes), length);
    if (encoded != MidiResult::Ok)
    {
        return message.isValid() ? encoded : message.status();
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
