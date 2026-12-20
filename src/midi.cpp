/**
 * @file midi.cpp
 * @brief Implementation of MidiMessage encoding, MidiParser, MidiDeviceGroup, MidiUart, MidiUsb and MidiBluetooth.
 */
#include "midi.h"

#include <string.h>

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

MidiDeviceGroup::MidiDeviceGroup(MidiDevice *const *devices, size_t count) : devices_(devices), count_(count) {}

bool MidiDeviceGroup::begin()
{
    for (size_t index = 0; index < count_; ++index)
    {
        if (!devices_[index]->begin())
        {
            return false;
        }
    }
    return true;
}

bool MidiDeviceGroup::isReady() const
{
    for (size_t index = 0; index < count_; ++index)
    {
        if (devices_[index]->isReady())
        {
            return true;
        }
    }
    return false;
}

bool MidiDeviceGroup::send(const MidiMessage &message)
{
    bool anySent = false;
    bool allAccepted = true;
    for (size_t index = 0; index < count_; ++index)
    {
        if (!devices_[index]->isReady())
        {
            continue;
        }
        anySent = true;
        allAccepted = devices_[index]->send(message) && allAccepted;
    }
    return anySent && allAccepted;
}

bool MidiDeviceGroup::receive(MidiMessage &message)
{
    // Start after the member that last delivered, so a busy member cannot starve the others.
    for (size_t offset = 0; offset < count_; ++offset)
    {
        const size_t index = (nextReceiveIndex_ + offset) % count_;
        if (devices_[index]->receive(message))
        {
            nextReceiveIndex_ = (index + 1) % count_;
            return true;
        }
    }
    return false;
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

#if defined(ARDUINO_ARCH_ESP32)

namespace
{
    // Fixed identifiers of the BLE-MIDI specification.
    constexpr const char *kServiceUuid = "03B80E5A-EDE8-4B33-A751-6CE34EC4C700";
    constexpr const char *kCharacteristicUuid = "7772E5DB-3868-4112-A1A9-F2669D106BF3";

    constexpr uint32_t kCharacteristicProperties = NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC |
                                                   NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC |
                                                   NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::NOTIFY;

    constexpr uint8_t kTimestampFlag = 0x80;
    constexpr uint8_t kTimestampLowMask = 0x7F;
    constexpr uint8_t kTimestampHighShift = 7;
    constexpr uint8_t kTimestampHighMask = 0x3F;
    constexpr uint16_t kTimestampMask = 0x1FFF;
    constexpr size_t kPacketPrefixLength = 2; ///< Header byte and timestamp byte.
    constexpr uint16_t kNotifySubscription = 0x01;
} // namespace

MidiBluetooth::MidiBluetooth(const char *deviceName, uint32_t pairingWindowMilliseconds)
    : deviceName_(deviceName), pairingWindowMilliseconds_(pairingWindowMilliseconds)
{
}

bool MidiBluetooth::begin()
{
    if (!NimBLEDevice::init(deviceName_))
    {
        return false;
    }
    // Bonding without MITM protection (Just Works), legacy pairing as used by BLE-MIDI hosts.
    NimBLEDevice::setSecurityAuth(true, false, false);

    server_ = NimBLEDevice::createServer();
    if (server_ == nullptr)
    {
        return false;
    }
    server_->setCallbacks(this, false);
    server_->advertiseOnDisconnect(true);

    NimBLEService *service = server_->createService(kServiceUuid);
    if (service == nullptr)
    {
        return false;
    }
    characteristic_ = service->createCharacteristic(kCharacteristicUuid, kCharacteristicProperties);
    if (characteristic_ == nullptr)
    {
        return false;
    }
    characteristic_->setCallbacks(this);
    server_->start();

    NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
    // The 128-bit service UUID fills the advertisement, so the name goes in the scan response.
    advertising->addServiceUUID(kServiceUuid);
    advertising->enableScanResponse(true);
    advertising->setName(deviceName_);
    started_ = advertising->start();
    return started_;
}

bool MidiBluetooth::isReady() const
{
    return started_ && connected_.load() && subscribed_.load();
}

bool MidiBluetooth::send(const MidiMessage &message)
{
    if (!isReady())
    {
        return false;
    }
    uint8_t bytes[midi_limits::kMaximumMessageLength] = {};
    const size_t length = message.encode(bytes);

    uint8_t packet[kPacketPrefixLength + midi_limits::kMaximumMessageLength] = {};
    const uint16_t timestamp = static_cast<uint16_t>(millis()) & kTimestampMask;
    packet[0] = static_cast<uint8_t>(kTimestampFlag | ((timestamp >> kTimestampHighShift) & kTimestampHighMask));
    packet[1] = static_cast<uint8_t>(kTimestampFlag | (timestamp & kTimestampLowMask));
    memcpy(&packet[kPacketPrefixLength], bytes, length);
    return characteristic_->notify(packet, kPacketPrefixLength + length);
}

bool MidiBluetooth::receive(MidiMessage &message)
{
    const uint8_t tail = receiveTail_.load();
    if (tail == receiveHead_.load())
    {
        return false;
    }
    message = receiveQueue_[tail];
    receiveTail_.store(static_cast<uint8_t>((tail + 1) % kReceiveQueueCapacity));
    return true;
}

void MidiBluetooth::startPairing()
{
    pairingStartMilliseconds_.store(millis());
    pairingRequested_.store(true);
}

void MidiBluetooth::stopPairing()
{
    pairingRequested_.store(false);
}

bool MidiBluetooth::isPairing() const
{
    return pairingRequested_.load() &&
           static_cast<uint32_t>(millis() - pairingStartMilliseconds_.load()) < pairingWindowMilliseconds_;
}

bool MidiBluetooth::clearBonds()
{
    return started_ && NimBLEDevice::deleteAllBonds();
}

void MidiBluetooth::onConnect(NimBLEServer *, NimBLEConnInfo &)
{
    // A new link must not continue a message from the previous one.
    parser_ = MidiParser();
    bondCountAtConnect_ = NimBLEDevice::getNumBonds();
    connected_.store(true);
}

void MidiBluetooth::onDisconnect(NimBLEServer *, NimBLEConnInfo &, int)
{
    connected_.store(false);
    subscribed_.store(false);
}

void MidiBluetooth::onSubscribe(NimBLECharacteristic *, NimBLEConnInfo &connInfo, uint16_t subscription)
{
    // An unencrypted host has not been vetted by onAuthenticationComplete() yet.
    subscribed_.store(connInfo.isEncrypted() && (subscription & kNotifySubscription) != 0);
}

void MidiBluetooth::onAuthenticationComplete(NimBLEConnInfo &connInfo)
{
    // A known host keeps its bond, so the bond count is unchanged. Anything else is a new host.
    const bool isNewHost = !connInfo.isBonded() || NimBLEDevice::getNumBonds() > bondCountAtConnect_;
    if (!isNewHost || isPairing())
    {
        return;
    }
    // The stack has no hook to refuse a pairing request, so the bond is removed afterwards.
    subscribed_.store(false);
    NimBLEDevice::deleteBond(connInfo.getIdAddress());
    server_->disconnect(connInfo);
}

void MidiBluetooth::onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &)
{
    const NimBLEAttValue value = characteristic->getValue();
    decodePacket(value.data(), value.size());
}

void MidiBluetooth::decodePacket(const uint8_t *packet, size_t length)
{
    // Layout: header, then for each message a timestamp byte followed by its status byte
    // (or only data bytes under running status). Both timestamp and status have the top
    // bit set, so a status byte is the top-bit byte that directly follows a timestamp.
    bool previousWasTimestamp = false;
    for (size_t index = 1; index < length; ++index)
    {
        const uint8_t byte = packet[index];
        const bool hasTopBit = (byte & kTimestampFlag) != 0;
        if (hasTopBit && !previousWasTimestamp)
        {
            previousWasTimestamp = true;
            continue;
        }
        previousWasTimestamp = false;

        MidiMessage message;
        if (parser_.feed(byte, message))
        {
            enqueueReceived(message);
        }
    }
}

void MidiBluetooth::enqueueReceived(const MidiMessage &message)
{
    const uint8_t head = receiveHead_.load();
    const uint8_t next = static_cast<uint8_t>((head + 1) % kReceiveQueueCapacity);
    if (next == receiveTail_.load())
    {
        return;
    }
    receiveQueue_[head] = message;
    receiveHead_.store(next);
}

#endif // ARDUINO_ARCH_ESP32
