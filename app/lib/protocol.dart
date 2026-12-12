// Text protocol shared with the firmware. Keep in sync with
// firmware/src/config.h and docs/ble-protocol.md.

const String kDeviceName = 'CardDealer';
const String kServiceUuid = '415296a3-932f-4c93-9121-587a403b78af';
const String kCmdUuid = '1f76101a-2e74-451f-a517-d5d93c265bc6';
const String kStatusUuid = '38b95b54-ca7d-4e08-aff1-f9611d934641';

const int kMaxPlayersCircle = 15;
const int kMaxPlayersArc = 8;
const int kMinArcDeg = 60;
const int kMaxArcDeg = 270;
const int kMaxCardsPerPlayer = 52;

enum DealMode { circle, arc }

int maxPlayersFor(DealMode m) => m == DealMode.arc ? kMaxPlayersArc : kMaxPlayersCircle;

/// Commands the app sends, one per BLE write.
class Cmd {
  static String mode(DealMode m) => 'MODE ${m == DealMode.arc ? 'ARC' : 'CIRCLE'}';
  static String players(int n) => 'PLAYERS $n';
  static String arc(int deg) => 'ARC $deg';
  static String cards(int n) => 'CARDS $n';
  static const deal = 'DEAL';
  static String one(int seat) => 'ONE $seat';
  static const home = 'HOME';
  static const stop = 'STOP';
  static const status = 'STATUS';
}

/// Parsed form of a "STATE ..." line from the dealer.
class DealerStatus {
  final String state; // IDLE, HOMING, MOVING, FEEDING, DONE, STOPPED, ERROR
  final int dealt;
  final int total;
  final int seat; // 1-based, 0 when not at a seat
  final DealMode mode;
  final int players;
  final int arcDeg;
  final int cardsPerPlayer;
  final bool homed;

  const DealerStatus({
    this.state = 'UNKNOWN',
    this.dealt = 0,
    this.total = 0,
    this.seat = 0,
    this.mode = DealMode.circle,
    this.players = 4,
    this.arcDeg = 180,
    this.cardsPerPlayer = 5,
    this.homed = false,
  });

  bool get busy => state == 'HOMING' || state == 'MOVING' || state == 'FEEDING';

  /// Returns null if [line] is not a STATE line.
  static DealerStatus? tryParse(String line) {
    final parts = line.trim().split(RegExp(r'\s+'));
    if (parts.length < 2 || parts.first != 'STATE') return null;
    final kv = <String, String>{};
    for (final p in parts.skip(2)) {
      final i = p.indexOf('=');
      if (i > 0) kv[p.substring(0, i)] = p.substring(i + 1);
    }
    int n(String k, int d) => int.tryParse(kv[k] ?? '') ?? d;
    final dealtParts = (kv['dealt'] ?? '0/0').split('/');
    return DealerStatus(
      state: parts[1],
      dealt: int.tryParse(dealtParts.first) ?? 0,
      total: dealtParts.length > 1 ? int.tryParse(dealtParts[1]) ?? 0 : 0,
      seat: n('seat', 0),
      mode: kv['mode'] == 'ARC' ? DealMode.arc : DealMode.circle,
      players: n('players', 4),
      arcDeg: n('arc', 180),
      cardsPerPlayer: n('cards', 5),
      homed: kv['homed'] == '1',
    );
  }
}
