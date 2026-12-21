// AVA robot for boards with built-in Bluetooth LE:
//   - Arduino UNO R4 WiFi and Nano 33 BLE: install the ArduinoBLE library first.
//   - Seeed XIAO ESP32S3 and other ESP32 boards: fit the antenna. No library to install.
//   - Raspberry Pi Pico 2 W: use the "Raspberry Pi Pico/RP2040/RP2350" board package by Earle Philhower,
//     and choose Tools > IP/Bluetooth Stack > "IPv4 + Bluetooth". No library to install.
//   - Acebott ESP32 car, such as the QD001: set USE_ACEBOTT_CAR to 1 and choose the board "ESP32 Dev Module".
//
// The built-in LED is on while the robot is told to move, so this can be tested without motors. On the
// Acebott car the two headlights do that instead, and task 6 blinks them in turn.

// Very old copies of the ESP32 board package lack what this sketch needs.
#if defined(ARDUINO_ARCH_ESP32) && ESP_ARDUINO_VERSION_MAJOR < 3
#error "This ESP32 board package is too old. Install esp32 by Espressif Systems, version 3 or later, in Boards Manager, and choose the board from Tools > Board > esp32."
#endif

#include <AVARemote.h>

#define USE_ACEBOTT_CAR 0

// The Pico 2 W with its usual board package. The Arduino Nano RP2040 Connect uses ArduinoBLE instead.
#if defined(ARDUINO_ARCH_RP2040) && !defined(ARDUINO_ARCH_MBED)
#define AVA_PICO_W 1
#endif

// Included up here because the Arduino builder declares the functions below near the top of the file.
#if defined(AVA_PICO_W)
#if !defined(PICO_CYW43_SUPPORTED) && !defined(ESPHOST_BT)
#error "This board has no Bluetooth. Use a Pico 2 W, or the SerialRobot sketch with an HM-10 module."
#elif !defined(ENABLE_BLE)
#error "Bluetooth is switched off. Choose Tools > IP/Bluetooth Stack > IPv4 + Bluetooth."
#endif
#include <BLE.h>
#include <BluetoothLock.h>
#include <btstack.h>
#elif !defined(ARDUINO_ARCH_ESP32)
#include <ArduinoBLE.h>
#endif

// The name shown in the app. Keep it to 20 characters.
const char ROBOT_NAME[] = "AVA Robot";

// Left direction, left speed, right direction, right speed.
// These boards other than the UNO R4 WiFi use 3.3 V, so check that your motor driver accepts that.
#if USE_ACEBOTT_CAR
// The car's shield fixes the pins, so there are none to set.
AVAAcebottMotors motors;
#elif defined(ARDUINO_XIAO_ESP32S3)
AVAMotors motors(D0, D1, D2, D3);
#else
AVAMotors motors(4, 5, 7, 6);
#endif

// The LED that shows the robot is moving. A plain ESP32 board has no named LED, but most have one on pin 2.
#if defined(LED_BUILTIN)
const int LED_PIN = LED_BUILTIN;
#else
const int LED_PIN = 2;
#endif

// The LED on the XIAO lights when its pin is low.
#if defined(ARDUINO_XIAO_ESP32S3)
const int LED_ON = LOW;
#else
const int LED_ON = HIGH;
#endif

#if USE_ACEBOTT_CAR
// The car's headlights, and the task that blinks them.
const int LEFT_LED_PIN = 2;
const int RIGHT_LED_PIN = 12;
const int BLINK_TASK = 6;
const uint32_t BLINK_MS = 300;
bool isBlinking = false;
bool isMoving = false;
#endif

ava_robot robot;

// Implemented once for each Bluetooth library, below.
void startBluetooth();
void pollBluetooth();
void sendToApp(const uint8_t *data, size_t length);

// Replies are gathered into one Bluetooth message for each line.
char line[21];
size_t lineLength = 0;

void flushReply() {
  if (lineLength > 0) sendToApp(reinterpret_cast<const uint8_t *>(line), lineLength);
  lineLength = 0;
}

void reply(void *, const char *text) {
  for (; *text != '\0'; text++) {
    line[lineLength++] = *text;
    if (*text == '\n' || lineLength == 20) flushReply();
  }
}

#if USE_ACEBOTT_CAR

void showMoving(bool moving) { isMoving = moving; }

// Called on every pass of loop(), so a task like this one never has to wait.
void updateHeadlights() {
  // While blinking, the lights take turns. Otherwise both are on while the car is told to move.
  const bool isLeftTurn = (millis() / BLINK_MS) % 2 == 0;
  digitalWrite(LEFT_LED_PIN, isBlinking ? isLeftTurn : isMoving);
  digitalWrite(RIGHT_LED_PIN, isBlinking ? !isLeftTurn : isMoving);
}

void startTask(void *, int number) {
  // Choosing the task again stops the blinking.
  if (number != BLINK_TASK) return;
  isBlinking = !isBlinking;
  reply(nullptr, isBlinking ? "Headlights blinking\r\n" : "Headlights steady\r\n");
}

// Mecanum wheels let the car slide sideways. Having this is what puts the slide controls in the app.
void slideSideways(void *, int right) {
  motors.slide(right);
  showMoving(true);
}

#else

void showMoving(bool moving) { digitalWrite(LED_PIN, moving ? LED_ON : !LED_ON); }

void startTask(void *, int number) {
  // Add your own behaviour for tasks 0 to 9 here.
  (void)number;
}

#endif

void setMotors(void *, int left, int right) {
  motors.drive(left, right);
  showMoving(left != 0 || right != 0);
}

// The app's custom commands arrive here, one byte at a time: every byte that is not an AVA command.
void customCommand(void *, uint8_t byte) {
  // Add your own commands here, such as: if (byte == 'h') soundHorn();
  (void)byte;
}

void setup() {
  Serial.begin(115200);
  motors.begin();
#if USE_ACEBOTT_CAR
  pinMode(LEFT_LED_PIN, OUTPUT);
  pinMode(RIGHT_LED_PIN, OUTPUT);
  ava_init(&robot, {nullptr, setMotors, reply, startTask, slideSideways, customCommand});
  // Naming a task puts it in the app's Tasks list.
  ava_name_task(&robot, BLINK_TASK, "Blink Headlights");
#else
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, !LED_ON);
  ava_init(&robot, {nullptr, setMotors, reply, startTask, nullptr, customCommand});
#endif
  startBluetooth();
}

void loop() {
  pollBluetooth();
  ava_tick(&robot, millis());
#if USE_ACEBOTT_CAR
  updateHeadlights();
#endif

  // To chart a reading in the app, report it from here, at most a few times a second. For example:
  //   static unsigned long reportedAt = 0;
  //   if (millis() - reportedAt >= 1000) {
  //     reportedAt = millis();
  //     avaReport(robot, "battery", analogRead(A0) * 0.0049, "V");
  //   }
}

// The Nordic UART service, the usual choice for serial data on boards like these.
#define UART_SERVICE "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define UART_FROM_APP "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define UART_TO_APP "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

#if defined(ARDUINO_ARCH_ESP32) && ESP_ARDUINO_VERSION_MAJOR >= 4

// Version 4 of the ESP32 board package replaced its Bluetooth library. The new one has this service built in.
#include <BLE.h>

BLEStream app;
bool wasConnected = false;

void startBluetooth() {
  while (!app.begin(ROBOT_NAME)) {
    Serial.println("Bluetooth did not start.");
    delay(2000);
  }
}

void pollBluetooth() {
  const bool isConnected = app.isConnected();
  if (wasConnected && !isConnected) {
    while (app.available() > 0) app.read();
    ava_link_lost(&robot);
  }
  wasConnected = isConnected;
  while (app.available() > 0) ava_receive(&robot, app.read(), millis());
}

void sendToApp(const uint8_t *data, size_t length) { app.write(data, length); }

#elif defined(ARDUINO_ARCH_ESP32)

#include <BLEDevice.h>
#include <BLEServer.h>
#if !defined(CONFIG_NIMBLE_ENABLED)
#include <BLE2902.h>
#endif

BLECharacteristic *toApp = nullptr;
QueueHandle_t received = nullptr;
volatile bool isConnected = false;
bool wasConnected = false;

// Bluetooth runs on another task, so bytes cross to loop() through a queue.
class FromApp : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) override {
    const String value = characteristic->getValue();
    for (size_t i = 0; i < value.length(); i++) {
      const uint8_t byte = value[i];
      xQueueSend(received, &byte, 0);
    }
  }
};

class Connection : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { isConnected = true; }
  void onDisconnect(BLEServer *) override { isConnected = false; }
};

void startBluetooth() {
  received = xQueueCreate(256, 1);
  BLEDevice::init(ROBOT_NAME);
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new Connection());
  BLEService *service = server->createService(UART_SERVICE);
  toApp = service->createCharacteristic(UART_TO_APP, BLECharacteristic::PROPERTY_NOTIFY);
#if !defined(CONFIG_NIMBLE_ENABLED)
  // Marked for removal, but notifications need it on boards that still use the older Bluetooth stack.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
  toApp->addDescriptor(new BLE2902());
#pragma GCC diagnostic pop
#endif
  BLECharacteristic *fromApp = service->createCharacteristic(
      UART_FROM_APP, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  fromApp->setCallbacks(new FromApp());
  service->start();
  BLEDevice::getAdvertising()->addServiceUUID(UART_SERVICE);
  BLEDevice::getAdvertising()->setScanResponse(true);
  BLEDevice::startAdvertising();
}

void pollBluetooth() {
  if (wasConnected && !isConnected) {
    xQueueReset(received);
    ava_link_lost(&robot);
    delay(100);  // Let the old connection close before advertising again.
    BLEDevice::startAdvertising();
  }
  wasConnected = isConnected;
  uint8_t byte;
  while (xQueueReceive(received, &byte, 0) == pdTRUE) ava_receive(&robot, byte, millis());
}

void sendToApp(const uint8_t *data, size_t length) {
  if (!isConnected) return;
  toApp->setValue(const_cast<uint8_t *>(data), length);
  toApp->notify();
}

#elif defined(AVA_PICO_W)

// Replies wait here until Bluetooth is ready for each one. The board package's own serial service keeps only
// the newest reply when several are sent at once, which would lose lines such as "$ava=2".
class ToApp : public BLECharacteristic {
public:
  ToApp() : BLECharacteristic(BLEUUID(UART_TO_APP), BLERead | BLENotify) {}

  // Call with Bluetooth locked.
  void send(const uint8_t *data, size_t length) {
    const uint8_t next = (head + 1) % COUNT;
    if (con_handle == 0 || !_notificationEnabled || next == tail || length > sizeof(waiting[0].data)) return;
    memcpy(waiting[head].data, data, length);
    waiting[head].length = length;
    head = next;
    askToSend();
  }

protected:
  void disconnected() override {
    BLECharacteristic::disconnected();
    head = tail = 0;
    isAsking = false;
  }

private:
  static const uint8_t COUNT = 16;
  struct {
    uint8_t length;
    uint8_t data[20];
  } waiting[COUNT];
  uint8_t head = 0;
  uint8_t tail = 0;
  bool isAsking = false;
  btstack_context_callback_registration_t ready;

  void askToSend() {
    if (isAsking || head == tail) return;
    ready.callback = &sendNext;
    ready.context = this;
    isAsking = att_server_register_can_send_now_callback(&ready, con_handle) == ERROR_CODE_SUCCESS;
  }

  // Called by Bluetooth when it has room for one message.
  static void sendNext(void *context) {
    ToApp *self = static_cast<ToApp *>(context);
    self->isAsking = false;
    if (self->head == self->tail || self->con_handle == 0) return;
    att_server_notify(self->con_handle, self->_valueHandle, self->waiting[self->tail].data,
                      self->waiting[self->tail].length);
    self->tail = (self->tail + 1) % COUNT;
    self->askToSend();
  }
};

BLEService uart(BLEUUID(UART_SERVICE));
BLECharacteristic fromApp(BLEUUID(UART_FROM_APP), BLEWrite | BLEWriteWithoutResponse);
ToApp toApp;

// Bluetooth runs in the background here, so bytes cross to loop() through this buffer.
uint8_t received[256];
volatile uint8_t receivedHead = 0;
volatile uint8_t receivedTail = 0;
volatile bool isConnected = false;
bool wasConnected = false;

void onWrite(BLECharacteristic *characteristic) {
  const uint8_t *value = static_cast<const uint8_t *>(characteristic->valueData());
  for (size_t i = 0; i < characteristic->valueLen(); i++) {
    const uint8_t next = receivedHead + 1;
    if (next == receivedTail) return;
    received[receivedHead] = value[i];
    receivedHead = next;
  }
}

class Connection : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { isConnected = true; }
  void onDisconnect(BLEServer *) override { isConnected = false; }
};
Connection connection;

// The advertisement has no room for the name beside the service, so the name goes in the scan response.
uint8_t scanResponse[31];

void startBluetooth() {
  fromApp.onWrite(onWrite);
  uart.addCharacteristic(&fromApp);
  uart.addCharacteristic(&toApp);
  BLE.begin();
  BLE.server()->setName(ROBOT_NAME);
  BLE.server()->setCallbacks(&connection);
  BLE.server()->addService(&uart);
  BLE.startAdvertising();

  const size_t length = min(strlen(ROBOT_NAME), sizeof(scanResponse) - 2);
  scanResponse[0] = length + 1;
  scanResponse[1] = BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME;
  memcpy(scanResponse + 2, ROBOT_NAME, length);
  BluetoothLock lock;
  gap_scan_response_set_data(length + 2, scanResponse);
}

void pollBluetooth() {
  const bool isConnectedNow = isConnected;
  if (wasConnected && !isConnectedNow) {
    receivedTail = receivedHead;
    ava_link_lost(&robot);
  }
  wasConnected = isConnectedNow;
  while (receivedTail != receivedHead) {
    const uint8_t byte = received[receivedTail];
    receivedTail = receivedTail + 1;
    ava_receive(&robot, byte, millis());
  }
}

void sendToApp(const uint8_t *data, size_t length) {
  BluetoothLock lock;
  toApp.send(data, length);
}

#else

BLEService uart(UART_SERVICE);
BLECharacteristic fromApp(UART_FROM_APP, BLEWrite | BLEWriteWithoutResponse, 20);
BLECharacteristic toApp(UART_TO_APP, BLENotify, 20);

// Bytes wait here because a reply must not be sent from inside a Bluetooth callback.
uint8_t received[128];
uint8_t receivedHead = 0;
uint8_t receivedTail = 0;

void onWrite(BLEDevice, BLECharacteristic characteristic) {
  for (int i = 0; i < characteristic.valueLength(); i++) {
    const uint8_t next = (receivedHead + 1) % sizeof(received);
    if (next == receivedTail) return;
    received[receivedHead] = characteristic.value()[i];
    receivedHead = next;
  }
}

void onDisconnect(BLEDevice) {
  receivedTail = receivedHead;
  ava_link_lost(&robot);
}

void startBluetooth() {
  while (!BLE.begin()) {
    Serial.println("Bluetooth did not start. On the UNO R4 WiFi, update the connectivity firmware.");
    delay(2000);
  }
  BLE.setLocalName(ROBOT_NAME);
  BLE.setDeviceName(ROBOT_NAME);
  BLE.setAdvertisedService(uart);
  uart.addCharacteristic(fromApp);
  uart.addCharacteristic(toApp);
  BLE.addService(uart);
  fromApp.setEventHandler(BLEWritten, onWrite);
  BLE.setEventHandler(BLEDisconnected, onDisconnect);
  BLE.advertise();
}

void pollBluetooth() {
  BLE.poll();
  while (receivedTail != receivedHead) {
    const uint8_t byte = received[receivedTail];
    receivedTail = (receivedTail + 1) % sizeof(received);
    ava_receive(&robot, byte, millis());
  }
}

void sendToApp(const uint8_t *data, size_t length) { toApp.writeValue(data, length); }

#endif
