// Mitsubishi Movemaster EX RV-M1 - ESP32 test program
//
// Connects to the robot via RS232 and moves it to its origin position.
// See readme.md for the required cabling.

#include <Arduino.h>
#include "MovemasterRvM1.h"

// ESP32 pins connected to the Waveshare RS232 Board's 6-pin UART header.
const int PinRobotRx = 16; // ESP32 RX <- board R1OUT
const int PinRobotTx = 17; // ESP32 TX -> board T1IN
const int PinEspRts = 5;   // ESP32 RTS -> board MCU-RTS -> robot CTS (DB25 pin 5)
const int PinEspCts = 18;  // ESP32 CTS <- board MCU-CTS <- robot RTS (DB25 pin 4)

// Set to true to run the mechanical origin setting ("NT") and then move to the
// origin position ("OG"). NT is mandatory after every power on of the drive unit
// before any positioning command.
// WARNING: the arm moves all axes against their origin sensors, so make sure
// it can move freely and nothing is in its way.
const bool RunMechanicalOriginSetting = true;

// true: only send commands, never read robot answers. Keep false when the
// Waveshare board's RTS/CTS lines are connected to the robot.
const bool WriteOnly = false;

MovemasterRvM1 robot(Serial2, UART_NUM_2);

void setup()
{
    // Drive the robot TX line to its idle level as early as possible, otherwise
    // the floating pin sends garbage to the robot and it beeps an error.
    digitalWrite(PinRobotTx, HIGH);
    pinMode(PinRobotTx, OUTPUT);

    Serial.begin(115200);
    delay(1000);
    Serial.println();
    Serial.println("Mitsubishi Movemaster EX RV-M1 - ESP32 test");

    robot.setDebugOutput(&Serial);
    robot.setWriteOnly(WriteOnly);

    Serial.println("Connecting to the robot...");
    if (!robot.begin(PinRobotRx, PinRobotTx, PinEspRts, PinEspCts))
    {
        Serial.println("ERROR: no answer from the robot. Please check cabling, drive unit power and DIP switch settings.");
        return;
    }

    MovemasterPosition position = robot.lastKnownPosition();
    if (WriteOnly)
    {
        Serial.println("Write-only mode: the robot position and errors cannot be read.");
    }
    else
    {
        Serial.printf("Connected. Current position: X=%.1f Y=%.1f Z=%.1f P=%.1f R=%.1f\n",
                      position.x, position.y, position.z, position.p, position.r);
    }

    if (!robot.setSpeed(5))
    {
        Serial.printf("ERROR: could not set the speed (error code %d).\n", robot.lastErrorCode());
        return;
    }

    // The gripper commands work without a preceding "NT", so they are a safe
    // first test of the communication.
    bool gripperTest = false;
    if (gripperTest)
    {
        Serial.println("Gripper test: open (GO), close (GC), open (GO)...");
        if (!robot.setGripperClosed(false) || !robot.setGripperClosed(true) || !robot.setGripperClosed(false))
        {
            Serial.printf("ERROR: gripper command failed (error code %d).\n", robot.lastErrorCode());
            return;
        }
    }

    // After power on the robot has to run "NT" before any positioning command,
    // otherwise "OG"/"MP"/"MJ" switch the drive unit to error mode II.
    if (!RunMechanicalOriginSetting)
    {
        Serial.println("Skipping NT/OG: set RunMechanicalOriginSetting to true to move the arm.");
        Serial.println("Done.");
        return;
    }

    Serial.println("Running the mechanical origin setting (NT)...");
    if (!robot.nest())
    {
        Serial.printf("ERROR: origin setting failed (error code %d).\n", robot.lastErrorCode());
        return;
    }

    Serial.println("Moving to the origin position (OG)...");
    if (!robot.moveToOrigin())
    {
        Serial.printf("ERROR: could not move to the origin position (error code %d).\n", robot.lastErrorCode());
        return;
    }

    if (!WriteOnly && robot.readPosition(position))
    {
        Serial.printf("Origin position reached: X=%.1f Y=%.1f Z=%.1f P=%.1f R=%.1f\n",
                      position.x, position.y, position.z, position.p, position.r);
    }

    Serial.println("Done.");

    // robot.nest();
    // delay(3000);
    // robot.moveToOrigin();
}

void ReportPosition()
{
    MovemasterPosition position = robot.lastKnownPosition();
    if (robot.readPosition(position))
    {
        Serial.printf("Current position: X=%.1f Y=%.1f Z=%.1f P=%.1f R=%.1f\n",
                      position.x, position.y, position.z, position.p, position.r);
    }
}

void loop()
{
    bool autoMove = false;

    if (autoMove)
    {
        if (!robot.setSpeed(9))
        {
            Serial.printf("ERROR: could not set speed (error code %d).\n", robot.lastErrorCode());
            return;
        }

        Serial.println("Moving to position 1...");
        MovemasterPosition position1;
        position1.x = 282.9;
        position1.y = 13.1;
        position1.z = 814.5;
        position1.p = 57.4;
        position1.r = 0.0;
        robot.moveTo(position1);
        Serial.println("Position 1 reached.");

        delay(100);

        Serial.println("Moving to position 2...");
        MovemasterPosition position2;
        position2.x = -293.1;
        position2.y = 251.1;
        position2.z = 401.9;
        position2.p = -23.6;
        position2.r = 0.0;
        robot.moveTo(position2);
        Serial.println("Position 2 reached.");

        delay(100);

        Serial.println("Moving back to position 1...");
        robot.moveTo(position1);
        Serial.println("Position 1 reached.");

        delay(100);

        Serial.println("Moving to origin...");
        robot.moveToOrigin();
        Serial.println("Origin reached.");

        delay(100);
    }
    else
    {
        MovemasterPosition position = robot.lastKnownPosition();
        if (robot.readPosition(position))
        {
            ReportPosition();
        }
        delay(2000);
    }
}
