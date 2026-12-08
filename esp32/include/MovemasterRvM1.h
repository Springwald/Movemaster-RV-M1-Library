// Mitsubishi Movemaster EX RV-M1 - ESP32 RS232 control library
//
// Talks to the RV-M1 drive unit over a RS232 line (MAX3232 level shifter).
// See readme.md for the required cabling.

#pragma once

#include <Arduino.h>
#include <driver/uart.h>

/// A robot arm position in cartesian coordinates.
/// x/y/z in millimeters, p (pitch) and r (roll) in degrees.
struct MovemasterPosition
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float p = 0.0f;
    float r = 0.0f;
};

/// Controls a Mitsubishi Movemaster EX RV-M1 robot arm via RS232.
class MovemasterRvM1
{
public:
    /// Default serial parameters of the RV-M1 drive unit:
    /// 9600 baud, 7 data bits, even parity, 2 stop bits.
    static const uint32_t DefaultBaudRate = 9600;

    /// @param serial   the ESP32 hardware UART used for the robot (do not use Serial/UART0, it is the USB console)
    /// @param uartNum  the matching UART port number of that serial instance
    explicit MovemasterRvM1(HardwareSerial &serial = Serial2, uart_port_t uartNum = UART_NUM_2);

    /// Opens the serial port to the robot and verifies the connection.
    /// @param rxPin   ESP32 pin receiving data from the robot (MAX3232 R1OUT)
    /// @param txPin   ESP32 pin sending data to the robot (MAX3232 T1IN)
    /// @param rtsPin  ESP32 RTS output, -1 to disable the hardware handshake
    /// @param ctsPin  ESP32 CTS input, -1 to disable the hardware handshake
    /// @return true if the robot answered a status request
    bool begin(int rxPin, int txPin, int rtsPin = -1, int ctsPin = -1, uint32_t baudRate = DefaultBaudRate);

    /// Closes the serial port to the robot.
    void end();

    /// Optional stream (e.g. Serial) receiving debug output of all commands and answers.
    void setDebugOutput(Stream *debugStream) { _debug = debugStream; }

    /// Maximum time to wait for a robot answer. Movement commands only answer
    /// after the movement has finished, so this has to cover the longest move.
    void setTimeout(uint32_t milliseconds) { _timeoutMs = milliseconds; }

    /// Write-only mode for cables without a working return channel, e.g. when
    /// the robot CTS input (DB25 pin 5) is not activated: commands are only
    /// sent, answers ("WH", "ER") are never requested and fixed wait times are
    /// used instead. Errors cannot be detected and readPosition() is not available.
    /// Has to be set before begin().
    void setWriteOnly(bool writeOnly) { _writeOnly = writeOnly; }
    bool isWriteOnly() const { return _writeOnly; }

    /// Write-only mode: wait time after simple commands (e.g. "SP", "TL").
    void setCommandWaitTime(uint32_t milliseconds) { _commandWaitMs = milliseconds; }

    /// Write-only mode: wait time after movement commands ("MP", "MJ", "OG").
    /// Has to cover the longest movement at the selected speed.
    void setMoveWaitTime(uint32_t milliseconds) { _moveWaitMs = milliseconds; }

    /// Write-only mode: wait time after the gripper commands ("GC", "GO").
    void setGripperWaitTime(uint32_t milliseconds) { _gripperWaitMs = milliseconds; }

    /// Write-only mode: wait time after the mechanical origin setting ("NT").
    void setNestWaitTime(uint32_t milliseconds) { _nestWaitMs = milliseconds; }

    // --- high level commands -------------------------------------------------

    /// "RS" - resets the drive unit and clears the error state.
    bool reset();

    /// "NT" - nest: mechanical origin setting, all axes are driven against
    /// their origin sensors. Needed once after power on before absolute
    /// cartesian moves are reliable. Make sure the arm can move freely!
    bool nest();

    /// "OG" - origin: moves the arm to its origin position (joint interpolation).
    bool moveToOrigin();

    /// "SP" - movement speed, 0 = slowest ... 9 = fastest.
    bool setSpeed(uint8_t speed);

    /// "TL" - length of the mounted tool in millimeters.
    bool setToolLength(int lengthInMillimeter);

    /// "GC" / "GO" - closes or opens the gripper.
    bool setGripperClosed(bool closed);

    /// Last known gripper state, see setGripperClosed().
    bool isGripperClosed() const { return _gripperClosed; }

    /// "GP" - gripper forces (0..15) and retention time (0..99).
    bool setGripPressure(uint8_t startingGrippingForce, uint8_t retainedGrippingForce, uint8_t startGrippingForceRetentionTime);

    /// "MP" - moves to an absolute cartesian position.
    bool moveTo(float x, float y, float z, float p, float r);

    /// "MP" - moves to an absolute cartesian position.
    bool moveTo(const MovemasterPosition &position);

    /// "MP" - moves relative to the last known position.
    bool moveDelta(float dx, float dy, float dz, float dp = 0.0f, float dr = 0.0f);

    /// "MJ" - rotates the axes relative to the current position (degrees).
    bool rotateAxes(float waist, float shoulder, float elbow, float pitch, float roll);

    /// "WH" - reads the current position from the robot hardware.
    bool readPosition(MovemasterPosition &position);

    /// Position of the last successful move or readPosition() call.
    const MovemasterPosition &lastKnownPosition() const { return _position; }

    // --- low level commands --------------------------------------------------

    /// Sends a command and checks the robot error state afterwards.
    bool sendCommand(const String &command);

    /// Sends a command, returns the answer line of the robot and checks the error state.
    bool sendCommandWithAnswer(const String &command, String &answer);

    /// Error code reported by the last "ER" query (0 = no error).
    int lastErrorCode() const { return _lastErrorCode; }

private:
    static const char XON = 0x11;
    static const char XOFF = 0x13;

    HardwareSerial &_serial;
    uart_port_t _uartNum;
    Stream *_debug = nullptr;
    uint32_t _timeoutMs = 60000;
    bool _writeOnly = false;
    uint32_t _commandWaitMs = 300;
    uint32_t _moveWaitMs = 5000;
    uint32_t _gripperWaitMs = 1000;
    uint32_t _nestWaitMs = 30000;
    bool _isOpen = false;
    bool _remoteHasSentXoff = false;
    bool _gripperClosed = false;
    int _lastErrorCode = 0;
    MovemasterPosition _position;

    void writeLine(const String &command);
    bool execute(const String &command, uint32_t writeOnlyWaitMs);
    bool readLine(String &line);
    void drainInput();
    void clearPowerUpGarbage();
    void waitForXon();
    bool checkErrorState();
    static String formatValue(float value);
};
