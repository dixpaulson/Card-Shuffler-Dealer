# Card Dealer phone app

Flutter app for iPhone and Android that finds the dealer over Bluetooth LE and controls it using the commands in [`docs/protocol.md`](../docs/protocol.md):
mode (full circle or arc), players, arc width, cards each, Deal, Stop, deal one card to a seat,
and a live picture of the seats.

## First run

1. Install Flutter 3.27 or newer: https://docs.flutter.dev/get-started/install
2. From this folder, generate the platform projects and add Bluetooth permissions:
   ```
   bash tool/setup_platforms.sh
   ```
3. Plug in a phone and run `flutter run`.
   * Android: enable developer mode and USB debugging.
   * iPhone: building needs a Mac with Xcode. A free Apple ID works for installing on your own phone.

Bluetooth does not work in the iOS Simulator or Android emulator: use a real phone.

## Bluetooth library licence

The app uses [flutter_blue_plus](https://pub.dev/packages/flutter_blue_plus). It is free for
personal, hobby, non-profit and education use, which is how the app declares it
(`License.nonprofit` in `lib/dealer_ble.dart`). If you ever sell the dealer or the app, you
would need its commercial licence or a different BLE library.
