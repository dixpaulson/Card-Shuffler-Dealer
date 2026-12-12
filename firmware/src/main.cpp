// Card dealer firmware (prototype): rotate the turret and deal one card at a time.
//
// ESP32 + NimBLE. Commands and replies follow docs/protocol.md: plain text lines
// over the Nordic UART Service, or over USB serial at 115200 baud.
//
// Everything runs as a non-blocking state machine in loop(), so the turret
// stepper keeps stepping smoothly and STOP is handled straight away.

#include <AccelStepper.h>
#include <algorithm>
#include <cmath>
#include <Arduino.h>
#include <NimBLEDevice.h>

#include "config.h"
#include "dealer_logic.h"

using namespace dealer;

// ---------------------------------------------------------------- state

enum class State : uint8_t { Idle, Homing, Moving, Feeding };
enum class FeedPhase : uint8_t { WaitLeading, WaitTrailing, Reverse, Settle };

struct Job {
  bool active = false;
  String verb;            // DEAL, ONE, HOME or ROTATE: echoed in DONE
  bool cards = false;     // true for DEAL / ONE
  int startSeat = 0;      // 0-based
  int total = 0;          // cards in this job
  int dealt = 0;
  bool single = false;    // ONE
};

static AccelStepper turret(AccelStepper::DRIVER, PIN_TURRET_STEP, PIN_TURRET_DIR);
static Config layout;     // default after power-on: LAYOUT CIRCLE 4
static State state = State::Idle;
static Job job;
static bool homed = false;
static Job pendingAfterHome;  // a DEAL / ONE that arrived before the turret was homed
static FeedPhase feedPhase = FeedPhase::WaitLeading;
static uint32_t phaseStartMs = 0;
static int currentSeat = 0;   // 0-based seat for the card being dealt
static int lastDealt = 0;     // CARDS value in STATE

// ---------------------------------------------------------------- output

static NimBLECharacteristic* txChar = nullptr;
static QueueHandle_t cmdQueue = nullptr;
constexpr size_t kCmdLen = 64;

static void send(const String& line) {
  Serial.println(line);
  if (txChar) {
    String out = line + "\n";
    txChar->setValue(reinterpret_cast<const uint8_t*>(out.c_str()), out.length());
    txChar->notify();
  }
}

static float turretDeg() { return stepsToDeg(turret.currentPosition(), STEPS_PER_TURRET_REV); }

static void sendState() {
  const char* s = "idle";
  if (state == State::Homing || (state == State::Moving && !job.cards)) s = "rotating";
  else if (state != State::Idle) s = "dealing";
  float a = std::fmod(turretDeg(), 360.0f);
  if (a < 0) a += 360.0f;
  String line = String("STATE ") + s + " LAYOUT " + modeName(layout.mode) + " " + String(layout.players);
  if (layout.mode == Mode::Arc) line += " SPAN " + String(layout.arcDeg);
  line += " ANGLE " + String(static_cast<int>(a + 0.5f) % 360);
  line += " CARDS " + String(job.active && job.cards ? job.dealt : lastDealt);
  send(line);
}

static void sendErr(const char* code, const String& why) { send(String("ERR ") + code + " " + why); }

// ---------------------------------------------------------------- BLE

class RxCallbacks : public NimBLECharacteristicCallbacks {
  // Runs in the BLE task: only copy the text into a queue for loop() to handle.
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    const NimBLEAttValue& v = c->getValue();
    char buf[kCmdLen] = {0};
    memcpy(buf, v.data(), std::min<size_t>(v.length(), kCmdLen - 1));
    xQueueSend(cmdQueue, buf, 0);
  }
};

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo&) override { digitalWrite(PIN_STATUS_LED, HIGH); }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
    digitalWrite(PIN_STATUS_LED, LOW);
    NimBLEDevice::startAdvertising();  // let the phone reconnect
  }
};

static void setupBle() {
  cmdQueue = xQueueCreate(8, kCmdLen);
  NimBLEDevice::init(BLE_DEVICE_NAME);
  NimBLEDevice::setMTU(185);  // room for a full STATE line in one notification

  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  NimBLEService* svc = server->createService(BLE_SERVICE_UUID);
  NimBLECharacteristic* rx =
      svc->createCharacteristic(BLE_RX_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  rx->setCallbacks(new RxCallbacks());
  txChar = svc->createCharacteristic(BLE_TX_UUID, NIMBLE_PROPERTY::NOTIFY);
  svc->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->setName(BLE_DEVICE_NAME);
  adv->addServiceUUID(BLE_SERVICE_UUID);
  adv->enableScanResponse(true);
  adv->start();
}

// ---------------------------------------------------------------- motors

static void feedMotor(int pwm) {  // >0 forward, <0 reverse, 0 coast
  analogWrite(PIN_FEED_IN1, pwm > 0 ? pwm : 0);
  analogWrite(PIN_FEED_IN2, pwm < 0 ? -pwm : 0);
}

static bool cardInSlot() { return digitalRead(PIN_CARD_SENSOR) == CARD_SENSOR_BLOCKED; }
static bool atHome() { return digitalRead(PIN_HOME_SENSOR) == HOME_ACTIVE_LEVEL; }

static void turretGoTo(float deg) {
  float target = planTurretAngle(turretDeg(), deg, TURRET_WIND_LIMIT_DEG);
  turret.setMaxSpeed(TURRET_MAX_SPEED_DEG_S * STEPS_PER_TURRET_REV / 360.0f);
  turret.moveTo(degToSteps(target, STEPS_PER_TURRET_REV));
}

static void endJob() {
  if (job.cards) lastDealt = job.dealt;
  job = Job();
  state = State::Idle;
}

static void fail(const char* code, const String& why) {
  feedMotor(0);
  turret.stop();
  pendingAfterHome = Job();
  endJob();
  sendErr(code, why);
}

// ---------------------------------------------------------------- jobs

static void startHoming() {
  homed = false;
  digitalWrite(PIN_TURRET_ENABLE, LOW);
  turret.setMaxSpeed(TURRET_HOMING_DEG_S * STEPS_PER_TURRET_REV / 360.0f);
  // Search up to 1.1 turns. If we start on the magnet, the first reading ends it.
  turret.move(degToSteps(396.0f, STEPS_PER_TURRET_REV));
  state = State::Homing;
}

static void startNextCard() {
  if (job.dealt >= job.total) {
    send("DONE " + job.verb);
    endJob();
    turretGoTo(seatAngleDeg(layout, 0));  // park facing seat 1
    return;
  }
  currentSeat = job.single ? job.startSeat : (job.startSeat + job.dealt) % layout.players;
  turretGoTo(seatAngleDeg(layout, currentSeat));
  state = State::Moving;
}

static void beginCards(const Job& j) {
  job = j;
  job.active = true;
  if (!homed) {  // home first, then carry on with this job
    pendingAfterHome = job;
    job = Job();
    job.active = true;
    job.verb = "HOME";
    startHoming();
    return;
  }
  startNextCard();
}

static void beginFeed() {
  feedPhase = FeedPhase::WaitLeading;
  phaseStartMs = millis();
  feedMotor(FEED_PWM_FORWARD);
  state = State::Feeding;
}

static void cardDone() {
  job.dealt++;
  int seat = currentSeat + 1;
  int countForSeat = job.single ? 1 : (job.dealt - 1) / layout.players + 1;
  send("CARD " + String(seat) + " " + String(countForSeat));
  startNextCard();
}

// Called every loop while Feeding.
static void updateFeed() {
  uint32_t elapsed = millis() - phaseStartMs;
  auto next = [&](FeedPhase p) { feedPhase = p; phaseStartMs = millis(); };

  switch (feedPhase) {
    case FeedPhase::WaitLeading:
      if (!FEED_SENSOR_ENABLED) {
        if (elapsed >= FEED_BLIND_RUN_MS) { feedMotor(-FEED_PWM_REVERSE); next(FeedPhase::Reverse); }
      } else if (cardInSlot()) {
        next(FeedPhase::WaitTrailing);
      } else if (elapsed > FEED_LEADING_TIMEOUT_MS) {
        fail("E5", "out of cards (no card reached the sensor)");
      }
      break;
    case FeedPhase::WaitTrailing:
      if (!cardInSlot()) { feedMotor(-FEED_PWM_REVERSE); next(FeedPhase::Reverse); }
      else if (elapsed > FEED_TRAILING_TIMEOUT_MS) fail("E4", "jam: card did not leave");
      break;
    case FeedPhase::Reverse:
      if (elapsed >= FEED_REVERSE_MS) { feedMotor(0); next(FeedPhase::Settle); }
      break;
    case FeedPhase::Settle:
      if (elapsed >= FEED_SETTLE_MS) cardDone();
      break;
  }
}

// ---------------------------------------------------------------- commands

static void handleCommand(const std::string& line) {
  Command c = parseCommand(line);
  if (c.type == CmdType::Invalid) {
    sendErr(c.errCode, c.error.c_str());
    return;
  }
  if (c.type == CmdType::Status) { sendState(); return; }
  if (c.type == CmdType::Stop) {
    feedMotor(0);
    turret.stop();  // decelerates to a stop
    pendingAfterHome = Job();
    endJob();
    send("OK STOP");
    send("DONE STOP");
    return;
  }
  if (job.active) { sendErr("E3", "busy, send STOP first"); return; }

  switch (c.type) {
    case CmdType::Shuffle:
      sendErr("E1", "shuffler not built yet");
      return;
    case CmdType::Layout:
      layout.mode = c.mode;
      layout.players = c.players;
      if (c.mode == Mode::Arc) layout.arcDeg = c.span;
      layout = sanitize(layout);
      send("OK LAYOUT");
      send("DONE LAYOUT");
      return;
    case CmdType::Home:
      send("OK HOME");
      job.active = true;
      job.verb = "HOME";
      startHoming();
      return;
    case CmdType::Rotate:
      if (!homed) { sendErr("E6", "not homed, send HOME first"); return; }
      send("OK ROTATE");
      job.active = true;
      job.verb = "ROTATE";
      turretGoTo(static_cast<float>(c.deg));
      state = State::Moving;
      return;
    case CmdType::Deal: {
      if (c.seat > layout.players) { sendErr("E2", "start seat is past the last seat"); return; }
      Job j;
      j.verb = "DEAL";
      j.cards = true;
      j.startSeat = c.seat - 1;
      j.total = c.count * layout.players;
      send("OK DEAL");
      beginCards(j);
      return;
    }
    case CmdType::One: {
      if (c.seat > layout.players) { sendErr("E2", "seat is past the last seat"); return; }
      Job j;
      j.verb = "ONE";
      j.cards = true;
      j.single = true;
      j.startSeat = c.seat - 1;
      j.total = 1;
      send("OK ONE");
      beginCards(j);
      return;
    }
    default:
      return;
  }
}

static void readSerial() {
  static char buf[kCmdLen];
  static size_t len = 0;
  while (Serial.available()) {
    char ch = static_cast<char>(Serial.read());
    if (ch == '\n' || ch == '\r') {
      if (len > 0) {
        buf[len] = '\0';
        handleCommand(buf);
        len = 0;
      }
    } else if (len < kCmdLen - 1) {
      buf[len++] = ch;
    }
  }
}

// ---------------------------------------------------------------- setup / loop

void setup() {
  Serial.begin(115200);
  pinMode(PIN_STATUS_LED, OUTPUT);
  pinMode(PIN_TURRET_ENABLE, OUTPUT);
  digitalWrite(PIN_TURRET_ENABLE, LOW);
  pinMode(PIN_HOME_SENSOR, INPUT_PULLUP);
  pinMode(PIN_CARD_SENSOR, INPUT_PULLUP);
  pinMode(PIN_FEED_IN1, OUTPUT);
  pinMode(PIN_FEED_IN2, OUTPUT);
  feedMotor(0);

  turret.setPinsInverted(TURRET_INVERT_DIR, false, false);
  turret.setAcceleration(TURRET_ACCEL_DEG_S2 * STEPS_PER_TURRET_REV / 360.0f);

  setupBle();
  Serial.println("Card dealer ready, advertising as " BLE_DEVICE_NAME);
}

void loop() {
  char buf[kCmdLen];
  while (xQueueReceive(cmdQueue, buf, 0) == pdTRUE) handleCommand(buf);
  readSerial();

  turret.run();

  switch (state) {
    case State::Homing:
      if (atHome()) {
        turret.setCurrentPosition(degToSteps(-HOME_OFFSET_DEG, STEPS_PER_TURRET_REV));
        homed = true;
        send("DONE HOME");
        endJob();
        if (pendingAfterHome.active) {
          Job j = pendingAfterHome;
          pendingAfterHome = Job();
          beginCards(j);
        } else {
          turretGoTo(0);
        }
      } else if (turret.distanceToGo() == 0) {
        fail("E6", "home sensor not found");
      }
      break;
    case State::Moving:
      if (turret.distanceToGo() == 0) {
        if (job.cards) beginFeed();
        else { send("DONE " + job.verb); endJob(); }
      }
      break;
    case State::Feeding:
      updateFeed();
      break;
    default:
      break;
  }
}
