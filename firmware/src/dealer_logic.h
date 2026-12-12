// Pure dealing logic: seat geometry, turret path planning and command parsing.
// No Arduino dependencies, so it can be unit tested on a PC (see firmware/test).
#pragma once

#include <stdint.h>
#include <string>

namespace dealer {

enum class Mode : uint8_t { Circle, Arc };

constexpr int kMaxPlayersCircle = 15;
constexpr int kMaxPlayersArc = 8;
constexpr int kMinArcDeg = 30;
constexpr int kMaxArcDeg = 270;
constexpr int kMaxCardsPerPlayer = 52;

struct Config {
  Mode mode = Mode::Circle;
  int players = 4;
  int arcDeg = 180;          // total spread of seats in Arc mode
  int cardsPerPlayer = 5;
};

int maxPlayers(Mode m);

// Clamp a config to legal values (e.g. Arc mode caps players at 8).
Config sanitize(Config c);

// Angle of seat `player` (0-based) in degrees, relative to the home direction.
// Circle: seats spaced evenly around 360, seat 0 at home, going clockwise.
// Arc: seats spread evenly over arcDeg, centred on home (negative = left of centre).
float seatAngleDeg(const Config& c, int player);

// Pick where the turret should go, in absolute degrees since homing.
// Wires to the turret can only twist so far, so the result must stay within
// [-windLimitDeg, +windLimitDeg]. Among the angles equal to `targetDeg` modulo 360
// that fit, the one closest to `currentDeg` wins. A windLimitDeg <= 0 means
// "unlimited" (slip ring fitted).
float planTurretAngle(float currentDeg, float targetDeg, float windLimitDeg);

// Convert between turret degrees and motor steps.
long degToSteps(float deg, float stepsPerTurretRev);
float stepsToDeg(long steps, float stepsPerTurretRev);

// ---- Commands (docs/protocol.md). One line of text per BLE write or serial line. ----
enum class CmdType : uint8_t {
  Invalid, Shuffle, Layout, Deal, One, Rotate, Home, Stop, Status
};

struct Command {
  CmdType type = CmdType::Invalid;
  std::string verb;          // upper-case first word, for OK / DONE replies
  Mode mode = Mode::Circle;  // LAYOUT
  int players = 0;           // LAYOUT
  int span = 0;              // LAYOUT ARC
  int count = 0;             // DEAL cards per seat, SHUFFLE passes
  int seat = 1;              // DEAL start seat, ONE seat (1-based)
  int deg = 0;               // ROTATE absolute angle
  const char* errCode = "";  // E1 unknown, E2 bad argument
  std::string error;
};

Command parseCommand(const std::string& line);

const char* modeName(Mode m);

}  // namespace dealer
