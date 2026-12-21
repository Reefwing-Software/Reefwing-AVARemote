// AVA robot for boards whose Bluetooth arrives as serial data:
//   - DFRobot Bluno and Romeo BLE: nothing to wire, leave the settings as they are.
//   - UNO or Nano with an HM-10 module, such as Jaycar XC4382: set USE_HM10 to 1.
//
// The built-in LED is on while the robot is told to move, so this can be tested without motors.

#include <AVARemote.h>

#define USE_HM10 0

#if USE_HM10
// The module's TXD goes to pin 10 and its RXD to pin 11. Pins 0 and 1 stay free for uploading.
#include <SoftwareSerial.h>
SoftwareSerial bluetooth(10, 11);
const long BLUETOOTH_BAUD = 9600;
#else
#define bluetooth Serial
const long BLUETOOTH_BAUD = 115200;
#endif

// Left direction, left speed, right direction, right speed. These suit the Romeo BLE.
// If the robot turns the wrong way, swap the two pairs.
AVAMotors motors(4, 5, 7, 6);

ava_robot robot;

void setMotors(void *, int left, int right) {
  motors.drive(left, right);
  digitalWrite(LED_BUILTIN, left != 0 || right != 0 ? HIGH : LOW);
}

// Replies wait until the app has been quiet for a moment, because SoftwareSerial cannot receive while
// it sends, and a command must never be lost to a reply.
const unsigned long QUIET_MS = 5;
char replies[96];
size_t replyLength = 0;
unsigned long lastByteAt = 0;

void reply(void *, const char *text) {
  while (*text != '\0' && replyLength < sizeof(replies)) replies[replyLength++] = *text++;
}

void sendReplies() {
  if (replyLength == 0 || millis() - lastByteAt < QUIET_MS) return;
  size_t sent = 0;
  // Stop between bytes if a command arrives, and send the rest later.
  while (sent < replyLength && bluetooth.available() == 0) bluetooth.write(replies[sent++]);
  memmove(replies, replies + sent, replyLength - sent);
  replyLength -= sent;
}

void startTask(void *, int number) {
  // Add your own behaviour for tasks 0 to 9 here.
  (void)number;
}

// The app's custom commands arrive here, one byte at a time: every byte that is not an AVA command.
void customCommand(void *, uint8_t byte) {
  // Add your own commands here, such as: if (byte == 'h') soundHorn();
  (void)byte;
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  motors.begin();
  bluetooth.begin(BLUETOOTH_BAUD);
  ava_init(&robot, {nullptr, setMotors, reply, startTask, nullptr, customCommand});
}

void loop() {
  while (bluetooth.available() > 0) {
    lastByteAt = millis();
    ava_receive(&robot, bluetooth.read(), millis());
  }
  ava_tick(&robot, millis());

  // To chart a reading in the app, report it from here, at most a few times a second. For example:
  //   static unsigned long reportedAt = 0;
  //   if (millis() - reportedAt >= 1000) {
  //     reportedAt = millis();
  //     avaReport(robot, "battery", analogRead(A0) * 0.0049, "V");
  //   }

  sendReplies();
}
