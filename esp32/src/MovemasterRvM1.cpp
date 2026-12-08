// Mitsubishi Movemaster EX RV-M1 - ESP32 RS232 control library
//
// (C) 2026 - Licensed under MIT License

#include "MovemasterRvM1.h"

namespace
{
    // Commands are terminated with a line feed, like the proven .NET library
    // (SerialPort.WriteLine sends "\n").
    const char CommandTerminator = '\n';

    // Hardware flow control threshold: assert RTS when the RX FIFO fills up.
    const uint8_t RxFlowControlThreshold = 64;
}

MovemasterRvM1::MovemasterRvM1(HardwareSerial &serial, uart_port_t uartNum)
    : _serial(serial), _uartNum(uartNum)
{
}

bool MovemasterRvM1::begin(int rxPin, int txPin, int rtsPin, int ctsPin, uint32_t baudRate)
{
    if (_isOpen) this->end();

    // Hold TX at the idle level (mark) so the UART initialisation does not
    // produce a start bit glitch the robot would read as a garbage character.
    digitalWrite(txPin, HIGH);
    pinMode(txPin, OUTPUT);
    delay(10);

    // 9600 baud, 7 data bits, even parity, 2 stop bits - the RV-M1 factory setting.
    _serial.begin(baudRate, SERIAL_7E2, rxPin, txPin);

    if (rtsPin >= 0 && ctsPin >= 0)
    {
        uart_set_pin(_uartNum, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, rtsPin, ctsPin);
        uart_set_hw_flow_ctrl(_uartNum, UART_HW_FLOWCTRL_CTS_RTS, RxFlowControlThreshold);
    }
    else
    {
        uart_set_hw_flow_ctrl(_uartNum, UART_HW_FLOWCTRL_DISABLE, 0);
    }

    _isOpen = true;
    _remoteHasSentXoff = false;
    _lastErrorCode = 0;

    delay(100);
    this->clearPowerUpGarbage();

    // Without a return channel the connection cannot be verified.
    if (_writeOnly)
    {
        if (_debug) _debug->println("[RV-M1] write-only mode: robot answers are not read");
        return true;
    }

    // Reading the current position proves that the robot is connected and answering.
    MovemasterPosition position;
    return this->readPosition(position);
}

void MovemasterRvM1::clearPowerUpGarbage()
{
    // While the ESP32 boots, its TX pin floats and the robot may receive random
    // characters. They end up in front of the first "RS" (error beep), so a
    // second "RS" clears the resulting error state. Without garbage both "RS"
    // are accepted silently.
    if (_debug) _debug->println("[RV-M1] clearing the robot input buffer");
    for (int i = 0; i < 2; i++)
    {
        this->writeLine("RS");
        delay(300);
        this->drainInput();
    }
    _remoteHasSentXoff = false;
    _lastErrorCode = 0;
}

void MovemasterRvM1::end()
{
    if (!_isOpen) return;
    _serial.end();
    _isOpen = false;
    _remoteHasSentXoff = false;
}

bool MovemasterRvM1::reset()
{
    if (!_isOpen) return false;
    this->drainInput();
    this->writeLine("RS");
    delay(200);
    this->drainInput();
    _lastErrorCode = 0;
    return true;
}

bool MovemasterRvM1::nest()
{
    return this->execute("NT", _nestWaitMs);
}

bool MovemasterRvM1::moveToOrigin()
{
    return this->execute("OG", _moveWaitMs);
}

bool MovemasterRvM1::setSpeed(uint8_t speed)
{
    if (speed > 9) return false;
    return this->sendCommand("SP " + String(speed));
}

bool MovemasterRvM1::setToolLength(int lengthInMillimeter)
{
    return this->sendCommand("TL " + String(lengthInMillimeter));
}

bool MovemasterRvM1::setGripperClosed(bool closed)
{
    if (!this->execute(closed ? "GC" : "GO", _gripperWaitMs)) return false;
    _gripperClosed = closed;
    return true;
}

bool MovemasterRvM1::setGripPressure(uint8_t startingGrippingForce, uint8_t retainedGrippingForce, uint8_t startGrippingForceRetentionTime)
{
    if (startingGrippingForce > 15) return false;
    if (retainedGrippingForce > 15) return false;
    if (startGrippingForceRetentionTime > 99) return false;
    return this->sendCommand("GP " + String(startingGrippingForce) + ", " + String(retainedGrippingForce) + ", " + String(startGrippingForceRetentionTime));
}

bool MovemasterRvM1::moveTo(float x, float y, float z, float p, float r)
{
    String command = "MP " + formatValue(x) + ", " + formatValue(y) + ", " + formatValue(z) + ", " + formatValue(p) + ", " + formatValue(r);
    if (!this->execute(command, _moveWaitMs)) return false;

    _position.x = x;
    _position.y = y;
    _position.z = z;
    _position.p = p;
    _position.r = r;
    return true;
}

bool MovemasterRvM1::moveTo(const MovemasterPosition &position)
{
    return this->moveTo(position.x, position.y, position.z, position.p, position.r);
}

bool MovemasterRvM1::moveDelta(float dx, float dy, float dz, float dp, float dr)
{
    return this->moveTo(_position.x + dx, _position.y + dy, _position.z + dz, _position.p + dp, _position.r + dr);
}

bool MovemasterRvM1::rotateAxes(float waist, float shoulder, float elbow, float pitch, float roll)
{
    String command = "MJ " + formatValue(waist) + ", " + formatValue(shoulder) + ", " + formatValue(elbow) + ", " + formatValue(pitch) + ", " + formatValue(roll);
    if (!this->execute(command, _moveWaitMs)) return false;
    if (_writeOnly) return true; // the new cartesian position cannot be read back

    MovemasterPosition position;
    return this->readPosition(position);
}

bool MovemasterRvM1::readPosition(MovemasterPosition &position)
{
    String answer;
    if (!this->sendCommandWithAnswer("WH", answer)) return false;

    float values[5] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    int valueCount = 0;
    int start = 0;
    while (valueCount < 5 && start <= (int)answer.length())
    {
        int separator = answer.indexOf(',', start);
        if (separator == -1) separator = answer.length();
        String part = answer.substring(start, separator);
        part.trim();
        if (part.length() == 0) break;
        values[valueCount++] = part.toFloat();
        start = separator + 1;
    }

    if (valueCount != 5)
    {
        if (_debug) _debug->printf("[RV-M1] unexpected 'WH' answer: '%s'\n", answer.c_str());
        return false;
    }

    position.x = values[0];
    position.y = values[1];
    position.z = values[2];
    position.p = values[3];
    position.r = values[4];
    _position = position;
    return true;
}

bool MovemasterRvM1::sendCommand(const String &command)
{
    return this->execute(command, _commandWaitMs);
}

bool MovemasterRvM1::execute(const String &command, uint32_t writeOnlyWaitMs)
{
    if (!_isOpen) return false;
    this->drainInput();
    this->writeLine(command);

    if (_writeOnly)
    {
        // No "ER" answer available: give the robot time to finish the command.
        delay(writeOnlyWaitMs);
        return true;
    }
    return this->checkErrorState();
}

bool MovemasterRvM1::sendCommandWithAnswer(const String &command, String &answer)
{
    if (!_isOpen) return false;
    if (_writeOnly)
    {
        // Never send query commands: the robot would block forever trying to answer.
        if (_debug) _debug->printf("[RV-M1] '%s' needs an answer, not possible in write-only mode\n", command.c_str());
        return false;
    }
    this->drainInput();
    this->writeLine(command);

    if (!this->readLine(answer))
    {
        if (_debug) _debug->printf("[RV-M1] timeout waiting for answer to '%s'\n", command.c_str());
        return false;
    }
    if (_debug) _debug->printf("[RV-M1] < %s\n", answer.c_str());

    return this->checkErrorState();
}

void MovemasterRvM1::writeLine(const String &command)
{
    if (_debug) _debug->printf("[RV-M1] > %s\n", command.c_str());

    for (size_t i = 0; i < command.length(); i++)
    {
        this->waitForXon();
        _serial.write((uint8_t)command[i]);
    }
    this->waitForXon();
    _serial.write((uint8_t)CommandTerminator);
    _serial.flush();
}

bool MovemasterRvM1::readLine(String &line)
{
    line = "";
    uint32_t deadline = millis() + _timeoutMs;
    String rawBytes; // hex dump of everything received, for the timeout diagnostics

    while ((int32_t)(millis() - deadline) < 0)
    {
        while (_serial.available() > 0)
        {
            char c = (char)_serial.read();

            if (_debug && rawBytes.length() < 96)
            {
                char hex[4];
                snprintf(hex, sizeof(hex), "%02X ", (uint8_t)c);
                rawBytes += hex;
            }

            if (c == XOFF) { _remoteHasSentXoff = true; continue; }
            if (c == XON) { _remoteHasSentXoff = false; continue; }

            if (c == '\r' || c == '\n')
            {
                if (line.length() > 0) return true;
                continue; // skip empty lines caused by CR/LF pairs
            }
            line += c;
        }
        delay(1);
    }

    if (_debug)
    {
        if (rawBytes.length() == 0)
            _debug->println("[RV-M1] no bytes received at all - check the robot CTS bridge (DB25 pin 4-5) and the RX wiring");
        else
            _debug->printf("[RV-M1] received bytes without line end: %s\n", rawBytes.c_str());
    }
    return false;
}

void MovemasterRvM1::drainInput()
{
    while (_serial.available() > 0)
    {
        char c = (char)_serial.read();
        if (c == XOFF) _remoteHasSentXoff = true;
        if (c == XON) _remoteHasSentXoff = false;
    }
}

void MovemasterRvM1::waitForXon()
{
    if (!_remoteHasSentXoff) return;

    uint32_t deadline = millis() + _timeoutMs;
    while (_remoteHasSentXoff && (int32_t)(millis() - deadline) < 0)
    {
        while (_serial.available() > 0)
        {
            char c = (char)_serial.read();
            if (c == XON) _remoteHasSentXoff = false;
            if (c == XOFF) _remoteHasSentXoff = true;
        }
        delay(1);
    }
    // give up after the timeout to avoid a deadlock
    _remoteHasSentXoff = false;
}

bool MovemasterRvM1::checkErrorState()
{
    // "ER" answers with the current alarm code. Because the drive unit works
    // through its command buffer sequentially, the answer also tells us that
    // the previous command (e.g. a movement) has been completed.
    this->writeLine("ER");

    String answer;
    if (!this->readLine(answer))
    {
        if (_debug) _debug->println("[RV-M1] timeout waiting for the 'ER' answer");
        _lastErrorCode = -1;
        return false;
    }

    _lastErrorCode = answer.toInt();
    if (_lastErrorCode == 0) return true;

    if (_debug) _debug->printf("[RV-M1] robot reported error code '%s'\n", answer.c_str());

    delay(10); // let the alarm beep finish
    this->writeLine("RS");
    delay(200);
    this->drainInput();
    return false;
}

String MovemasterRvM1::formatValue(float value)
{
    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%.1f", value);
    return String(buffer);
}
