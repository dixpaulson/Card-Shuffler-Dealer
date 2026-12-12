#include "dealer_logic.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <vector>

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

static std::vector<std::string> split(const std::string& line) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i < line.size()) {
    while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
    size_t j = i;
    while (j < line.size() && !std::isspace(static_cast<unsigned char>(line[j]))) ++j;
    if (j > i) out.push_back(line.substr(i, j - i));
    i = j;
  }
  return out;
}

static Command bad(Command c, const char* code, const std::string& why) {
  c.type = CmdType::Invalid;
  c.errCode = code;
  c.error = why;
  return c;
}

// Reads args[idx] as an int in [lo, hi]. Missing and optional -> keeps `out`.
static bool argInt(const std::vector<std::string>& a, size_t idx, int lo, int hi, bool optional, int& out) {
  if (idx >= a.size()) return optional;
  int v;
  if (!parseInt(a[idx], v) || v < lo || v > hi) return false;
  out = v;
  return true;
}

static std::string range(const char* what, int lo, int hi) {
  return std::string(what) + " must be " + std::to_string(lo) + "-" + std::to_string(hi);
}

Command parseCommand(const std::string& raw) {
  std::vector<std::string> a = split(upper(trim(raw)));
  Command c;
  if (a.empty()) return bad(c, "E1", "empty command");
  c.verb = a[0];
  const std::string& v = a[0];

  if (v == "HOME" || v == "STOP" || v == "STATUS") {
    c.type = v == "HOME" ? CmdType::Home : v == "STOP" ? CmdType::Stop : CmdType::Status;
    return c;
  }
  if (v == "SHUFFLE") {
    c.count = 3;
    if (!argInt(a, 1, 1, 10, true, c.count)) return bad(c, "E2", range("passes", 1, 10));
    c.type = CmdType::Shuffle;
    return c;
  }
  if (v == "LAYOUT") {
    if (a.size() < 2) return bad(c, "E2", "LAYOUT CIRCLE <p> or LAYOUT ARC <p> <span>");
    if (a[1] == "CIRCLE") {
      c.mode = Mode::Circle;
      if (!argInt(a, 2, 2, kMaxPlayersCircle, false, c.players)) return bad(c, "E2", range("players", 2, kMaxPlayersCircle));
    } else if (a[1] == "ARC") {
      c.mode = Mode::Arc;
      if (!argInt(a, 2, 2, kMaxPlayersArc, false, c.players)) return bad(c, "E2", range("players", 2, kMaxPlayersArc));
      if (!argInt(a, 3, kMinArcDeg, kMaxArcDeg, false, c.span)) return bad(c, "E2", range("span", kMinArcDeg, kMaxArcDeg));
    } else {
      return bad(c, "E2", "LAYOUT needs CIRCLE or ARC");
    }
    c.type = CmdType::Layout;
    return c;
  }
  if (v == "DEAL") {
    if (!argInt(a, 1, 1, kMaxCardsPerPlayer, false, c.count)) return bad(c, "E2", range("cards", 1, kMaxCardsPerPlayer));
    if (!argInt(a, 2, 1, kMaxPlayersCircle, true, c.seat)) return bad(c, "E2", range("start seat", 1, kMaxPlayersCircle));
    c.type = CmdType::Deal;
    return c;
  }
  if (v == "ONE") {
    if (!argInt(a, 1, 1, kMaxPlayersCircle, false, c.seat)) return bad(c, "E2", range("seat", 1, kMaxPlayersCircle));
    c.type = CmdType::One;
    return c;
  }
  if (v == "ROTATE") {
    if (!argInt(a, 1, 0, 359, false, c.deg)) return bad(c, "E2", range("angle", 0, 359));
    c.type = CmdType::Rotate;
    return c;
  }
  return bad(c, "E1", "unknown command " + v);
}

}  // namespace dealer
