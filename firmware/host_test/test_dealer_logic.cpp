// Host-side tests for the pure dealing logic.
// From the firmware folder:
//   g++ -std=c++17 -Isrc src/dealer_logic.cpp host_test/test_dealer_logic.cpp -o t && ./t
#include <cmath>
#include <cstdio>

#include "dealer_logic.h"

using namespace dealer;

static int failures = 0;
#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);      \
      ++failures;                                                      \
    }                                                                  \
  } while (0)
static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

static void testCircleSeats() {
  Config c; c.mode = Mode::Circle; c.players = 4;
  CHECK(near(seatAngleDeg(c, 0), 0));
  CHECK(near(seatAngleDeg(c, 1), 90));
  CHECK(near(seatAngleDeg(c, 3), 270));
  c.players = 15;
  CHECK(near(seatAngleDeg(c, 14), 336));
  c.players = 20;  // clamps to 15
  CHECK(sanitize(c).players == 15);
}

static void testArcSeats() {
  Config c; c.mode = Mode::Arc; c.players = 5; c.arcDeg = 180;
  CHECK(near(seatAngleDeg(c, 0), -90));
  CHECK(near(seatAngleDeg(c, 2), 0));
  CHECK(near(seatAngleDeg(c, 4), 90));
  c.players = 1;
  CHECK(near(seatAngleDeg(c, 0), 0));
  c.players = 12;  // arc caps at 8
  CHECK(sanitize(c).players == 8);
  c.arcDeg = 10;   // below minimum
  CHECK(sanitize(c).arcDeg == kMinArcDeg);
}

static void testPlanning() {
  // Unlimited (slip ring): always the short way.
  CHECK(near(planTurretAngle(350, 10, 0), 370));
  CHECK(near(planTurretAngle(10, 350, 0), -10));
  // Limited to one turn each way: keeps going forward until the limit.
  CHECK(near(planTurretAngle(300, 0, 360), 360));
  CHECK(near(planTurretAngle(360, 60, 360), 60));     // 420 is past the limit, unwind
  CHECK(near(planTurretAngle(-300, 0, 360), -360));
  // Tight limit still reaches every seat.
  CHECK(near(planTurretAngle(170, 200, 180), -160));
  // Already there.
  CHECK(near(planTurretAngle(90, 90, 360), 90));
}

static void testSteps() {
  CHECK(degToSteps(90, 9600) == 2400);
  CHECK(near(stepsToDeg(2400, 9600), 90));
}

static void testParse() {
  CHECK(parseCommand("deal").type == CmdType::Deal);
  CHECK(parseCommand("  MODE arc ").type == CmdType::Mode);
  CHECK(parseCommand("MODE ARC").mode == Mode::Arc);
  CHECK(parseCommand("MODE square").type == CmdType::Invalid);
  Command p = parseCommand("PLAYERS 15");
  CHECK(p.type == CmdType::Players && p.value == 15);
  CHECK(parseCommand("PLAYERS 16").type == CmdType::Invalid);
  CHECK(parseCommand("PLAYERS x").type == CmdType::Invalid);
  CHECK(parseCommand("ARC 200").value == 200);
  CHECK(parseCommand("CARDS 7").value == 7);
  CHECK(parseCommand("ONE 3").value == 3);
  CHECK(parseCommand("ROTATE -45").value == -45);
  CHECK(parseCommand("FLY").type == CmdType::Invalid);
  CHECK(!parseCommand("FLY").error.empty());
}

int main() {
  testCircleSeats();
  testArcSeats();
  testPlanning();
  testSteps();
  testParse();
  if (failures == 0) std::printf("All dealer logic tests passed\n");
  return failures == 0 ? 0 : 1;
}
