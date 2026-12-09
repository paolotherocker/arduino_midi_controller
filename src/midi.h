/**
 * @file midi.h
 * @brief MIDI message value type and transmit interfaces (DIN UART, USB).
 *
 * Messages are encoded to raw MIDI bytes and written directly to the transport.
 * All calls are non-blocking and must be made from loop() only (not interrupt-safe).
 * System exclusive is not supported. No dynamic memory is used.
 *
 * Adding a transport (for example BLE-MIDI): derive from MidiOutput and write
 * the bytes from MidiMessage::encode() to the transport.
 *
 * Libraries: "Adafruit TinyUSB Library" (bundled with arduino-pico).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <Arduino.h>
#include <Adafruit_TinyUSB.h>

/** @brief Status of message construction and transmission. */
enum class MidiResult : uint8_t
{
    Ok,
    InvalidChannel,
    InvalidDataValue,
    InvalidMessage,
    BufferTooSmall,
    NotReady,
    BeginFailed,
    TransmitBufferFull,
};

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
}  // namespace midi_limits

/**
 * @brief Immutable MIDI message, validated on construction.
 *
 * Check status() after construction. If it is not Ok, type() is None and
 * send() rejects the message with the same status. The static factory
 * functions are the preferred way to build messages.
 */
class MidiMessage
{
public:
    /** @brief Creates an invalid message (status InvalidMessage). */
    MidiMessage() = default;

    /**
     * @brief Creates and validates a message.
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
     * @note Failure sets status() to InvalidChannel, InvalidDataValue or InvalidMessage.
     */
    MidiMessage(MidiMessageType type, uint8_t channel, uint8_t firstData = 0, uint8_t secondData = 0);

    /**
     * @name Factory functions
     * Each returns a validated message. Invalid arguments give a message
     * whose status() is InvalidChannel or InvalidDataValue.
     * @{
     */

    /** @brief Note off. @param channel 0 to 15. @param note 0 to 127. @param velocity Release velocity, 0 to 127. */
    static MidiMessage noteOff(uint8_t channel, uint8_t note, uint8_t velocity = 0);

    /** @brief Note on. @param channel 0 to 15. @param note 0 to 127. @param velocity 0 to 127. */
    static MidiMessage noteOn(uint8_t channel, uint8_t note, uint8_t velocity);

    /** @brief Polyphonic aftertouch. @param channel 0 to 15. @param note 0 to 127. @param pressure 0 to 127. */
    static MidiMessage polyAftertouch(uint8_t channel, uint8_t note, uint8_t pressure);

    /** @brief Control change. @param channel 0 to 15. @param controller 0 to 127. @param value 0 to 127. */
    static MidiMessage controlChange(uint8_t channel, uint8_t controller, uint8_t value);

    /** @brief Program change. @param channel 0 to 15. @param program 0 to 127. */
    static MidiMessage programChange(uint8_t channel, uint8_t program);

    /** @brief Channel aftertouch. @param channel 0 to 15. @param pressure 0 to 127. */
    static MidiMessage channelAftertouch(uint8_t channel, uint8_t pressure);

    /**
     * @brief Pitch bend.
     * @param channel 0 to 15.
     * @param value Signed bend, midi_limits::kPitchBendMinimum to kPitchBendMaximum. 0 is centre.
     */
    static MidiMessage pitchBend(uint8_t channel, int16_t value);

    /** @brief Realtime timing clock. */
    static MidiMessage clock();

    /** @brief Realtime start. */
    static MidiMessage start();

    /** @brief Realtime continue. */
    static MidiMessage continuePlayback();

    /** @brief Realtime stop. */
    static MidiMessage stop();

    /** @brief Realtime active sensing. */
    static MidiMessage activeSensing();

    /** @brief Realtime system reset. */
    static MidiMessage systemReset();

    /** @} */

    /** @brief Validation result from construction. */
    MidiResult status() const { return status_; }

    /** @brief Returns true if status() is Ok. */
    bool isValid() const { return status_ == MidiResult::Ok; }

    /** @brief Message type, or None if invalid. */
    MidiMessageType type() const { return type_; }

    /** @brief Zero-based channel. Zero for realtime messages. */
    uint8_t channel() const { return channel_; }

    /** @brief First data byte. Zero if unused. */
    uint8_t firstData() const { return firstData_; }

    /** @brief Second data byte. Zero if unused. */
    uint8_t secondData() const { return secondData_; }

    /** @brief Signed pitch bend, -8192 to 8191. Meaningful for PitchBend only. */
    int16_t pitchBendValue() const;

    /** @brief Bytes on the wire: 0 if invalid, otherwise 1 to 3. */
    size_t length() const;

    /** @brief USB-MIDI Code Index Number, 0 if invalid. */
    uint8_t usbCodeIndex() const;

    /**
     * @brief Writes the raw MIDI bytes without running status.
     * @param buffer Destination.
     * @param capacity Size of @p buffer in bytes (midi_limits::kMaximumMessageLength always suffices).
     * @param encodedLength Receives the byte count on success.
     * @return Ok, InvalidMessage or BufferTooSmall.
     */
    MidiResult encode(uint8_t* buffer, size_t capacity, size_t& encodedLength) const;

private:
    /** @brief Creates an invalid message carrying the given failure status. */
    explicit MidiMessage(MidiResult failure);

    MidiMessageType type_ = MidiMessageType::None;
    MidiResult status_ = MidiResult::InvalidMessage;
    uint8_t channel_ = 0;
    uint8_t firstData_ = 0;
    uint8_t secondData_ = 0;
};

/** @brief Common interface for all MIDI transmit transports. */
class MidiOutput
{
public:
    virtual ~MidiOutput() = default;

    /** @brief Starts the transport. Call once from setup(). */
    virtual MidiResult begin() = 0;

    /** @brief Returns true when messages can be sent now. */
    virtual bool isReady() const = 0;

    /**
     * @brief Sends one message without blocking.
     * @param message Message to send.
     * @return Ok, the message's own error status if invalid, NotReady, or
     *         TransmitBufferFull if the transport cannot accept it now (the message is dropped).
     */
    virtual MidiResult send(const MidiMessage& message) = 0;

    /** @brief Services the transport. Call regularly from loop(). Discards any received data. */
    virtual void update() = 0;
};

/**
 * @brief DIN MIDI over a hardware UART at 31250 baud, 8N1.
 * @note Configure the UART pins before begin() using the core's own API
 *       (for example Serial1.setTX() and Serial1.setRX() on RP2040).
 */
class MidiUart final : public MidiOutput
{
public:
    /** @param serialPort UART to use. Must outlive this object. */
    explicit MidiUart(HardwareSerial& serialPort);

    MidiUart(const MidiUart&) = delete;
    MidiUart& operator=(const MidiUart&) = delete;

    MidiResult begin() override;
    bool isReady() const override;
    MidiResult send(const MidiMessage& message) override;
    void update() override;

private:
    HardwareSerial& serialPort_;
    bool started_ = false;
};

/**
 * @brief USB MIDI device (cable 0) using the Adafruit TinyUSB stack.
 * @note On RP2040 (arduino-pico) select the TinyUSB USB stack at build time.
 *       Call begin() early in setup(), before the host enumerates the device.
 */
class MidiUsb final : public MidiOutput
{
public:
    /**
     * @param productName USB product string, or nullptr for the default.
     * @param manufacturerName USB manufacturer string, or nullptr for the default.
     * @note Both strings must remain valid for the life of the program.
     */
    explicit MidiUsb(const char* productName = nullptr, const char* manufacturerName = nullptr);

    MidiUsb(const MidiUsb&) = delete;
    MidiUsb& operator=(const MidiUsb&) = delete;

    /** @return Ok, or BeginFailed if the USB MIDI interface could not be registered. */
    MidiResult begin() override;

    /** @return True once the host has mounted the device. */
    bool isReady() const override;

    MidiResult send(const MidiMessage& message) override;
    void update() override;

private:
    const char* productName_;
    const char* manufacturerName_;
    Adafruit_USBD_MIDI usbMidi_;
    bool started_ = false;
};
