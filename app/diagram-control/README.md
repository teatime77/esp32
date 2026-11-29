# diagram-control

RPC生成化1〜6では機器一覧・Telemetry・コード転送・デバッグ・Python RPCとWi-Fiの外側の読み書きを生成codecへ接続した。生成元は[wire.proto](../../../uroa/diagram/rpc/wire.proto)・[transport.proto](../../../uroa/diagram/rpc/transport.proto)、生成・ビルド手順は[検証記録](../../docs/build-and-test.md)を参照する。必要な生成方向だけを残し、Protocolの旧codec窓口・重複型／番号も整理した。認証・実行世代とloop()での機器／VM処理は既存の所有者が担当する。

教材の通信簡略化の初回改善では、コード・PC一覧・Snapshot・Python RPC登録の追加CRCとデバッグの自動再送を削除した。変更した通信はブラウザとファームウェアを一緒に更新する。長さ・容量・受信位置・世代とコード／PCの意味検証は維持する。通信手順の生成・共通化は[第4段階の計画](../../../uroa/docs/diagram/python/rpc-implementation-plan.md)で継続する。

4-Aでは、コード・行PC・ステップPCの転送接続表、結果照合・返信生成・期限を`.proto`から生成し、[WireUpload](include/wire_upload.h)で領域確保・位置確認・蓄積・封印・無進捗期限を共有する。ブラウザの重複した詳細検証を削除し、内容はESP32で採用前に検証する。IDの寿命・接続世代、状態・値の所有とVM操作は各所有者が担当する。4-Aは実装・静的確認・ビルドまで完了し、実通信・実機は未確認。既存機器等への展開は4-Bで行う。

4-Bの初回改善では、機器一覧の全件復号・検証を生成処理へ置換した。main.cppは生成した型付きの一時出力が全件成功した場合だけ一覧を確定し、STREAMを停止する。ブラウザのブロックも登録情報・測定値の受渡しだけを行い、バイト処理を持たない。4-B全体は進行中で、残作業と未確認範囲は計画・検証記録を参照する。

4-Bの継続作業ではPython RPC登録を同じ転送接続表・共通受信器へ接続し、既存の固定登録バッファーを借用する形にした。Result／要求Eventの照合と返信生成も宣言へ集約した。その後、動的署名のハッシュ生成・転送・照合を削除し、RPC表を同じ接続の次のVM開始へ1回だけ結び付ける形へ変更した。操作別の生成接続・振分け等は残作業で、Future等は未着手。通信の正本は[rpc-protocol.ts](../../../uroa/diagram/ts/ble-wifi/rpc-protocol.ts)と[wire.proto](../../../uroa/diagram/rpc/wire.proto)、今回の確認範囲は[検証記録](../../docs/build-and-test.md)を参照する。

RPC通信はversion 3へ更新した。ブラウザとファームウェアを一緒に更新し、Pythonコードを再ビルド・送信する。公開メソッドの型検査と基本機器APIの固定ABIは維持する。

4-BのSnapshot取得では、位置・長さと再開の停止IDの照合を生成処理へ移し、ブラウザのACK後のData読取り・最終領域へのコピーと分割反復を共通化した。全体・チャンク上限は生成値をESP32の選択処理・VMと共有する。通信の配置・版は維持した。その後の要求生成・振分けへの接続は次段落を参照する。今回の確認範囲は[検証記録](../../docs/build-and-test.md)を参照する。

共通基盤を先に揃える方針へ改訂し、代表経路のデバッグ要求を[wire.proto](../../../uroa/diagram/rpc/wire.proto)のservice/rpcへ接続した。要求組立てと、教材側[生成サービス](include/control_rpc.generated.h)の形式検査・振分けを生成し、[BytecodeDebugger](include/bytecode_debugger.h)にはコード世代の受付と型付きの機能本体を残す。型・ESP32ビルドに加え、Web公開ビルド・成果物の静的確認も再実行で完了した。次に他分野の残る接続をまとめて移行する。手順と残作業は[計画](../../../uroa/docs/diagram/python/rpc-implementation-plan.md)・検証記録を参照する。

uroaのdiagramからESP32の角度・連続回転サーボとIMUをBLEまたはWi-Fiで操作するアプリ。既存の`uroa/esp32-ble-lab/firmware`をもとに、新しい共通ライブラリーの公開状態APIへ移行した。ESP32 DevKit V1、XIAO ESP32-S3 Sense、ESP32-S3 SuperMiniを対象とし、SenseではWi-Fi接続時にJPEGカメラも使える。

## 構成

| ファイル | 役割 |
|---|---|
| [include/config.h](include/config.h) | ピン、角度・パルス範囲、UUID、期限、教材用の公開設定 |
| [include/device_name.h](include/device_name.h)・[src/device_name.cpp](src/device_name.cpp) | 基板固有番号を含むBLE／Wi-Fi表示名の生成 |
| [src/main.cpp](src/main.cpp) | 指令キュー、停止、サーボ補間、IMU・距離通知、超音波測定タスクとBLE/Wi-Fi連携 |
| [include/control_rpc.generated.h](include/control_rpc.generated.h)・[src/control_rpc.generated.cpp](src/control_rpc.generated.cpp) | device.protoから生成する通常指令の受理・型付き振分け・Status作成。手動編集しない |
| [include/control_transport.h](include/control_transport.h)・[src/control_transport.cpp](src/control_transport.cpp) | 通常通信の接続照合とStatus・Telemetryの共通配送 |
| [include/control_session.h](include/control_session.h) | BLE／Wi-Fiの受信元と接続世代、loop()の停止優先コンテキスト |
| [include/bytecode_receiver.h](include/bytecode_receiver.h)・[src/bytecode_receiver.cpp](src/bytecode_receiver.cpp) | 分割バイトコードの検証・RAM保持・確定世代の更新 |
| [include/bytecode_vm.h](include/bytecode_vm.h)・[src/bytecode_vm.cpp](src/bytecode_vm.cpp) | 値スロットVMとネイティブ呼出しの登録API。loop()から最大128命令ずつ実行 |
| [include/bytecode_heap.h](include/bytecode_heap.h)・[src/bytecode_heap.cpp](src/bytecode_heap.cpp) | VMのGCヒープ基盤。確保・根・回収点と未対応範囲はVMとヒープの仕様コメントを参照 |
| [include/numpy_native.h](include/numpy_native.h)・[src/numpy_native.cpp](src/numpy_native.cpp) | 数値・object NumPyサブセットの生成・全軸添字・属性。共有関数IDとoptionIdでVMから接続 |
| [include/bytecode_debugger.h](include/bytecode_debugger.h)・[src/bytecode_debugger.cpp](src/bytecode_debugger.cpp) | BLE／Wi-Fiのブレークポイント一覧と停止Snapshotの通信 |
| [include/device_api.generated.h](include/device_api.generated.h)・[src/device_api.generated.cpp](src/device_api.generated.cpp) | device.pyiから生成する型・スタブ・ABIハッシュ・ID表 |
| [include/device_native.h](include/device_native.h)・[src/device_native.cpp](src/device_native.cpp) | 既存ドライバーを使うPython機器APIの実装 |
| [include/network.h](include/network.h)・[src/network.cpp](src/network.cpp) | WifiNetworkへ設定・カメラ処理を渡す |
| [include/camera.h](include/camera.h)・[src/camera.cpp](src/camera.cpp) | Senseのカメラ初期化・公開atomic・JPEG応答 |
| [platformio.ini](platformio.ini) | 対象基板と共通ライブラリーの相対参照 |

`.h`に宣言、`.cpp`に実装を置く。`imu.available`や`servos.states[ch]`を直接参照し、通信状態は`connected.load()`・`generation.load()`で読む。カメラも`cameraReady.load()`で参照し、値を返すだけの`cameraAvailable()`は作らない。

BLE／Wi-Fiの表示名と基板固有番号の形式は[device_name.cppの仕様コメント](src/device_name.cpp)を参照する。起動時のシリアルログ`Device name:`でも生成した名前を確認できる。

## Pythonバイトコードの実行

プログラム転送・VM操作・デバッグの両経路の分担は[bytecode-transfer.ts](../../../uroa/diagram/ts/ble-wifi/bytecode-transfer.ts)と[debug-protocol.ts](../../../uroa/diagram/ts/ble-wifi/debug-protocol.ts)、受信元への配送は[ControlTransport](include/control_transport.h)、Wi-Fiの独立したRead窓口は[uroa_wifi.cppのcontrolValueHTTP()](../../lib/wifi/src/uroa_wifi.cpp)を参照する。

デバッグ通信の入口と担当範囲は[bytecode_debugger.cpp](src/bytecode_debugger.cpp)、通信仕様の正本はuroaの[debug-protocol.ts](../../../uroa/diagram/ts/ble-wifi/debug-protocol.ts)、呼出し例は[device-connection.tsのsendBreakpoints()](../../../uroa/diagram/ts/ble-wifi/device-connection.ts)を参照する。行と命令PCの対応は[bytecode.ts](../../../uroa/diagram/ts/python/bytecode.ts)、停止時の最大化・所有権・操作は[PythonBlock](../../../uroa/diagram/ts/python/python-block.ts)、変数・構造体・Call Stackの表示は[debugger-view.ts](../../../uroa/diagram/ts/python/debugger-view.ts)、再開と3種のステップ制御は[BytecodeVM::resumeDebug()](src/bytecode_vm.cpp)を参照する。ビルドと未確認の通信・実機境界は[検証記録](../../docs/build-and-test.md)に置く。

PythonBlockのStartによる一括転送・検証後開始、受信領域と通信サイズの正本は[Web側の転送仕様コメント](../../../uroa/diagram/ts/ble-wifi/bytecode-transfer.ts)と[受信器](src/bytecode_receiver.cpp)を参照する。旧開発用送信ボタンは削除済み。VMはバイナリversion=7に対応し、ABI・登録API・呼出しと参照共有の検査は[VM仕様](src/bytecode_vm.cpp)を参照する。ユーザークラス・既存record・数値／object ndarrayはGC本体で扱う。構築・属性アクセス・ネイティブ変換は同ソース、NumPyの対応範囲は[numpy_native.cpp](src/numpy_native.cpp)、参照のclassId表示は[debugger-view.ts](../../../uroa/diagram/ts/python/debugger-view.ts)を参照する。

開始・停止と最終状態の担当は[main.cpp](src/main.cpp)、停止値・ステップ操作は[BytecodeDebugger](src/bytecode_debugger.cpp)を参照する。生成スタブはsetup()で登録する。機器ごとの単位・初期化・制約は[DeviceNative](src/device_native.cpp)、待機・呼出しは[BytecodeVM::callNative](src/bytecode_vm.cpp)を参照する。Flash保存は未実装。

Python VMから呼ぶC数値カーネルの概要は[簡易版](docs/numeric-kernel-overview.md)、接続設計は[詳細版](docs/numeric-kernel.md)を参照する。構文・意味解析、型付き中間表現、共通Cと登録情報の生成、ブラウザ用VM・Cコンパイラー・同期実行の接続まで実装済み。PythonBlockの実行先で「ブラウザ」を選び、Startで実行する。使い方と資産生成は[ブラウザ用ホスト](browser/README.md)を参照する。ESP32は従来のversion 7を使い、カーネルの組込みは後続工程とする。

ESP32→ブラウザVMのRPCは、[段階別計画](../../../uroa/docs/diagram/python/rpc-implementation-plan.md)の第3段階まで実装した。BLEの戻り値なし・整数0〜1引数を扱い、PythonBlockをブラウザ用・ESP32用の各1個に分けてESP32側から開始する。ブラウザ用ホストのREADMEに操作例を記載した。登録と要求キューは[bytecode_rpc.h](include/bytecode_rpc.h)、通信契約は[rpc-protocol.ts](../../../uroa/diagram/ts/ble-wifi/rpc-protocol.ts)を参照する。Future・配列・Wi-Fi配送、Plotly.js・Three.jsは後続作業。実通信・実機は未確認。

API変更後はuroaルートで`python diagram/python/generate-device-api.py`を実行し、JSONとC++の3成果物を一緒に更新する。生成物の一致確認は`--check`、JSONだけの生成は`--json-only`。ESP32のビルドは生成済みC++を使うため、ESP32リポジトリーだけでも可能。入力・生成の仕様は[生成プログラム](../../../uroa/diagram/python/generate-device-api.py)と[変換処理](../../../uroa/diagram/python/device_api_cpp.py)を参照する。

数値NumPy配列の呼出し例。shapeの長さは関数の実行時に決まり、戻り値は本体参照を共有する。対応範囲・初期化・変換は[numpy_native.cpp](src/numpy_native.cpp)、型と配置は[semantic.ts](../../../uroa/diagram/ts/python/semantic.ts)のコメントを参照する。この例の実機実行は未確認。

```python
import numpy as np

def make_image(height, width):
    return np.zeros((height, width), dtype=np.uint8)

image = make_image(3, 4)
image[1, 2] = 200
width = image.shape[1]
pixel = image[-2, 2]
print(f"{pixel}")
```

object配列へ通常関数で生成した参照を格納する例。要素型の推論・合流は[semantic.ts](../../../uroa/diagram/ts/python/semantic.ts)、初期化・要素検査・Noneアクセスは[numpy_native.cpp](src/numpy_native.cpp)と[VM](src/bytecode_vm.cpp)を参照する。dtype=objectはnp.object_でも指定できる。この例の実機実行は未確認。

```python
import numpy as np

class Item:
    def __init__(self, value):
        self.value = value

def set_item(dst):
    dst[0] = Item(42)

items = np.empty(2, dtype=object)
set_item(items)
item = items[0]
print(f"{item.value}")
```

PythonBlockから待機を使う例。`sleep`はimportなしで呼び出せる。単位・待機・取消とVMとの分担は[function_sleepの仕様コメント](src/device_native.cpp)を参照する。API追加でABI指紋が変わるため、更新したファームウェアと生成済みdevice-api.jsonを組み合わせ、バイトコードを再ビルド・送信する。

```python
while True:
    print("tick")
    sleep(1.0)
```

プログラムの経過時間はimportなしの`time()`で取得する。起点・精度・VMとの分担は[function_timeの仕様コメント](src/device_native.cpp)を参照する。API追加後は生成物とファームウェアを更新し、バイトコードを再ビルド・送信する。

三角関数はimportなしの`sin(angle)`・`cos(angle)`・`tan(angle)`で使う。単位・精度・不正値の扱いは[生成スタブのinvokeFloatUnary仕様コメント](src/device_api.generated.cpp)を参照する。

数値関数は`min(a, b)`・`max(a, b)`・`floor(value)`・`ceil(value)`・`modf(value)`・`acos(value)`・`asin(value)`・`atan2(y, x)`・`abs(value)`を使える。引数と戻り値の仕様は[生成スタブのinvokeFloatUnary／invokeFloatBinaryコメント](src/device_api.generated.cpp)、宣言は[device.pyi](../../../uroa/diagram/python/device.pyi)を参照する。API追加後は生成済みJSONとファームウェアを更新し、バイトコードを再ビルド・送信する。

SSD1306は[Adafruit SSD1306](https://github.com/adafruit/Adafruit_SSD1306)とGFXを使用する。配線と寸法の設定は[config.h](include/config.h)、実装上のフォント制限は[Display_print](src/device_native.cpp)を参照する。

## ビルドと書き込み

VS Codeで`app/diagram-control/`を開き、PlatformIOの対象環境を選ぶ。既定は`supermini_esp32s3`。DOIT ESP32 DEVKIT V1では`esp32dev`（`board = esp32doit-devkit-v1`）、XIAOでは`xiao_esp32s3`を指定する。以下はリポジトリールートから実行する。

```powershell
pio run --project-dir app/diagram-control -e esp32dev
pio run --project-dir app/diagram-control -e xiao_esp32s3
pio run --project-dir app/diagram-control -e supermini_esp32s3
# 書き込み先のCOM番号と対象環境を実機に合わせて指定する。
pio run --project-dir app/diagram-control -e xiao_esp32s3 -t upload --upload-port COM4
pio device monitor --project-dir app/diagram-control -e xiao_esp32s3 --port COM4
```

`pio`がPATHにない場合は`& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"`を使う。COM番号はソースへ固定していない。XIAOのMonitorにはDTR=1、RTS=0を設定し、速度は115200bpsとする。ライブラリーは`../../lib/`から参照するため、アプリだけでなくリポジトリー全体を取得する。

## 配線

[配線表](docs/wiring.md)を参照する。DevKitはSDA=GPIO21・SCL=GPIO22、XIAOはSDA=D4/GPIO5・SCL=D5/GPIO6、SuperMiniはSDA=GPIO8・SCL=GPIO9。PCA9685（0x40）とGY-521（0x68/0x69）を共通の100kHz I2Cへ接続する。サーボ電源は外部5V、I2Cのロジックとプルアップは3.3V、GNDは共通とする。

DOIT ESP32 DEVKIT V1のHC-SR04はTRIG=GPIO25、ECHO=GPIO26とし、`include/config.h`で指定する。`src/main.cpp`がこの値を`HcSr04::Config`へ渡し、`setup()`が開始する専用タスクでGPIOを初期化・測定する。ECHOは分圧またはレベル変換して入力する。起動ログの`GPIO init=OK`はGPIO設定の成功であり、センサー検出・測定成功を示さない。DeviceInfoへの距離センサー登録とSTREAM開始後に測定し、mm単位のuint16として送る。XIAOとSuperMiniは両ピンを`-1`として測定タスクを開始しない。[配線表](docs/wiring.md#hc-sr04doit-esp32-devkit-v1)を参照する。

SenseのカメラにはPSRAMが必要。画像はJPEG、320×240、品質16、フレームバッファー1個。カメラなし・PSRAMなしでは利用不可として扱う。マイク・SDカードは使わない。DevKitとSuperMiniのカメラ要求はHTTP 503となる。

## diagramから使う

1. uroa側で`npm.cmd run dev`を起動し、ChromeなどWeb Bluetooth対応ブラウザーでdiagramを開く。別端末から使う場合はHTTPSが必要。
2. 機器接続ブロックで、起動ログ`Device name:`に表示された機種名と固有番号付きの名前を選ぶ。名前の生成は[device_name.cpp](src/device_name.cpp)を参照する。サービスUUIDは既存BLE Labと同じで、diagram側の変更は不要。
3. サーボはServoMotorBlockのCHと角度／速度モードを選ぶ。角度は「90°で有効化」の後に指定し、受付範囲とパルス換算は[config.hのMIN_ANGLE付近の仕様コメント](include/config.h)を参照する。移動時間は0〜10000ms。速度は「0%で有効化」の後に−100〜100%を指定し、時間補間はしない。CHは0〜15。モード変更はCHを無効化し、再有効化を必要とする。
4. IMUBlockを置くとdiagramがSTREAMを要求する。gyro・accを先頭のIMU出力からPlotBlockへ渡せる。このアプリは倒立用Balance通知を送らない。
5. 「全サーボ停止」またはdiagramのStopで全PWMと待機指令を止める。センサー通知は継続し、STREAM=0で通知を停止する。

## Wi-Fi接続とカメラ

BLE接続後にdiagramの「Wi-Fi設定／接続」を開き、SSIDとパスワードを設定する。OSからペアリングコードを求められた場合は、`config.h`の教材用共通値を使う。Wi-Fi認証情報はNVSに保存し、ソースやログには追加しない。

接続キーはdiagram側と一致する公開の教材用固定値を引き継ぐ。実際の秘密情報をソースへ追加するための設定ではない。NVS名前空間は`uroa-net`を維持し、既存の基板IDとWi-Fi設定を利用できる形式とする。

Wi-Fiで制御権を取得するとBLE指令を抑止し、BLEを遅延停止する。Wi-Fi制御権の解除時はBLEを再開する。サーボとIMUは同じブロックから操作する。SenseではCameraBlockからXIAOカメラを選択し、認証付きのJPEG取得を使う。HTTP=80、WebSocket=81、画像HTTP=82、mDNSとHMAC認証は共通Wi-Fiライブラリーの実装を使う。

## 停止と通信仕様

- 起動時、接続・切断時、制御権変更時、キュー飽和時は全PWMとセンサー通知を停止する。再接続で自動ARMしない。
- STOPは通常の16件の指令キューを迂回する。全PWMと待機指令を停止し、センサー通知は継続する。
- 1周に通常指令を最大4件処理し、受信元と接続世代が一致するものだけ実行する。
- 有効形式の指令が5秒間ない場合、全PWMとセンサー通知を停止する。diagramは通常1.5秒周期でPINGを送る。
- I2Cは初期化時のsetup()と制御ループだけで操作する。通信コールバックはコピーと停止要求を行う。
- MOVEのACKと角度は受付結果・内部指令値であり、実角度や移動完了の測定結果ではない。

バイナリ形式は[protocol.md](docs/protocol.md)を参照する。Commandは10byte、Statusは12byte、センサー通知はBLE・Wi-Fiとも後述のversion=3を使う。共通ライブラリーの範囲検査・補間・同期を利用する。

DeviceInfoはBLE・Wi-Fiの共通窓口から登録する。配送・受付と検証完了の区別は[control-connection.tsのsendDeviceInfo()](../../../uroa/diagram/ts/ble-wifi/control-connection.ts)、ESP32の検証・置換は[main.cppのreceiveDeviceInfo()/handleDeviceInfo()](src/main.cpp)、Wi-Fiの窓口は[uroa_wifi.cppのdispatchControl()](../../lib/wifi/src/uroa_wifi.cpp)を参照する。

センサー通知はversion=3の8バイトヘッダーに、DeviceInfo順でIMU（種別0・13バイト）と超音波距離（種別2・3バイト）を連結する。距離は20〜4000mmのuint16 little endian、未測定・失敗は`0xFFFF`。同種別の複数ブロックは同じ物理センサーの値を共有する。サーボは通知に含めず、IMU9AxisとCameraを含むSTREAMは未対応。距離だけならIMUは不要。距離のGPIO未割り当てや測定タスク確保失敗はHARDWAREエラー。DeviceInfo未受信はFORMATエラーになる。

超音波測定は専用タスクで行い、各処理後に`ULTRASONIC_SAMPLE_INTERVAL_MS`（既定100ms）待機する。`loop()`は最新1件をキューから取得し、20Hz通知では結果を再利用する。同期測定の待機をサーボ・STOP処理へ追加しない。STREAM開始・停止、機器一覧の置換、接続・制御権の変更では測定要求の世代を切り替え、旧世代の結果を送らない。DeviceInfoを置き換えるとSTREAMを停止するので再要求が必要。明示STOPは全PWMを停止するがSTREAMと測定は継続する。

通知長は`8 + 13 × IMU数 + 3 × 距離数`。距離1個は11バイト、IMU1個と距離1個は24バイト（BLEでは最低MTU 27）。最大長268バイト・希望MTU 271を維持し、合意MTUが不足するSTREAMはRANGEエラーで拒否する。Wi-Fiでも同じ形式を使う。旧version=1のIMU通知は廃止済み。

diagram側は今回変更していない。既存のIMUだけの通知は同じバイト形式だが、距離レコードの受信と距離用のSTREAM要求はブラウザー側の後続作業。ファームウェアの送信対応とブラウザーでの距離利用は区別する。

## 確認範囲

Pythonの`Display`からSSD1306を使う方法とC++の例は[Displayライブラリー](../../lib/display/README.md)を参照する。表示器の寸法・アドレスは`include/config.h`、VMとの接続仕様は`src/device_native.cpp`のコメントに記載する。

検証結果は[ビルドと検証](../../docs/build-and-test.md)へ記録する。ビルドと実機の動作確認を区別し、Upload・実BLE/Wi-Fi・カメラ・サーボ・IMUの確認は実施後に記録する。

元のMITライセンス表記は[LICENSE](LICENSE)に保持する。

## 連続回転サーボ

FS90Rでは速度0%が中立パルス、正負が回転方向を表す。実測速度ではない。「速度0で停止」は有効状態を保ち、「このCHを無効化」と全体STOPはPWMを無効化する。中立や回転方向は個体・取り付けに合わせて確認する。

CHごとの中立と反転は、`src/main.cpp`の`servoConfig()`で返す前に設定できる。

```cpp
config.speed[0].neutralUs = 1500;
config.speed[0].spanUs = 500;
config.speed[0].direction = 1;
config.speed[1].direction = -1;
```

新しい速度操作にはこのアプリの更新後のファームウェアが必要。旧BLE Labでは角度操作を引き続き利用できるが、速度操作は拒否される。通信形式は[Protocol拡張](docs/protocol.md)を参照する。

## ESP32-S3 SuperMini

VS CodeのPlatformIO Project Tasksで`supermini_esp32s3`を選び、Build・Upload・Monitorを実行する。既定環境も`supermini_esp32s3`になっている。以下はリポジトリールートからの例。COM5は実際の接続ポートへ合わせる。

```powershell
pio run --project-dir app/diagram-control -e supermini_esp32s3
pio run --project-dir app/diagram-control -e supermini_esp32s3 -t upload --upload-port COM5
pio device monitor --project-dir app/diagram-control -e supermini_esp32s3 --port COM5
```

既存のSuperMini教材と同じGPIO8/9と4MB Flashの構成を引き継ぐ。PlatformIOの汎用S3ボード定義を基に、Flash 4MB・DIO・4MB用パーティション・USB CDCを指定し、PSRAMを前提としない。SuperMiniの製品名だけで全基板のFlash容量や配線を自動判別するものではない。

BLE表示名は起動ログ`Device name:`で確認する。生成形式は[device_name.cpp](src/device_name.cpp)を参照する。ServoMotorBlockの角度／速度指定、IMUBlock、BLEによるWi-Fi設定とWi-Fi制御は共通。カメラは搭載しない構成で、CameraBlockのXIAO画像取得は利用しない。起動時の期待ログは`I2C config: SDA=GPIO8 SCL=GPIO9 ...`。PWMの自動有効化は行わず、SG90は90度、FS90Rは速度0%で明示的に有効化する。

新しい環境のビルド結果と実機確認の範囲は[検証記録](../../docs/build-and-test.md)を参照する。
