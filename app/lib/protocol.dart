// Text protocol shared with the firmware. Source of truth: docs/protocol.md.
// UUIDs must match firmware/src/config.h.

const String kDeviceName = 'CardDealer';
// Nordic UART Service (NUS).
const String kServiceUuid = '6E400001-B5A3-F393-E0A9-E50E24DCCA9E';
const String kRxUuid = '6E400002-B5A3-F393-E0A9-E50E24DCCA9E'; // app writes here
const String kTxUuid = '6E400003-B5A3-F393-E0A9-E50E24DCCA9E'; // dealer notifies here

const int kMaxPlayersCircle = 15;
const int kMaxPlayersArc = 8;
const int kMinPlayers = 2;
const int kMinArcDeg = 30;
const int kMaxArcDeg = 270;
const int kMaxCardsPerPlayer = 52;

enum DealMode { circle, arc }

int maxPlayersFor(DealMode m) => m == DealMode.arc ? kMaxPlayersArc : kMaxPlayersCircle;

/// Commands the app sends, one per BLE write.
class Cmd {
  static String layout(DealMode m, int players, int spanDeg) =>
      m == DealMode.arc ? 'LAYOUT ARC $players $spanDeg' : 'LAYOUT CIRCLE $players';
  static String deal(int cardsEach, {int startSeat = 1}) => 'DEAL $cardsEach $startSeat';
  static String one(int seat) => 'ONE $seat';
  static String rotate(int deg) => 'ROTATE $deg';
  static const home = 'HOME';
  static const stop = 'STOP';
  static const status = 'STATUS';
}

/// One line received from the dealer.
sealed class Reply {
  static Reply parse(String line) {
    final p = line.trim().split(RegExp(r'\s+'));
    if (p.isEmpty || p.first.isEmpty) return OtherReply(line);
    switch (p.first) {
      case 'OK':
        return OkReply(p.length > 1 ? p[1] : '');
      case 'DONE':
        return DoneReply(p.length > 1 ? p[1] : '');
      case 'ERR':
        return ErrReply(p.length > 1 ? p[1] : '', p.length > 2 ? p.sublist(2).join(' ') : '');
      case 'CARD':
        if (p.length >= 3) {
          final seat = int.tryParse(p[1]);
          final count = int.tryParse(p[2]);
          if (seat != null && count != null) return CardReply(seat, count);
        }
        return OtherReply(line);
      case 'STATE':
        return StateReply.tryParse(p) ?? OtherReply(line);
    }
    return OtherReply(line);
  }
}

class OkReply extends Reply {
  final String command;
  OkReply(this.command);
}

class DoneReply extends Reply {
  final String command;
  DoneReply(this.command);
}

class ErrReply extends Reply {
  final String code;
  final String text;
  ErrReply(this.code, this.text);
  String get friendly => switch (code) {
        'E3' => 'Busy. Press Stop first.',
        'E4' => 'Card jam. Clear the slot and try again.',
        'E5' => 'Out of cards.',
        'E6' => 'Turret could not find home.',
        _ => '$code $text',
      };
}

class CardReply extends Reply {
  final int seat;
  final int count;
  CardReply(this.seat, this.count);
}

class OtherReply extends Reply {
  final String line;
  OtherReply(this.line);
}

/// STATE <idle|shuffling|dealing|rotating> LAYOUT <CIRCLE|ARC> <p> [SPAN <deg>] ANGLE <deg> CARDS <dealt>
class StateReply extends Reply {
  final String state;
  final DealMode mode;
  final int players;
  final int? spanDeg;
  final int angle;
  final int cardsDealt;

  StateReply(this.state, this.mode, this.players, this.spanDeg, this.angle, this.cardsDealt);

  static StateReply? tryParse(List<String> p) {
    if (p.length < 2) return null;
    final state = p[1].toLowerCase();
    var mode = DealMode.circle;
    int players = 4, angle = 0, cards = 0;
    int? span;
    for (var i = 2; i < p.length; i++) {
      final next = i + 1 < p.length ? p[i + 1] : '';
      switch (p[i]) {
        case 'LAYOUT':
          mode = next == 'ARC' ? DealMode.arc : DealMode.circle;
          if (i + 2 < p.length) players = int.tryParse(p[i + 2]) ?? players;
          i += 2;
        case 'SPAN':
          span = int.tryParse(next);
          i++;
        case 'ANGLE':
          angle = int.tryParse(next) ?? 0;
          i++;
        case 'CARDS':
          cards = int.tryParse(next) ?? 0;
          i++;
      }
    }
    return StateReply(state, mode, players, span, angle, cards);
  }
}
