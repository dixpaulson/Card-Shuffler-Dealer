import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';

import 'dealer_ble.dart';
import 'protocol.dart';

void main() => runApp(const DealerApp());

class DealerApp extends StatelessWidget {
  const DealerApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Card Dealer',
      theme: ThemeData(colorSchemeSeed: Colors.green, useMaterial3: true),
      darkTheme: ThemeData(colorSchemeSeed: Colors.green, brightness: Brightness.dark, useMaterial3: true),
      home: const HomePage(),
    );
  }
}

class HomePage extends StatefulWidget {
  const HomePage({super.key});

  @override
  State<HomePage> createState() => _HomePageState();
}

class _HomePageState extends State<HomePage> {
  final ble = DealerBle();

  @override
  void dispose() {
    ble.disconnect();
    ble.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: ble,
      builder: (context, _) => Scaffold(
        appBar: AppBar(
          title: Text(ble.connected ? ble.deviceName : 'Card Dealer'),
          actions: [
            if (ble.connected)
              IconButton(icon: const Icon(Icons.bluetooth_disabled), tooltip: 'Disconnect', onPressed: ble.disconnect),
          ],
        ),
        body: ble.connected ? ControlPanel(ble: ble) : ConnectPanel(ble: ble),
      ),
    );
  }
}

// ------------------------------------------------------------------ connect

class ConnectPanel extends StatelessWidget {
  final DealerBle ble;
  const ConnectPanel({super.key, required this.ble});

  @override
  Widget build(BuildContext context) {
    return StreamBuilder<BluetoothAdapterState>(
      stream: FlutterBluePlus.adapterState,
      builder: (context, snap) {
        final on = snap.data == BluetoothAdapterState.on;
        return Padding(
          padding: const EdgeInsets.all(16),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              if (!on) const Card(child: ListTile(leading: Icon(Icons.bluetooth_disabled), title: Text('Turn on Bluetooth to find the dealer'))),
              FilledButton.icon(
                icon: ble.scanning
                    ? const SizedBox(width: 18, height: 18, child: CircularProgressIndicator(strokeWidth: 2))
                    : const Icon(Icons.search),
                label: Text(ble.scanning ? 'Searching...' : 'Find dealer'),
                onPressed: on && !ble.scanning ? ble.scan : null,
              ),
              const SizedBox(height: 12),
              Expanded(
                child: ListView(
                  children: [
                    for (final r in ble.found)
                      Card(
                        child: ListTile(
                          leading: const Icon(Icons.style),
                          title: Text(r.advertisementData.advName.isEmpty ? kDeviceName : r.advertisementData.advName),
                          subtitle: Text('Signal ${r.rssi} dBm'),
                          trailing: const Icon(Icons.chevron_right),
                          onTap: () => ble.connect(r.device),
                        ),
                      ),
                    if (ble.found.isEmpty && !ble.scanning)
                      const Padding(
                        padding: EdgeInsets.all(24),
                        child: Text('No dealer found yet. Make sure it is powered on and nearby.', textAlign: TextAlign.center),
                      ),
                    for (final l in ble.log.take(5)) Text(l, style: Theme.of(context).textTheme.bodySmall),
                  ],
                ),
              ),
            ],
          ),
        );
      },
    );
  }
}

// ------------------------------------------------------------------ controls

class ControlPanel extends StatefulWidget {
  final DealerBle ble;
  const ControlPanel({super.key, required this.ble});

  @override
  State<ControlPanel> createState() => _ControlPanelState();
}

class _ControlPanelState extends State<ControlPanel> {
  DealMode mode = DealMode.circle;
  int players = 4;
  int arcDeg = 180;
  int cards = 5;
  int oneSeat = 1;
  bool synced = false;

  DealerBle get ble => widget.ble;

  @override
  Widget build(BuildContext context) {
    final s = ble.status;
    // Take the dealer's saved settings the first time we hear from it.
    if (!synced && s.state != 'UNKNOWN') {
      mode = s.mode;
      players = s.players;
      arcDeg = s.arcDeg;
      cards = s.cardsPerPlayer;
      synced = true;
    }
    final maxP = maxPlayersFor(mode);
    if (players > maxP) players = maxP;
    if (oneSeat > players) oneSeat = players;
    final busy = s.busy;

    return ListView(
      padding: const EdgeInsets.all(16),
      children: [
        _StatusCard(status: s),
        const SizedBox(height: 12),
        SegmentedButton<DealMode>(
          segments: const [
            ButtonSegment(value: DealMode.circle, label: Text('Full circle'), icon: Icon(Icons.circle_outlined)),
            ButtonSegment(value: DealMode.arc, label: Text('Arc'), icon: Icon(Icons.architecture)),
          ],
          selected: {mode},
          onSelectionChanged: busy ? null : (v) => setState(() => mode = v.first),
        ),
        const SizedBox(height: 8),
        Center(
          child: SizedBox(
            width: 200,
            height: 200,
            child: CustomPaint(painter: SeatPainter(mode: mode, players: players, arcDeg: arcDeg, active: s.seat)),
          ),
        ),
        _sliderRow('Players', players, 1, maxP, busy, (v) => setState(() => players = v)),
        if (mode == DealMode.arc)
          _sliderRow('Arc width', arcDeg, kMinArcDeg, kMaxArcDeg, busy, (v) => setState(() => arcDeg = v), suffix: '°', divisionsStep: 10),
        _sliderRow('Cards each', cards, 1, kMaxCardsPerPlayer, busy, (v) => setState(() => cards = v)),
        const SizedBox(height: 12),
        Row(
          children: [
            Expanded(
              child: FilledButton.icon(
                style: FilledButton.styleFrom(minimumSize: const Size.fromHeight(56)),
                icon: const Icon(Icons.play_arrow),
                label: Text('Deal ${players * cards} cards'),
                onPressed: busy ? null : _deal,
              ),
            ),
            const SizedBox(width: 12),
            Expanded(
              child: FilledButton.icon(
                style: FilledButton.styleFrom(
                  minimumSize: const Size.fromHeight(56),
                  backgroundColor: Theme.of(context).colorScheme.error,
                  foregroundColor: Theme.of(context).colorScheme.onError,
                ),
                icon: const Icon(Icons.stop),
                label: const Text('Stop'),
                onPressed: () => ble.send(Cmd.stop),
              ),
            ),
          ],
        ),
        const SizedBox(height: 12),
        Row(
          children: [
            const Text('One card to seat '),
            DropdownButton<int>(
              value: oneSeat,
              items: [for (var i = 1; i <= players; i++) DropdownMenuItem(value: i, child: Text('$i'))],
              onChanged: (v) => setState(() => oneSeat = v ?? 1),
            ),
            const Spacer(),
            OutlinedButton(onPressed: busy ? null : _dealOne, child: const Text('Deal one')),
          ],
        ),
        Align(
          alignment: Alignment.centerLeft,
          child: TextButton.icon(
            icon: const Icon(Icons.my_location),
            label: const Text('Re-home turret'),
            onPressed: busy ? null : () => ble.send(Cmd.home),
          ),
        ),
        const Divider(),
        Text('Messages', style: Theme.of(context).textTheme.titleSmall),
        for (final l in ble.log.take(10)) Text(l, style: Theme.of(context).textTheme.bodySmall),
      ],
    );
  }

  Widget _sliderRow(String label, int value, int min, int max, bool busy, ValueChanged<int> onChanged,
      {String suffix = '', int divisionsStep = 1}) {
    return Row(
      children: [
        SizedBox(width: 90, child: Text(label)),
        Expanded(
          child: Slider(
            value: value.toDouble().clamp(min.toDouble(), max.toDouble()),
            min: min.toDouble(),
            max: max.toDouble(),
            divisions: max > min ? (max - min) ~/ divisionsStep : null,
            label: '$value$suffix',
            onChanged: busy ? null : (v) => onChanged(v.round()),
          ),
        ),
        SizedBox(width: 44, child: Text('$value$suffix', textAlign: TextAlign.end)),
      ],
    );
  }

  Future<void> _sendSettings() async {
    // Mode first, so the dealer applies the right player limit.
    await ble.send(Cmd.mode(mode));
    await ble.send(Cmd.players(players));
    await ble.send(Cmd.arc(arcDeg));
    await ble.send(Cmd.cards(cards));
  }

  Future<void> _deal() async {
    await _sendSettings();
    await ble.send(Cmd.deal);
  }

  Future<void> _dealOne() async {
    await _sendSettings();
    await ble.send(Cmd.one(oneSeat));
  }
}

class _StatusCard extends StatelessWidget {
  final DealerStatus status;
  const _StatusCard({required this.status});

  @override
  Widget build(BuildContext context) {
    final s = status;
    final progress = s.total > 0 ? s.dealt / s.total : 0.0;
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Text(s.state, style: Theme.of(context).textTheme.titleLarge),
                const Spacer(),
                if (!s.homed) const Chip(label: Text('Not homed')),
              ],
            ),
            const SizedBox(height: 8),
            LinearProgressIndicator(value: progress),
            const SizedBox(height: 4),
            Text('${s.dealt} of ${s.total} cards dealt${s.seat > 0 ? ' · at seat ${s.seat}' : ''}'),
          ],
        ),
      ),
    );
  }
}

/// Top-down picture of where the seats are. Seat 1 is at the top (the turret's home).
class SeatPainter extends CustomPainter {
  final DealMode mode;
  final int players;
  final int arcDeg;
  final int active; // 1-based, 0 for none

  SeatPainter({required this.mode, required this.players, required this.arcDeg, required this.active});

  double seatAngle(int i) {
    // Must match seatAngleDeg() in firmware/src/dealer_logic.cpp.
    if (mode == DealMode.circle) return 360.0 * i / players;
    if (players == 1) return 0;
    return -arcDeg / 2 + arcDeg * i / (players - 1);
  }

  @override
  void paint(Canvas canvas, Size size) {
    final c = size.center(Offset.zero);
    final r = size.shortestSide / 2 - 16;
    canvas.drawCircle(c, 18, Paint()..color = Colors.grey);
    canvas.drawCircle(c, r, Paint()
      ..style = PaintingStyle.stroke
      ..color = Colors.grey.withValues(alpha: 0.3));
    for (var i = 0; i < players; i++) {
      final a = (seatAngle(i) - 90) * math.pi / 180; // 0 degrees = up, clockwise
      final p = c + Offset(math.cos(a), math.sin(a)) * r;
      final isActive = active == i + 1;
      canvas.drawCircle(p, isActive ? 14 : 11, Paint()..color = isActive ? Colors.orange : Colors.green);
      final tp = TextPainter(
        text: TextSpan(text: '${i + 1}', style: const TextStyle(color: Colors.white, fontSize: 11, fontWeight: FontWeight.bold)),
        textDirection: TextDirection.ltr,
      )..layout();
      tp.paint(canvas, p - Offset(tp.width / 2, tp.height / 2));
    }
  }

  @override
  bool shouldRepaint(SeatPainter old) =>
      old.mode != mode || old.players != players || old.arcDeg != arcDeg || old.active != active;
}
