// Card dealer firmware (prototype)
//
// ESP32 + NimBLE. The phone writes one text command per BLE write to the
// command characteristic; the dealer answers on the status characteristic.
// Protocol: docs/ble-protocol.md.
//
// Everything runs as a non-blocking state machine in loop(), so the turret
// stepper keeps stepping smoothly and STOP is handled straight away.

#include <AccelStepper.h>
#include <algorithm>
#include <Arduino.h>
#include <NimBLEDevice.h>

#include "config.h"
#include "dealer_logic.h"

using namespace dealer;

// ---------------------------------------------------------------- state

enum class State : uint8_t { Idle, Homing, Moving, Feeding, Done, Stopped, Error };

static const char* stateName(State s) {
  switch (s) {
    case State::Idle: return "IDLE";
    case State::Homing: return "HOMING";
    case State::Moving: return "MOVING";
    case State::Feeding: return "FEEDING";
    case State::Done: return "DONE";
    case State::Stopped: return "STOPPED";
    case State::Error: return "ERROR";
  }
  return "?";
}

enum class FeedPhase : uint8_t { WaitLeading, WaitTrailing, Reverse, Settle };

struct Job {
  bool active = false;
  bool single = false;     // ONE command: deal one card to `singleSeat`
  int singleSeat = 0;      // 0-based
  int total = 0;           // cards in this job
  int dealt = 0;
  bool returnHome = false; // after the last card, swing back to seat 1
};

static AccelStepper turret(AccelStepper::DRIVER, PIN_TURRET_STEP, PIN_TURRET_DIR);
static Config cfg;
static State state = State::Idle;
static Job job;
static bool homed = false;
static bool dealAfterHoming = false;
static FeedPhase feedPhase = FeedPhase::WaitLeading;
static uint32_t phaseStartMs = 0;
static int currentSeat = -1;
static String lastError;

// ---------------------------------------------------------------- BLE plumbing

static NimBLECharacteristic* statusChar = nullptr;
static QueueHandle_t cmdQueue = nullptr;
constexpr size_t kCmdLen = 64;

static void send(const String& line) {
  Serial.println(line);
  if (statusChar) {
    statusChar->setValue(reinterpret_cast<const uint8_t*>(line.c_str()), line.length());
    statusChar->notify();
  }
}

static void sendState() {
  String s = "STATE ";
  s += stateName(state);
  s += " dealt=" + String(job.dealt) + "/" + String(job.total);
  s += " seat=" + String(currentSeat + 1);
  s += " mode=" + String(modeName(cfg.mode));
  s += " players=" + String(cfg.players);
  s += " arc=" + String(cfg.arcDeg);
  s += " cards=" + String(cfg.cardsPerPlayer);
  s += " homed=" + String(homed ? 1 : 0);
  send(s);
}

class CmdCallbacks : public NimBLECharacteristicCallbacks {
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
  NimBLECharacteristic* cmd =
      svc->createCharacteristic(BLE_CMD_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  cmd->setCallbacks(new CmdCallbacks());
  statusChar =
      svc->createCharacteristic(BLE_STATUS_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  statusChar->setValue(std::string("STATE IDLE"));
  svc->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->setName(BLE_DEVICE_NAME);
  adv->addServiceUUID(BLE_SERVICE_UUID);
  adv->enableScanResponse(true);
  adv->start();
}

// ---------------------------------------------------------------- motors

static void feedMotor(int pwm) {  // >0 forward, <0 reverse, 0 coast
  if (pwm > 0) {
    analogWrite(PIN_FEED_IN1, pwm);
    analogWrite(PIN_FEED_IN2, 0);
  } else if (pwm < 0) {
    analogWrite(PIN_FEED_IN1, 0);
    analogWrite(PIN_FEED_IN2, -pwm);
  } else {
    analogWrite(PIN_FEED_IN1, 0);
    analogWrite(PIN_FEED_IN2, 0);
  }
}

static bool cardInSlot() { return digitalRead(PIN_CARD_SENSOR) == CARD_SENSOR_BLOCKED; }
static bool atHome() { return digitalRead(PIN_HOME_SENSOR) == HOME_ACTIVE_LEVEL; }

static float turretDeg() { return stepsToDeg(turret.currentPosition(), STEPS_PER_TURRET_REV); }

static void turretGoTo(float seatDeg) {
  float target = planTurretAngle(turretDeg(), seatDeg, TURRET_WIND_LIMIT_DEG);
  turret.setMaxSpeed(TURRET_MAX_SPEED_DEG_S * STEPS_PER_TURRET_REV / 360.0f);
  turret.moveTo(degToSteps(target, STEPS_PER_TURRET_REV));
}

static void setState(State s) {
  if (s == state) return;
  state = s;
  sendState();
}

static void fail(const String& why) {
  feedMotor(0);
  turret.stop();
  job.active = false;
  dealAfterHoming = false;
  lastError = why;
  send("ERR " + why);
  setState(State::Error);
}

// ---------------------------------------------------------------- jobs

static void startHoming() {
  homed = false;
  digitalWrite(PIN_TURRET_ENABLE, LOW);
  turret.setMaxSpeed(TURRET_HOMING_DEG_S * STEPS_PER_TURRET_REV / 360.0f);
  // Search up to 1.1 turns. If we start on the magnet, the first reading ends it.
  turret.move(degToSteps(396.0f, STEPS_PER_TURRET_REV));
  setState(State::Homing);
}

static int seatForCard(int cardIndex) {
  return job.single ? job.singleSeat : cardIndex % cfg.players;
}

static void startNextCard() {
  if (job.dealt >= job.total) {
    job.active = false;
    if (job.returnHome) turretGoTo(seatAngleDeg(cfg, 0));
    currentSeat = -1;
    setState(State::Done);
    return;
  }
  currentSeat = seatForCard(job.dealt);
  turretGoTo(seatAngleDeg(cfg, currentSeat));
  setState(State::Moving);
}

static void startDeal(bool single, int seat) {
  if (state == State::Homing || job.active) {
    send("ERR busy");
    return;
  }
  cfg = sanitize(cfg);
  job = Job();
  job.active = true;
  job.single = single;
  job.singleSeat = seat;
  job.total = single ? 1 : cfg.players * cfg.cardsPerPlayer;
  job.returnHome = !single;
  if (!homed) {
    dealAfterHoming = true;
    startHoming();
    return;
  }
  startNextCard();
}

static void beginFeed() {
  feedPhase = FeedPhase::WaitLeading;
  phaseStartMs = millis();
  feedMotor(FEED_PWM_FORWARD);
  setState(State::Feeding);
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
        fail("no card fed (deck empty or stuck)");
      }
      break;
    case FeedPhase::WaitTrailing:
      if (!cardInSlot()) { feedMotor(-FEED_PWM_REVERSE); next(FeedPhase::Reverse); }
      else if (elapsed > FEED_TRAILING_TIMEOUT_MS) fail("card jammed in slot");
      break;
    case FeedPhase::Reverse:
      if (elapsed >= FEED_REVERSE_MS) { feedMotor(0); next(FeedPhase::Settle); }
      break;
    case FeedPhase::Settle:
      if (elapsed >= FEED_SETTLE_MS) {
        job.dealt++;
        sendState();
        startNextCard();
      }
      break;
  }
}

// ---------------------------------------------------------------- commands

static void handleCommand(const std::string& line) {
  Command c = parseCommand(line);
  bool busy = job.active || state == State::Homing;
  auto needIdle = [&]() {
    if (busy) send("ERR busy, send STOP first");
    return !busy;
  };

  switch (c.type) {
    case CmdType::Invalid:
      send(String("ERR ") + c.error.c_str());
      return;
    case CmdType::Stop:
      feedMotor(0);
      turret.stop();  // decelerates; the state machine waits for it to finish
      job.active = false;
      dealAfterHoming = false;
      setState(State::Stopped);
      return;
    case CmdType::Status:
      sendState();
      return;
    case CmdType::Mode:
      if (!needIdle()) return;
      cfg.mode = c.mode;
      cfg = sanitize(cfg);  // arc mode caps players at 8
      break;
    case CmdType::Players:
      if (!needIdle()) return;
      if (c.value > maxPlayers(cfg.mode)) {
        send("ERR max " + String(maxPlayers(cfg.mode)) + " players in " + modeName(cfg.mode) + " mode");
        return;
      }
      cfg.players = c.value;
      break;
    case CmdType::Arc:
      if (!needIdle()) return;
      cfg.arcDeg = c.value;
      break;
    case CmdType::Cards:
      if (!needIdle()) return;
      cfg.cardsPerPlayer = c.value;
      break;
    case CmdType::Home:
      if (!needIdle()) return;
      startHoming();
      return;
    case CmdType::Deal:
      startDeal(false, 0);
      return;
    case CmdType::One:
      if (c.value > cfg.players) {
        send("ERR only " + String(cfg.players) + " players set");
        return;
      }
      startDeal(true, c.value - 1);
      return;
    case CmdType::Rotate:  // manual jog, for setting up / testing
      if (!needIdle()) return;
      digitalWrite(PIN_TURRET_ENABLE, LOW);
      turret.setMaxSpeed(TURRET_HOMING_DEG_S * STEPS_PER_TURRET_REV / 360.0f);
      turret.move(degToSteps(c.value, STEPS_PER_TURRET_REV));
      setState(State::Moving);
      return;
  }
  sendState();  // config changed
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
  startHoming();
}

void loop() {
  char buf[kCmdLen];
  while (xQueueReceive(cmdQueue, buf, 0) == pdTRUE) handleCommand(buf);

  turret.run();

  switch (state) {
    case State::Homing:
      if (atHome()) {
        turret.setCurrentPosition(degToSteps(-HOME_OFFSET_DEG, STEPS_PER_TURRET_REV));
        homed = true;
        if (dealAfterHoming) {
          dealAfterHoming = false;
          startNextCard();
        } else {
          turretGoTo(0);
          setState(State::Idle);
        }
      } else if (turret.distanceToGo() == 0) {
        fail("home sensor not found");
      }
      break;
    case State::Moving:
      if (turret.distanceToGo() == 0) {
        if (job.active) beginFeed();
        else setState(State::Idle);
      }
      break;
    case State::Feeding:
      updateFeed();
      break;
    default:
      break;
  }
}
