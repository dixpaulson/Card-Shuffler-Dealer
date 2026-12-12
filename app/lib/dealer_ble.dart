import 'dart:async';
import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';

import 'protocol.dart';

/// Finds the dealer over Bluetooth LE, connects, sends commands and keeps
/// track of what it is doing. Works on both Android and iOS.
class DealerBle extends ChangeNotifier {
  final _service = Guid(kServiceUuid);
  final _rxUuid = Guid(kRxUuid);
  final _txUuid = Guid(kTxUuid);

  BluetoothDevice? _device;
  BluetoothCharacteristic? _rx;
  StreamSubscription<List<int>>? _txSub;
  StreamSubscription<BluetoothConnectionState>? _connSub;
  String _partial = '';

  bool scanning = false;
  bool connected = false;
  List<ScanResult> found = [];

  // What the dealer is doing.
  String activity = 'unknown'; // command running (DEAL, ONE, HOME, ROTATE) or idle
  bool busy = false;
  int dealt = 0;
  int total = 0;
  int seat = 0; // seat that got the last card, 1-based
  StateReply? lastState;
  final List<String> log = [];

  String get deviceName => (_device?.advName.isNotEmpty ?? false) ? _device!.advName : kDeviceName;

  void _log(String line) {
    log.insert(0, line);
    if (log.length > 50) log.removeLast();
    notifyListeners();
  }

  Future<void> scan() async {
    if (scanning) return;
    found = [];
    scanning = true;
    notifyListeners();
    final sub = FlutterBluePlus.scanResults.listen((results) {
      found = results;
      notifyListeners();
    }, onError: (e) => _log('Scan error: $e'));
    try {
      // Filter by service UUID so only dealers show up.
      await FlutterBluePlus.startScan(withServices: [_service], timeout: const Duration(seconds: 6));
      await FlutterBluePlus.isScanning.where((s) => s == false).first;
    } catch (e) {
      _log('Scan failed: $e');
    } finally {
      await sub.cancel();
      scanning = false;
      notifyListeners();
    }
  }

  Future<void> connect(BluetoothDevice device) async {
    await FlutterBluePlus.stopScan();
    _device = device;
    try {
      // flutter_blue_plus is free for personal / non-profit use (see app/README.md).
      await device.connect(license: License.nonprofit);
      _connSub = device.connectionState.listen((s) {
        final now = s == BluetoothConnectionState.connected;
        if (connected && !now) _log('Disconnected');
        connected = now;
        notifyListeners();
      });
      final services = await device.discoverServices();
      final svc = services.firstWhere((s) => s.uuid == _service);
      _rx = svc.characteristics.firstWhere((c) => c.uuid == _rxUuid);
      final tx = svc.characteristics.firstWhere((c) => c.uuid == _txUuid);
      _txSub = tx.onValueReceived.listen(_onBytes);
      device.cancelWhenDisconnected(_txSub!);
      await tx.setNotifyValue(true);
      connected = true;
      _log('Connected to $deviceName');
      await send(Cmd.status);
    } catch (e) {
      _log('Connect failed: $e');
      await disconnect();
    }
  }

  Future<void> disconnect() async {
    await _txSub?.cancel();
    await _connSub?.cancel();
    await _device?.disconnect();
    _rx = null;
    connected = false;
    notifyListeners();
  }

  // Notifications can split or join lines, so buffer until '\n'.
  void _onBytes(List<int> bytes) {
    _partial += utf8.decode(bytes, allowMalformed: true);
    final lines = _partial.split('\n');
    _partial = lines.removeLast();
    for (final l in lines) {
      if (l.trim().isNotEmpty) _onLine(l.trim());
    }
  }

  void _onLine(String line) {
    final r = Reply.parse(line);
    switch (r) {
      case OkReply(:final command):
        if (command != 'STOP' && command != 'LAYOUT') {
          busy = true;
          activity = command;
        }
      case DoneReply(:final command):
        if (command == activity || command == 'STOP') {
          busy = false;
          activity = 'idle';
        }
        if (command == 'DEAL') _log('Deal finished');
      case CardReply(seat: final s):
        seat = s;
        dealt++;
      case final ErrReply e:
        if (e.code != 'E3') {
          busy = false;
          activity = 'idle';
        }
        _log(e.friendly);
      case final StateReply st:
        lastState = st;
        busy = st.state != 'idle';
        if (!busy) activity = 'idle';
      case OtherReply(:final line):
        _log(line);
    }
    notifyListeners();
  }

  /// Call before sending DEAL / ONE so progress can be shown.
  void expectCards(int count) {
    dealt = 0;
    total = count;
    seat = 0;
    notifyListeners();
  }

  Future<void> send(String command) async {
    final c = _rx;
    if (c == null) {
      _log('Not connected');
      return;
    }
    try {
      await c.write(utf8.encode(command));
    } catch (e) {
      _log('Send failed: $e');
    }
  }
}
