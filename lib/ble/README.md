# UroaBLE

機器一覧の上限と種別を含む通信番号は生成定義を参照する。BLE初期応答・MTU通知・設定ヘッダーの読み書きは[wire.proto](../../../uroa/diagram/rpc/wire.proto)の生成codecを使う。教材の`lib_deps`には既存の`UroaProtocol`も含める。GATTの所有・暗号化・認証・コピー配送は[uroa_ble.cpp](src/uroa_ble.cpp)が担当する。

ResultとDebug Eventの通信タスク・loop()間の排他・GATT反映は[uroa_ble.cppのonRead()](src/uroa_ble.cpp)、一括転送のフレーム・サイズ・開始条件は[転送仕様コメント](../../../uroa/diagram/ts/ble-wifi/bytecode-transfer.ts)、実行進捗のEventは[デバッグ通信の仕様コメント](../../../uroa/diagram/ts/ble-wifi/debug-protocol.ts)を参照する。

教材の通信簡略化に伴い、コード転送・デバッグの初期Read値も生成した返信生成関数で作り、版・予約領域を生成元に揃える。ブラウザとファームウェアを一緒に更新し、旧通信への自動切替は行わない。

`publishStatus()`と`publishTelemetry()`は、各パケットを`notify(data, length)`へ渡して送信バッファーへコピーする。NimBLE-Arduino 2.3.6の無引数`notify()`はCharacteristicの更新を予約し、送信時にその時点の値を読むため、同じCharacteristicへ連続して書くと先の通知が後の値へ置き換わり得る。倒立教材のBalanceとIMU、連続するStatus応答を別々の内容で送るため、無引数の通知へ戻さない。`setValue()`はStatusのReadで最新値を返すために維持する。通知処理の成功は相手の受信・描画を保証しない。

`uroa_ble.h`の`uroa::BleTransport`はBLEサーバー、接続世代、指令の受信、Status/Telemetry通知と認証済みWi-Fi設定窓口を担当する。NimBLEは基板共通なので稼働するオブジェクトは1個とし、グローバルまたはstaticに置く。

`begin(config, callbacks)`へ名前・サービスと各CharacteristicのUUID・ペアリングコードを渡す。コールバックの責任と公開状態の読み方は[設計](../../docs/architecture.md)を参照する。

接続時のペアリング開始と、通常接続・Wi-Fi設定認証の分担は[uroa_ble.cppの仕様コメント](src/uroa_ble.cpp)を参照する。認証結果は`BLE security: encrypted=... authenticated=... bonded=...`で確認する。

`Config::telemetryMaxLength`はTelemetry Characteristicの最大長、`preferredMtu`は希望するATT MTUで、既定は20バイト／23。大きい通知を使う教材は両方を設定する。実際の合意値は公開atomicの`mtu.load()`で参照し、接続・MTU交渉で更新、切断・停止で23へ戻す。希望値の設定だけでは相手との合意を保証しない。`publishTelemetry()`は最大長と合意MTUから3バイトを引いた上限を超える通知を拒否する。分割通知は行わない。

`Config::deviceInfoUuid`を指定すると、同じServiceへDeviceInfoのWrite用Characteristicを追加する。空なら追加しない。公開定数`DeviceInfoMaxLength`は1回の書込上限20バイトで、`start()`で登録し、`stop()`で参照を解除する。受信内容は専用の`Callbacks::deviceInfo`へ渡し、既存Commandのコールバックへは渡さない。分割転送とアプリ側の受付結果の通知は実装していない。

デバッグ用の設定・コールバック・公開APIは[uroa_ble.h](include/uroa_ble.h)の`debugControlUuid`・`Callbacks::debug`・`publishDebugResult/Event/Data()`を参照する。BLEライブラリーは要求の配送とRead/Notify値の保持を担当し、VMへ直接アクセスしない。教材側の処理は[bytecode_debugger.cpp](../../app/diagram-control/src/bytecode_debugger.cpp)、通信形式の正本はuroaの[debug-protocol.ts](../../../uroa/diagram/ts/ble-wifi/debug-protocol.ts)に置く。

RPC用の設定・コールバック・公開APIは[uroa_ble.h](include/uroa_ble.h)の`rpcControlUuid`等3個・`Callbacks::rpc`・`publishRpcResult/Event()`を参照する。GATTを分離し、受信内容は教材の[bytecode_rpc.cpp](../../app/diagram-control/src/bytecode_rpc.cpp)へコピーしてloop()で処理する。Read用の操作結果・先頭要求はmutexで保持し、GATT反映はonRead()で行う。通信形式の正本は[rpc-protocol.ts](../../../uroa/diagram/ts/ble-wifi/rpc-protocol.ts)。通知の欠落に依存せずReadと受付確認で配送する。

RPCの初期Read値も[wire.proto](../../../uroa/diagram/rpc/wire.proto)から生成した返信関数を使う。登録の共通段階受信と要求キューは教材側で管理し、BLEライブラリーはバッファー保持・配送と認証を担当する。

| コールバック | 呼び出し元・責任 |
|---|---|
| `command(data, length, generation)` | BLEタスク。バッファは呼び出し中だけ有効。すぐコピーして指令キューへ送る |
| `deviceInfo(data, length, generation)` | BLEタスク。バッファは呼出中だけ有効。教材側で長さを検査してキューへコピーし、接続世代を照合して制御ループで解析する。省略時は解釈しない |
| `session(connected, generation)` | BLEタスク。通常の接続・切断で呼ばれる。停止要求を予約する |
| `configure(json)` | 暗号化・MITM認証済みのBLEタスク。完成した設定JSONを渡し、結果JSONを受け取る。省略すると設定Characteristicを作らない |
| `started()` | `start()`の呼び出し元。サービス公開前の初期Status設定に使う |

`connected.load()`と`generation.load()`で古い指令を除外する。`publishStatus()`はREAD値を更新し、接続中は通知も行う。`publishTelemetry()`は接続中だけ通知し、送信APIが受理すればtrue、未接続・通知不可・送信失敗ならfalseを返す。戻り値は相手の受信を保証しない。倒立教材ではBalanceとIMUの送信成功数／試行数を別々に数え、途中から開いたモニターでも現在の状態を確認できる。

設定要求は先頭バイト0/1/2の分割JSON、384バイト未満。設定結果は512バイト以内とする。JSONの操作内容は解釈せず、通常の指令にもCH・角度の判断を行わない。

`stop()`はNimBLEをdeinitし、Characteristicへの参照を解除する。意図的な停止の切断では広告再開・sessionコールバックを行わない。`start()`は設定を再利用してサービス・広告を作り直す。Wi-Fi切り替え中の通知抑止と機器停止は教材側で組み合わせる。稼働中のオブジェクト破棄は扱わない。

`connected`と`generation`は公開の`std::atomic`であり、参照には`.load()`を使う。アプリから値を代入しても接続や制御権は変更できない。変更は通信イベントと操作メソッドに任せる。同期処理・接続世代の扱いは維持する。

ヘッダーは`include/uroa_ble.h`、実装は`src/uroa_ble.cpp`。設定変更・I2C・通信を伴うメソッドの実装は`.cpp`に置く。
