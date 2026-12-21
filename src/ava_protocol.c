#include "ava_protocol.h"

#include <stddef.h>

// Turns use a fixed, gentler speed, as the original sketch did.
#define TURN_SPEED 40

static void say(ava_robot *robot, const char *text) { robot->callbacks.reply(robot->callbacks.context, text); }

// Writes text, a number from 0 to 100, then more text. Small enough for an UNO without printf.
static void say_number(ava_robot *robot, const char *before, int number, const char *after) {
  char digits[4];
  int at = 3;
  digits[3] = '\0';
  do {
    digits[--at] = (char)('0' + number % 10);
    number /= 10;
  } while (number > 0 && at > 0);
  say(robot, before);
  say(robot, &digits[at]);
  say(robot, after);
}

static void set_motors(ava_robot *robot, int left, int right) {
  robot->left = left;
  robot->right = right;
  robot->sideways = 0;
  robot->callbacks.motors(robot->callbacks.context, left, right);
}

static void halt(ava_robot *robot) {
  robot->is_protected = false;
  robot->waiting = 0;
  robot->has_first = false;
  set_motors(robot, 0, 0);
}

static void heard_app(ava_robot *robot, uint32_t now_ms) {
  robot->has_heard = true;
  robot->heard_at = now_ms;
}

// A move is unprotected at first unless the app was heard lately, so AVA 1.5, which never sends ~, can
// still drive.
static void move(ava_robot *robot, int left, int right, uint32_t now_ms) {
  robot->is_protected = robot->has_heard && now_ms - robot->heard_at < AVA_APP_MS;
  if (robot->is_protected) robot->heard_at = now_ms;
  set_motors(robot, left, right);
}

static void set_speed(ava_robot *robot, int percent) {
  robot->speed = percent;
  say_number(robot, "Set speed ", percent, "%\r\n");
}

static void run_task(ava_robot *robot, int number) {
  static const char *const names[] = {"Status", "Remote", "Patrol", "Follow IR", "Avoid IR", "Find IR"};
  const char *const name = robot->task_names[number];
  say_number(robot, "T", number, ": ");
  say(robot, name != NULL ? name : number < 6 ? names[number] : "Custom");
  say(robot, "\r\n");
  if (robot->callbacks.task != NULL) robot->callbacks.task(robot->callbacks.context, number);
}

// Tells the app which protocol this is, at most once every couple of seconds.
static void say_hello(ava_robot *robot, uint32_t now_ms) {
  if (robot->has_said_hello && now_ms - robot->hello_at < AVA_HELLO_MS) return;
  robot->has_said_hello = true;
  robot->hello_at = now_ms;
  say(robot, "$ava=2\r\n");
  say_number(robot, "$speed=", robot->speed, "\r\n");
  if (robot->callbacks.slide != NULL) say(robot, "$slide=1\r\n");
  for (int number = 0; number < AVA_TASK_COUNT; number++) {
    if (robot->task_names[number] == NULL) continue;
    say_number(robot, "$task=", number, " ");
    say(robot, robot->task_names[number]);
    say(robot, "\r\n");
  }
}

// A robot that cannot slide ignores the command. One that can says hello, because the app may send
// this before any other command.
static void slide(ava_robot *robot, int sideways, uint32_t now_ms) {
  if (robot->callbacks.slide == NULL) return;
  if (sideways == 0) {
    set_motors(robot, 0, 0);
  } else {
    robot->left = 0;
    robot->right = 0;
    robot->sideways = sideways;
    robot->callbacks.slide(robot->callbacks.context, sideways);
  }
  robot->is_protected = true;
  heard_app(robot, now_ms);
  say_hello(robot, now_ms);
}

// Returns true when the command deserves a hello after its reply.
static bool command(ava_robot *robot, uint8_t byte, uint32_t now_ms) {
  const int speed = robot->speed;
  switch (byte) {
    case 'f':
      move(robot, speed, speed, now_ms);
      say_number(robot, "Forward ", speed, "%\r\n");
      return true;
    case 'b':
      move(robot, -speed, -speed, now_ms);
      say_number(robot, "Backward ", speed, "%\r\n");
      return true;
    case 'l':
      move(robot, -TURN_SPEED, TURN_SPEED, now_ms);
      say(robot, "Turning Left\r\n");
      return true;
    case 'r':
      move(robot, TURN_SPEED, -TURN_SPEED, now_ms);
      say(robot, "Turning Right\r\n");
      return true;
    case 's':
      halt(robot);
      say(robot, "Stopped\r\n");
      return true;
    case 't': say(robot, "Hello\r\n"); return true;
    case 'w': set_speed(robot, 25); return true;
    case 'x': set_speed(robot, 50); return true;
    case 'y': set_speed(robot, 75); return true;
    case 'z': set_speed(robot, 100); return true;
    case '~':
      heard_app(robot, now_ms);
      robot->is_protected = ava_is_moving(robot);
      return false;
    case '!':
    case '@':
    case '#':
      robot->waiting = (char)byte;
      robot->has_first = false;
      robot->message_at = now_ms;
      return false;
    case '\r':
    case '\n': return false;
    default: break;
  }
  if (byte >= '0' && byte <= '9') {
    run_task(robot, byte - '0');
    return true;
  }
  if (robot->callbacks.other != NULL) {
    robot->callbacks.other(robot->callbacks.context, byte);
  } else {
    say(robot, "Unknown Command...\r\n");
  }
  return true;
}

// One motor's share of an @ message: 63 steps each way around 0xC0, as a percentage.
static int motor_percent(uint8_t byte) {
  const int steps = (int)byte - 0xC0;
  return (steps * 100 + (steps < 0 ? -31 : 31)) / 63;
}

void ava_init(ava_robot *robot, ava_callbacks callbacks) {
  const ava_robot empty = {0};
  *robot = empty;
  robot->callbacks = callbacks;
  robot->speed = 25;
}

void ava_name_task(ava_robot *robot, int number, const char *name) {
  if (number >= 0 && number < AVA_TASK_COUNT) robot->task_names[number] = name;
}

void ava_receive(ava_robot *robot, uint8_t byte, uint32_t now_ms) {
  if (robot->waiting != 0 && now_ms - robot->message_at > AVA_MESSAGE_MS) robot->waiting = 0;

  if (robot->waiting == '!') {
    robot->waiting = 0;
    if (byte <= 100) {
      robot->speed = byte;
      say_number(robot, "Set Speed: ", byte, "\r\n");
      say_hello(robot, now_ms);
      return;
    }
    // Not a speed, so the real speed byte was lost. Treat it as a command.
  } else if (robot->waiting == '@') {
    if (byte > 0x80) {
      if (!robot->has_first) {
        robot->first_value = (int8_t)motor_percent(byte);
        robot->has_first = true;
        return;
      }
      robot->waiting = 0;
      set_motors(robot, robot->first_value, motor_percent(byte));
      robot->is_protected = true;
      heard_app(robot, now_ms);
      return;
    }
    robot->waiting = 0;
  } else if (robot->waiting == '#') {
    robot->waiting = 0;
    if (byte > 0x80) {
      slide(robot, motor_percent(byte), now_ms);
      return;
    }
  }

  if (command(robot, byte, now_ms)) say_hello(robot, now_ms);
}

void ava_tick(ava_robot *robot, uint32_t now_ms) {
  if (robot->is_protected && ava_is_moving(robot) && now_ms - robot->heard_at > AVA_FAILSAFE_MS) {
    halt(robot);
    say(robot, "$stop=lost\r\n");
  }
}

void ava_link_lost(ava_robot *robot) {
  halt(robot);
  robot->has_heard = false;
  robot->has_said_hello = false;
}

bool ava_is_moving(const ava_robot *robot) {
  return robot->left != 0 || robot->right != 0 || robot->sideways != 0;
}
