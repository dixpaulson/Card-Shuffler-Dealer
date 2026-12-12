// Host-side tests for the pure dealing logic.
// From the firmware folder:
//   g++ -std=c++17 -Isrc src/dealer_logic.cpp host_test/test_dealer_logic.cpp -o t && ./t
#include <cmath>
#include <cstdio>

#include <string>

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
  CHECK(parseCommand("home").type == CmdType::Home);
  CHECK(parseCommand("STOP\n").type == CmdType::Stop);
  CHECK(parseCommand("STATUS").verb == "STATUS");

  Command l = parseCommand("LAYOUT CIRCLE 15");
  CHECK(l.type == CmdType::Layout && l.mode == Mode::Circle && l.players == 15);
  CHECK(parseCommand("LAYOUT CIRCLE 16").type == CmdType::Invalid);
  CHECK(parseCommand("LAYOUT CIRCLE 1").type == CmdType::Invalid);
  Command a = parseCommand("layout arc 5 180");
  CHECK(a.type == CmdType::Layout && a.mode == Mode::Arc && a.players == 5 && a.span == 180);
  CHECK(parseCommand("LAYOUT ARC 9 180").type == CmdType::Invalid);
  CHECK(parseCommand("LAYOUT ARC 5").type == CmdType::Invalid);
  CHECK(parseCommand("LAYOUT ARC 5 20").type == CmdType::Invalid);
  CHECK(std::string(parseCommand("LAYOUT SQUARE 4").errCode) == "E2");

  Command d = parseCommand("DEAL 5");
  CHECK(d.type == CmdType::Deal && d.count == 5 && d.seat == 1);
  Command d2 = parseCommand("DEAL 2 3");
  CHECK(d2.count == 2 && d2.seat == 3);
  CHECK(parseCommand("DEAL").type == CmdType::Invalid);
  CHECK(parseCommand("DEAL 0").type == CmdType::Invalid);

  CHECK(parseCommand("ONE 3").seat == 3);
  CHECK(parseCommand("ROTATE 90").deg == 90);
  CHECK(parseCommand("ROTATE 360").type == CmdType::Invalid);
  CHECK(parseCommand("SHUFFLE").count == 3);
  CHECK(parseCommand("SHUFFLE 4").count == 4);
  CHECK(parseCommand("SHUFFLE 11").type == CmdType::Invalid);

  Command u = parseCommand("FLY");
  CHECK(u.type == CmdType::Invalid && std::string(u.errCode) == "E1");
  CHECK(parseCommand("").type == CmdType::Invalid);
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
