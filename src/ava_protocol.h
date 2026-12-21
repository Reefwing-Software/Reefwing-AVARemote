// The AVA robot protocol, shared by every sketch and by the app's demo robot.
//
// Plain C with no Arduino code, so it can be tested on a computer. Feed it each byte that arrives,
// call ava_tick often, and it calls back to drive the motors and to send replies.
//
// Classic commands, one character each, as used by AVA 1.5:
//   f b l r   move         s        stop
//   w x y z   speed 25, 50, 75, 100%
//   !N        speed N, one raw byte from 0 to 100
//   0 to 9    run a task   t        test message
//
// Added for AVA 2.0:
//   ~         "I am still here". Sent with every move and then several times a second. Once the
//             robot hears it, it stops if the next one is late.
//   @LR       Drive the left and right motors separately. L and R are one byte each, from 0x81 to
//             0xFF, where 0xC0 is stopped. No command uses that range, so if part of the message is
//             lost, the next command is still understood. Protected like ~.
//   #S        Slide sideways without turning, for a robot whose wheels can, such as mecanum wheels. S
//             is one byte like L and R: below 0xC0 slides left, above it right. Protected like ~.
//
// Any other byte is the sketch's own, for the app's custom commands, and goes to the "other" callback.
//
// Lines that start with $ are for the app: $ava=2 names the protocol, $speed=50 the current speed,
// $slide=1 says the robot can slide sideways, $task=6 Blink Headlights names a task the sketch added, and
// $stop=lost says the failsafe stopped the motors. A line with any other name and a number, such as
// $battery=7.4V, is a reading, which the app charts.

#ifndef AVA_PROTOCOL_H
#define AVA_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// How long the motors may run without hearing from the app, once it has said ~.
#define AVA_FAILSAFE_MS 600
// After hearing ~, treat every new move as protected for this long, so a move misheard on a noisy
// serial line cannot run on. Later, an app that never sends ~, such as AVA 1.5, can drive normally.
#define AVA_APP_MS 5000
// How long to wait for the rest of a message before giving up on it.
#define AVA_MESSAGE_MS 150
// The least time between two $ava lines.
#define AVA_HELLO_MS 2000
// Tasks are numbered 0 to 9.
#define AVA_TASK_COUNT 10

typedef struct {
  // Passed back to every callback.
  void *context;
  // Set both motors, each from -100 (full reverse) to 100 (full forward).
  void (*motors)(void *context, int left, int right);
  // Send text to the app.
  void (*reply)(void *context, const char *text);
  // A task was chosen, 0 to 9. May be null.
  void (*task)(void *context, int number);
  // Slide sideways without turning, from -100 (full speed left) to 100 (full speed right). Never
  // called with 0: motors(0, 0) ends a slide. Null for a robot that cannot slide.
  void (*slide)(void *context, int right);
  // A byte that is not an AVA command, for commands of the sketch's own. When null, the robot answers
  // "Unknown Command..." as the original sketch did.
  void (*other)(void *context, uint8_t byte);
} ava_callbacks;

typedef struct {
  ava_callbacks callbacks;
  const char *task_names[AVA_TASK_COUNT];  // Null for a task the sketch has not named.
  uint32_t heard_at;
  uint32_t message_at;
  uint32_t hello_at;
  int left;
  int right;
  int sideways;  // Not zero while sliding. The motors are then both zero.
  int speed;
  char waiting;        // '!', '@' or '#' while the rest of a message is due.
  int8_t first_value;  // The left motor of an unfinished @ message.
  bool has_first;
  bool is_protected;  // Stop this move if the app goes quiet.
  bool has_heard;     // The app has said ~ at least once. heard_at is when.
  bool has_said_hello;
} ava_robot;

// Starts with the motors stopped and speed 25%.
void ava_init(ava_robot *robot, ava_callbacks callbacks);
// Names a task, 0 to 9, so that the app adds it to its list. Call it after ava_init. The name is not
// copied, so it must last: text in quotes does.
void ava_name_task(ava_robot *robot, int number, const char *name);
// Handles one byte from the app. now_ms is a millisecond clock such as millis().
void ava_receive(ava_robot *robot, uint8_t byte, uint32_t now_ms);
// Runs the failsafe. Call it on every pass of loop().
void ava_tick(ava_robot *robot, uint32_t now_ms);
// Stops at once. Call it when the board itself knows that the app disconnected.
void ava_link_lost(ava_robot *robot);
// True while a motor is running, sliding included.
bool ava_is_moving(const ava_robot *robot);

#ifdef __cplusplus
}
#endif

#endif
