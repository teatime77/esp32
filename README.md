# ESP32教材と共有ライブラリー

VS CodeとPlatformIOで開発するESP32向けの教材アプリと共通C++ライブラリー。共有部分はuroaの`esp32/lib/`をもとに、ヘッダーと実装を分離し、単純なアクセサを公開メンバーへ変更した。共有ライブラリーと、diagramから指示して動かす[diagram-control](app/diagram-control/README.md)を配置する。倒立ロボットのアプリは含めない。現行アプリは生成protocol・共通transport／Rpcと機能servicesを利用する。protocol-legacyは保存専用とする。

```text
esp32/
├─ AGENTS.md
├─ docs/
├─ app/
│  └─ diagram-control/
└─ lib/
   ├─ ble/       # BleTransport
   ├─ wifi/      # WifiNetwork
   ├─ protocol-legacy/ # 既存Protocolと生成codecを保存
   ├─ protocol/  # 対称なProtocolと生成codec
   ├─ transport/ # 対称なControlTransportの実装
   ├─ rpc/       # 対称なRpc・送受信器・期限の実装
   ├─ services/  # 機器・プログラム・デバッグ・Browser接続
   ├─ vm/        # 共有VM・heap・format・numpy_native
   ├─ camera/    # XIAOカメラ取得
   ├─ servo/     # Pca9685Servos
   ├─ imu/       # Mpu6050
   ├─ plot/      # PlotTelemetry
   ├─ ultrasonic/ # HcSr04
   └─ display/   # Ssd1306Display
```

各ライブラリーは`library.json`、`README.md`、`include/uroa_*.h`、`src/uroa_*.cpp`を持つ。PlatformIOの既定値で`include/`と`src/`を利用できる。各ライブラリーのREADMEに呼び出し例と制約を記載する。

| ライブラリー | 目的 |
|---|---|
| [ble](lib/ble/README.md) | BLE指令受信、接続世代、Status/Telemetry通知、認証済み設定窓口 |
| [wifi](lib/wifi/README.md) | Wi-Fi設定、NVS、mDNS、認証付きHTTP/WebSocket |
| [protocol-legacy](lib/protocol-legacy/README.md) | 現行アプリが使う指令・Status・IMUと生成codec。元の内容を保存 |
| [protocol](lib/protocol/README.md) | 両端で同じ符号化・復号・経路情報と生成codec |
| [transport](lib/transport/README.md) | 両端で同じ送受信受付・接続通知の宣言 |
| [rpc](lib/rpc/README.md) | 両端で同じ要求管理・uint8列転送・期限の宣言 |
| [servo](lib/servo/README.md) | PCA9685の角度／連続回転サーボ16CH、明示ARM、角度補間、速度指令、停止 |
| [imu](lib/imu/README.md) | MPU-6050の探索・初期化・14バイト取得 |
| [plot](lib/plot/README.md) | 6系列を20バイトのプロット通知へ変換 |
| [ultrasonic](lib/ultrasonic/README.md) | HC-SR04のGPIO初期化・同期距離測定（cm） |
| [display](lib/display/README.md) | SSD1306の文字・図形描画とI2C分割転送 |

開発は[コーディング規約](docs/coding-style.md)、構成とAPI変更は[設計](docs/architecture.md)、ビルド方法と検証範囲は[検証記録](docs/build-and-test.md)を参照する。

外部依存は`library.json`にバージョンを指定する。Arduino IDEのスケッチブックやグローバルライブラリーの配置には依存しない。現在の対象はPlatformIOの`espressif32`・`framework = arduino`であり、他のArduino製マイコンへの移植を確認済みとはしない。

共有ライブラリーの元のMIT表記は[lib/LICENSE](lib/LICENSE)に保持している。リポジトリーの[LICENSE](LICENSE)も参照する。
