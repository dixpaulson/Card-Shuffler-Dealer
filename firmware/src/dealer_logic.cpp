#include "dealer_logic.h"

#include <cctype>
#include <cmath>
#include <cstdlib>

namespace dealer {

int maxPlayers(Mode m) { return m == Mode::Arc ? kMaxPlayersArc : kMaxPlayersCircle; }

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

Config sanitize(Config c) {
  c.players = clampi(c.players, 1, maxPlayers(c.mode));
  c.arcDeg = clampi(c.arcDeg, kMinArcDeg, kMaxArcDeg);
  c.cardsPerPlayer = clampi(c.cardsPerPlayer, 1, kMaxCardsPerPlayer);
  return c;
}

float seatAngleDeg(const Config& raw, int player) {
  Config c = sanitize(raw);
  player = clampi(player, 0, c.players - 1);
  if (c.mode == Mode::Circle) {
    return 360.0f * player / c.players;
  }
  if (c.players == 1) return 0.0f;
  float step = static_cast<float>(c.arcDeg) / (c.players - 1);
  return -c.arcDeg / 2.0f + step * player;
}

static float normalize0to360(float deg) {
  float r = std::fmod(deg, 360.0f);
  if (r < 0) r += 360.0f;
  return r;
}

float planTurretAngle(float currentDeg, float targetDeg, float windLimitDeg) {
  float base = normalize0to360(targetDeg);
  long k = std::lround((currentDeg - base) / 360.0f);
  bool limited = windLimitDeg > 0;
  if (limited && windLimitDeg < 180.0f) windLimitDeg = 180.0f;  // need at least half a turn each way

  bool found = false;
  float best = 0;
  for (long dk = -1; dk <= 1; ++dk) {
    float cand = base + 360.0f * (k + dk);
    if (limited && (cand > windLimitDeg + 1e-3f || cand < -windLimitDeg - 1e-3f)) continue;
    if (!found || std::fabs(cand - currentDeg) < std::fabs(best - currentDeg)) {
      best = cand;
      found = true;
    }
  }
  if (!found) {
    // Current position is far outside the window (should not happen): go to the
    // equivalent angle in [-180, 180).
    best = base >= 180.0f ? base - 360.0f : base;
  }
  return best;
}

long degToSteps(float deg, float stepsPerTurretRev) {
  return std::lround(deg * stepsPerTurretRev / 360.0f);
}

float stepsToDeg(long steps, float stepsPerTurretRev) {
  return static_cast<float>(steps) * 360.0f / stepsPerTurretRev;
}

const char* modeName(Mode m) { return m == Mode::Arc ? "ARC" : "CIRCLE"; }

// ---- parsing ----

static std::string upper(std::string s) {
  for (auto& ch : s) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  return s;
}

static std::string trim(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  size_t b = s.find_last_not_of(" \t\r\n");
  return s.substr(a, b - a + 1);
}

static bool parseInt(const std::string& s, int& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  long v = std::strtol(s.c_str(), &end, 10);
  if (*end != '\0') return false;
  out = static_cast<int>(v);
  return true;
}

static Command invalid(const std::string& why) {
  Command c;
  c.error = why;
  return c;
}

Command parseCommand(const std::string& raw) {
  std::string line = upper(trim(raw));
  std::string verb = line, arg;
  size_t sp = line.find(' ');
  if (sp != std::string::npos) {
    verb = line.substr(0, sp);
    arg = trim(line.substr(sp + 1));
  }

  Command c;
  if (verb == "DEAL") { c.type = CmdType::Deal; return c; }
  if (verb == "HOME") { c.type = CmdType::Home; return c; }
  if (verb == "STOP") { c.type = CmdType::Stop; return c; }
  if (verb == "STATUS") { c.type = CmdType::Status; return c; }

  if (verb == "MODE") {
    if (arg == "CIRCLE") { c.type = CmdType::Mode; c.mode = Mode::Circle; return c; }
    if (arg == "ARC") { c.type = CmdType::Mode; c.mode = Mode::Arc; return c; }
    return invalid("MODE needs CIRCLE or ARC");
  }

  struct NumCmd { const char* name; CmdType type; int lo; int hi; };
  static const NumCmd numeric[] = {
      {"PLAYERS", CmdType::Players, 1, kMaxPlayersCircle},
      {"ARC", CmdType::Arc, kMinArcDeg, kMaxArcDeg},
      {"CARDS", CmdType::Cards, 1, kMaxCardsPerPlayer},
      {"ONE", CmdType::One, 1, kMaxPlayersCircle},
      {"ROTATE", CmdType::Rotate, -360, 360},
  };
  for (const auto& n : numeric) {
    if (verb != n.name) continue;
    int v;
    if (!parseInt(arg, v)) return invalid(std::string(n.name) + " needs a number");
    if (v < n.lo || v > n.hi) {
      return invalid(std::string(n.name) + " must be " + std::to_string(n.lo) + ".." + std::to_string(n.hi));
    }
    c.type = n.type;
    c.value = v;
    return c;
  }
  return invalid("unknown command: " + verb);
}

}  // namespace dealer
