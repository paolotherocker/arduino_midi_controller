/**
 * @file midi.h
 * @brief MIDI message value type, byte parser and transport interface (DIN UART, USB).
 *
 * Messages are encoded to raw MIDI bytes and written directly to the transport.
 * Received bytes are parsed into messages with running status.
 * MidiMessage is a literal type: messages can be built and validated at compile time.
 * All transport calls are non-blocking and must be made from loop() only (not interrupt-safe).
 * System exclusive and system common messages are not supported; received ones are skipped. No dynamic memory is used.
 *
 * Adding a transport (for example BLE-MIDI): derive from MidiDevice, write
 * the bytes from MidiMessage::encode() to the transport and feed received bytes to a MidiParser.
 *
 * Libraries: "Adafruit TinyUSB Library" (bundled with arduino-pico).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <Arduino.h>
#include <Adafruit_TinyUSB.h>

/** @brief Supported message types. None marks an invalid message. */
enum class MidiMessageType : uint8_t
{
    None,
    NoteOff,
    NoteOn,
    PolyAftertouch,
    ControlChange,
    ProgramChange,
    ChannelAftertouch,
    PitchBend,
    Clock,
    Start,
    Continue,
    Stop,
    ActiveSensing,
    SystemReset,
};

/** @brief Protocol limits. */
namespace midi_limits
{
    constexpr uint8_t kMaximumChannel = 15;
    constexpr uint8_t kMaximumDataValue = 127;
    constexpr size_t kMaximumMessageLength = 3;
    constexpr int16_t kPitchBendMinimum = -8192;
    constexpr int16_t kPitchBendMaximum = 8191;
} // namespace midi_limits

/** @brief Internal helpers shared by MidiMessage and the encoder. */
namespace midi_detail
{
    enum class MessageClass : uint8_t
    {
        Invalid,
        ChannelTwoData,
        ChannelOneData,
        Realtime,
    };

    constexpr MessageClass classify(MidiMessageType type)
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
} // namespace midi_detail

/**
 * @brief Immutable MIDI message.
 *
 * Construction never fails. Call isValid() before using a message: length(),
 * usbCodeIndex() and encode() treat an invalid message as empty. Transports do not
 * check messages, so only valid messages may be sent. The static factory functions
 * are the preferred way to build messages. Construction, factories and accessors
 * are constexpr.
 */
class MidiMessage
{
public:
    /** @brief Creates an invalid message (type None). */
    constexpr MidiMessage() = default;

    /**
     * @brief Creates a message. Arguments are checked by isValid().
     *
     * | type              | firstData             | secondData            |
     * |-------------------|-----------------------|-----------------------|
     * | NoteOff           | note, 0 to 127        | release velocity      |
     * | NoteOn            | note, 0 to 127        | velocity, 0 to 127    |
     * | PolyAftertouch    | note, 0 to 127        | pressure, 0 to 127    |
     * | ControlChange     | controller, 0 to 127  | value, 0 to 127       |
     * | ProgramChange     | program, 0 to 127     | unused                |
     * | ChannelAftertouch | pressure, 0 to 127    | unused                |
     * | PitchBend         | LSB, 0 to 127         | MSB, 0 to 127         |
     * | Clock, Start, Continue, Stop, ActiveSensing, SystemReset: all arguments unused |
     *
     * Pitch bend is a 14-bit unsigned value, (MSB << 7) | LSB, with 8192 as centre.
     *
     * @param type Message type. None is invalid.
     * @param channel Zero-based channel, 0 to 15. Ignored for realtime messages.
     * @param firstData First data byte, see table. Ignored if unused.
     * @param secondData Second data byte, see table. Ignored if unused.
     */
    constexpr MidiMessage(MidiMessageType type, uint8_t channel, uint8_t firstData = 0, uint8_t secondData = 0)
    {
        const midi_detail::MessageClass messageClass = midi_detail::classify(type);
        const bool hasChannel = messageClass != midi_detail::MessageClass::Realtime;
        const bool usesSecond = messageClass == midi_detail::MessageClass::ChannelTwoData;

        type_ = type;
        channel_ = hasChannel ? channel : 0;
        firstData_ = hasChannel ? firstData : 0;
        secondData_ = usesSecond ? secondData : 0;
    }

    /**
     * @name Factory functions
     * Each returns a message. Invalid arguments give a message whose isValid() is false.
     * @{
     */

    /** @brief Note off. @param channel 0 to 15. @param note 0 to 127. @param velocity Release velocity, 0 to 127. */
    static constexpr MidiMessage noteOff(uint8_t channel, uint8_t note, uint8_t velocity = 0)
    {
        return MidiMessage(MidiMessageType::NoteOff, channel, note, velocity);
    }

    /** @brief Note on. @param channel 0 to 15. @param note 0 to 127. @param velocity 0 to 127. */
    static constexpr MidiMessage noteOn(uint8_t channel, uint8_t note, uint8_t velocity)
    {
        return MidiMessage(MidiMessageType::NoteOn, channel, note, velocity);
    }

    /** @brief Polyphonic aftertouch. @param channel 0 to 15. @param note 0 to 127. @param pressure 0 to 127. */
    static constexpr MidiMessage polyAftertouch(uint8_t channel, uint8_t note, uint8_t pressure)
    {
        return MidiMessage(MidiMessageType::PolyAftertouch, channel, note, pressure);
    }

    /** @brief Control change. @param channel 0 to 15. @param controller 0 to 127. @param value 0 to 127. */
    static constexpr MidiMessage controlChange(uint8_t channel, uint8_t controller, uint8_t value)
    {
        return MidiMessage(MidiMessageType::ControlChange, channel, controller, value);
    }

    /** @brief Program change. @param channel 0 to 15. @param program 0 to 127. */
    static constexpr MidiMessage programChange(uint8_t channel, uint8_t program)
    {
        return MidiMessage(MidiMessageType::ProgramChange, channel, program);
    }

    /** @brief Channel aftertouch. @param channel 0 to 15. @param pressure 0 to 127. */
    static constexpr MidiMessage channelAftertouch(uint8_t channel, uint8_t pressure)
    {
        return MidiMessage(MidiMessageType::ChannelAftertouch, channel, pressure);
    }

    /**
     * @brief Pitch bend.
     * @param channel 0 to 15.
     * @param value Signed bend, midi_limits::kPitchBendMinimum to kPitchBendMaximum. 0 is centre.
     */
    static constexpr MidiMessage pitchBend(uint8_t channel, int16_t value)
    {
        if (value < midi_limits::kPitchBendMinimum || value > midi_limits::kPitchBendMaximum)
        {
            return MidiMessage();
        }
        const uint16_t raw = static_cast<uint16_t>(value + kPitchBendCentre);
        const uint8_t leastSignificant = static_cast<uint8_t>(raw & midi_limits::kMaximumDataValue);
        const uint8_t mostSignificant = static_cast<uint8_t>(raw >> kPitchBendShift);
        return MidiMessage(MidiMessageType::PitchBend, channel, leastSignificant, mostSignificant);
    }

    /** @brief Realtime timing clock. */
    static constexpr MidiMessage clock() { return MidiMessage(MidiMessageType::Clock, kRealtimeChannel); }

    /** @brief Realtime start. */
    static constexpr MidiMessage start() { return MidiMessage(MidiMessageType::Start, kRealtimeChannel); }

    /** @brief Realtime continue. */
    static constexpr MidiMessage continuePlayback() { return MidiMessage(MidiMessageType::Continue, kRealtimeChannel); }

    /** @brief Realtime stop. */
    static constexpr MidiMessage stop() { return MidiMessage(MidiMessageType::Stop, kRealtimeChannel); }

    /** @brief Realtime active sensing. */
    static constexpr MidiMessage activeSensing() { return MidiMessage(MidiMessageType::ActiveSensing, kRealtimeChannel); }

    /** @brief Realtime system reset. */
    static constexpr MidiMessage systemReset() { return MidiMessage(MidiMessageType::SystemReset, kRealtimeChannel); }

    /** @} */

    /**
     * @brief Checks the message type, channel and data bytes.
     * @return True if the type is not None, the channel is 0 to 15 (channel messages only)
     *         and every used data byte is 0 to 127.
     */
    constexpr bool isValid() const
    {
        const midi_detail::MessageClass messageClass = midi_detail::classify(type_);
        if (messageClass == midi_detail::MessageClass::Invalid)
        {
            return false;
        }

        const bool hasChannel = messageClass != midi_detail::MessageClass::Realtime;
        if (hasChannel && channel_ > midi_limits::kMaximumChannel)
        {
            return false;
        }

        const bool usesSecond = messageClass == midi_detail::MessageClass::ChannelTwoData;
        if (hasChannel && firstData_ > midi_limits::kMaximumDataValue)
        {
            return false;
        }
        return !(usesSecond && secondData_ > midi_limits::kMaximumDataValue);
    }

    /** @brief Message type as constructed. None for a default-constructed message. */
    constexpr MidiMessageType type() const { return type_; }

    /** @brief Zero-based channel. Zero for realtime messages. */
    constexpr uint8_t channel() const { return channel_; }

    /** @brief First data byte. Zero if unused. */
    constexpr uint8_t firstData() const { return firstData_; }

    /** @brief Second data byte. Zero if unused. */
    constexpr uint8_t secondData() const { return secondData_; }

    /** @brief Signed pitch bend, -8192 to 8191. Meaningful for PitchBend only. */
    int16_t pitchBendValue() const;

    /** @brief Bytes on the wire: 0 if invalid, otherwise 1 to 3. */
    size_t length() const;

    /** @brief USB-MIDI Code Index Number, 0 if invalid. */
    uint8_t usbCodeIndex() const;

    /**
     * @brief Writes the raw MIDI bytes without running status.
     * @param buffer Destination, midi_limits::kMaximumMessageLength bytes.
     * @return Number of bytes written: 0 if the message is invalid, otherwise 1 to 3.
     */
    size_t encode(uint8_t (&buffer)[midi_limits::kMaximumMessageLength]) const;

private:
    static constexpr uint8_t kPitchBendShift = 7;
    static constexpr int16_t kPitchBendCentre = 8192;
    static constexpr uint8_t kRealtimeChannel = 0;

    MidiMessageType type_ = MidiMessageType::None;
    uint8_t channel_ = 0;
    uint8_t firstData_ = 0;
    uint8_t secondData_ = 0;
};

/**
 * @brief Converts a MIDI byte stream into messages.
 *
 * Handles running status and realtime bytes interleaved with other messages. System
 * exclusive and system common messages are skipped. Heap-free, not interrupt-safe.
 */
class MidiParser
{
public:
    /**
     * @brief Consumes one byte.
     * @param byte Next byte from the wire.
     * @param message Set only when this call returns true.
     * @return true if @p byte completed a valid message, false otherwise.
     */
    bool feed(uint8_t byte, MidiMessage &message);

private:
    uint8_t status_ = 0;
    uint8_t data_[2] = {};
    size_t dataCount_ = 0;
};

/** @brief Common interface for all MIDI transports. Sends and receives without blocking. */
class MidiDevice
{
public:
    virtual ~MidiDevice() = default;

    /**
     * @brief Starts the transport. Call once from setup().
     * @return true on success, false on failure.
     */
    virtual bool begin() = 0;

    /** @brief Returns true when messages can be sent now. */
    virtual bool isReady() const = 0;

    /**
     * @brief Sends one message without blocking.
     * @param message Valid message to send. Call only while isReady() is true.
     * @return true on success, false if the transport cannot accept the message now
     *         (the message is dropped).
     */
    virtual bool send(const MidiMessage &message) = 0;

    /**
     * @brief Reads the next received message without blocking.
     *
     * Call regularly from loop(). Unread data stays in the transport buffer, which
     * overflows if it is not read.
     * @param message Set only when this call returns true.
     * @return true if a message was read, false if none is pending or the transport is not started.
     */
    virtual bool receive(MidiMessage &message) = 0;
};

/**
 * @brief DIN MIDI over a hardware UART at 31250 baud, 8N1.
 * @note Configure the UART pins before begin() using the core's own API
 *       (for example Serial1.setTX() and Serial1.setRX() on RP2040).
 */
class MidiUart final : public MidiDevice
{
public:
    /** @param serialPort UART to use. Must outlive this object. */
    explicit MidiUart(HardwareSerial &serialPort);

    MidiUart(const MidiUart &) = delete;
    MidiUart &operator=(const MidiUart &) = delete;

    /** @return Always true. */
    bool begin() override;
    bool isReady() const override;
    bool send(const MidiMessage &message) override;
    bool receive(MidiMessage &message) override;

private:
    HardwareSerial &serialPort_;
    MidiParser parser_;
    bool started_ = false;
};

/**
 * @brief USB MIDI device (cable 0) using the Adafruit TinyUSB stack.
 * @note On RP2040 (arduino-pico) select the TinyUSB USB stack at build time.
 *       Call begin() early in setup(), before the host enumerates the device.
 */
class MidiUsb final : public MidiDevice
{
public:
    /**
     * @param productName USB product string, or nullptr for the default.
     * @param manufacturerName USB manufacturer string, or nullptr for the default.
     * @note Both strings must remain valid for the life of the program.
     */
    explicit MidiUsb(const char *productName = nullptr, const char *manufacturerName = nullptr);

    MidiUsb(const MidiUsb &) = delete;
    MidiUsb &operator=(const MidiUsb &) = delete;

    /** @return true on success, false if the USB MIDI interface could not be registered. */
    bool begin() override;

    /** @return True once the host has mounted the device. */
    bool isReady() const override;

    bool send(const MidiMessage &message) override;
    bool receive(MidiMessage &message) override;

private:
    const char *productName_;
    const char *manufacturerName_;
    Adafruit_USBD_MIDI usbMidi_;
    MidiParser parser_;
    bool started_ = false;
};
