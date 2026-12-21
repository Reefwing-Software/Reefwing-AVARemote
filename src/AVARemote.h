// Everything a sketch needs to be driven by the AVA BLE Remote app.

#ifndef AVA_REMOTE_H
#define AVA_REMOTE_H

#include <Arduino.h>

#include "ava_protocol.h"

// Sends a reading for the app to chart, such as avaReport(robot, "battery", 7.4, "V"). The name is yours
// to choose, apart from ava, speed, slide, task and stop. A few times a second is plenty.
template <typename Number>
void avaReport(ava_robot &robot, const char *name, Number value, const char *unit = "") {
  const String line = String('$') + name + '=' + String(value) + unit + "\r\n";
  robot.callbacks.reply(robot.callbacks.context, line.c_str());
}

// Two motors on a driver that has one direction pin and one speed (PWM) pin for each, such as the
// Romeo BLE and most L298P shields.
class AVAMotors {
 public:
  AVAMotors(uint8_t leftDirection, uint8_t leftSpeed, uint8_t rightDirection, uint8_t rightSpeed)
      : leftDirection(leftDirection), leftSpeed(leftSpeed), rightDirection(rightDirection), rightSpeed(rightSpeed) {}

  void begin() {
    pinMode(leftDirection, OUTPUT);
    pinMode(leftSpeed, OUTPUT);
    pinMode(rightDirection, OUTPUT);
    pinMode(rightSpeed, OUTPUT);
    drive(0, 0);
  }

  // Each side from -100 (full reverse) to 100 (full forward).
  void drive(int left, int right) {
    set(leftDirection, leftSpeed, left);
    set(rightDirection, rightSpeed, right);
  }

 private:
  static void set(uint8_t direction, uint8_t speed, int percent) {
    digitalWrite(direction, percent >= 0 ? HIGH : LOW);
    analogWrite(speed, map(abs(percent), 0, 100, 0, 255));
  }

  uint8_t leftDirection, leftSpeed, rightDirection, rightSpeed;
};

// The four motors of an Acebott ESP32 car, such as the QD001, on its ESP32 Car Shield. The shield sets each
// motor's direction through a shift register, and has one speed (PWM) pin for each side of the car. With
// mecanum wheels fitted the car can also slide sideways.
class AVAAcebottMotors {
 public:
  void begin() {
    pinMode(OUTPUT_OFF, OUTPUT);
    digitalWrite(OUTPUT_OFF, HIGH);
    pinMode(DATA, OUTPUT);
    pinMode(CLOCK, OUTPUT);
    pinMode(LATCH, OUTPUT);
    pinMode(LEFT_SPEED, OUTPUT);
    pinMode(RIGHT_SPEED, OUTPUT);
    drive(0, 0);
    digitalWrite(OUTPUT_OFF, LOW);
  }

  // Each side from -100 (full reverse) to 100 (full forward).
  void drive(int left, int right) {
    uint8_t directions = 0;
    if (left > 0) directions |= LEFT_FORWARD;
    if (left < 0) directions |= LEFT_BACKWARD;
    if (right > 0) directions |= RIGHT_FORWARD;
    if (right < 0) directions |= RIGHT_BACKWARD;
    set(directions, left, right);
  }

  // Sideways without turning, from -100 (full speed left) to 100 (full speed right). Needs mecanum wheels.
  // If the car slides the wrong way, swap SLIDE_LEFT and SLIDE_RIGHT.
  void slide(int right) {
    uint8_t directions = 0;
    if (right > 0) directions = SLIDE_RIGHT;
    if (right < 0) directions = SLIDE_LEFT;
    set(directions, right, right);
  }

 private:
  static void set(uint8_t directions, int leftPercent, int rightPercent) {
    digitalWrite(LATCH, LOW);
    shiftOut(DATA, CLOCK, MSBFIRST, directions);
    digitalWrite(LATCH, HIGH);
    analogWrite(LEFT_SPEED, map(abs(leftPercent), 0, 100, 0, 255));
    analogWrite(RIGHT_SPEED, map(abs(rightPercent), 0, 100, 0, 255));
  }

  // ESP32 pins, fixed by the shield.
  static const uint8_t DATA = 5, OUTPUT_OFF = 16, LATCH = 17, CLOCK = 18;
  // If the car steers with its front and back wheels instead of its left and right, the shield pairs the
  // motors differently from what is assumed here.
  static const uint8_t LEFT_SPEED = 19, RIGHT_SPEED = 23;

  // One bit for each motor and direction: M1 and M2 are on the left, M3 and M4 on the right.
  static const uint8_t LEFT_FORWARD = 0x80 | 0x20, LEFT_BACKWARD = 0x40 | 0x10;
  static const uint8_t RIGHT_FORWARD = 0x02 | 0x01, RIGHT_BACKWARD = 0x04 | 0x08;
  // To slide, the two wheels on each side turn opposite ways. These are the kit's own values.
  static const uint8_t SLIDE_LEFT = 0x40 | 0x20 | 0x02 | 0x08, SLIDE_RIGHT = 0x80 | 0x10 | 0x04 | 0x01;
};

#endif
