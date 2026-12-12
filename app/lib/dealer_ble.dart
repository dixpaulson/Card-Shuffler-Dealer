import 'dart:async';
import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';

import 'protocol.dart';

/// Finds the dealer over Bluetooth LE, connects, sends commands and
/// exposes the latest status. Works on both Android and iOS.
class DealerBle extends ChangeNotifier {
  final _service = Guid(kServiceUuid);
  final _cmdUuid = Guid(kCmdUuid);
  final _statusUuid = Guid(kStatusUuid);

  BluetoothDevice? _device;
  BluetoothCharacteristic? _cmd;
  StreamSubscription<List<int>>? _statusSub;
  StreamSubscription<BluetoothConnectionState>? _connSub;

  bool scanning = false;
  bool connected = false;
  List<ScanResult> found = [];
  DealerStatus status = const DealerStatus();
  final List<String> log = [];

  String get deviceName => _device?.advName.isNotEmpty == true ? _device!.advName : kDeviceName;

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
      // Filtering by our service UUID means only dealers show up.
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
      _cmd = svc.characteristics.firstWhere((c) => c.uuid == _cmdUuid);
      final statusChar = svc.characteristics.firstWhere((c) => c.uuid == _statusUuid);
      _statusSub = statusChar.onValueReceived.listen(_onLine);
      device.cancelWhenDisconnected(_statusSub!);
      await statusChar.setNotifyValue(true);
      connected = true;
      _log('Connected to ${device.advName}');
      await send(Cmd.status);
    } catch (e) {
      _log('Connect failed: $e');
      await disconnect();
    }
  }

  Future<void> disconnect() async {
    await _statusSub?.cancel();
    await _connSub?.cancel();
    await _device?.disconnect();
    _cmd = null;
    connected = false;
    notifyListeners();
  }

  void _onLine(List<int> bytes) {
    final line = utf8.decode(bytes, allowMalformed: true);
    final parsed = DealerStatus.tryParse(line);
    if (parsed != null) {
      status = parsed;
      notifyListeners();
    } else {
      _log(line); // OK / ERR messages
    }
  }

  Future<void> send(String command) async {
    final c = _cmd;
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
