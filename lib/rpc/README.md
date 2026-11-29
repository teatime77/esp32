# UroaRPC

両端で同じ役割と公開メソッドを持つ共通RPCの**宣言だけ**を置く。処理本体とアプリへの接続は未実装。

| 役割 | ESP32 | uroaのdiagram/ts/rpc |
|---|---|---|
| 要求・返信・通知 | [uroa_rpc.h](include/uroa_rpc.h)のRpc | rpc.tsのRpc |
| uint8列の送信 | [byte_sender.h](include/byte_sender.h)のByteSender | byte-sender.tsのByteSender |
| uint8列の受信 | [byte_receiver.h](include/byte_receiver.h)のByteReceiver | byte-receiver.tsのByteReceiver |
| 共通期限 | [rpc_deadline.h](include/rpc_deadline.h)のRpcDeadline | rpc-deadline.tsのRpcDeadline |
| 公開型 | [rpc_types.h](include/rpc_types.h) | rpc-types.ts |

Sender／Receiverは各端末から見た役割を表す。バイトコードはブラウザのSender→ESP32のReceiver、SnapshotはESP32のSender→ブラウザのReceiverへ渡す。旧宣言のwire_upload.h／wire_download.hは削除し、互換ラッパーは設けない。アプリ内の既存WireUploadはまだ変更しない。

両端とも要求を登録してすぐ戻り、tickで有限量を進め、takeResultで完了を取り出す。受付ACKと実行完了を区別する。PromiseやGATTのRead／Write、通信タスクは環境別の接続側で扱う。

日本語コメントに引数・結果・所有権・呼出元を記載する。C++の参照・所有移譲・破棄とTypeScriptの領域参照、C++の関数ポインター用contextとTypeScriptのクロージャーは言語上の差として残す。RpcContextは接続識別の値コピーを持ち、非同期の結果返送まで安全に保持できる。

ControlTransportはtransport側のクラスとして前方宣言し、ControlSession・ControlSourceはtransport_types.hを使う。Code・byte列・メソッド参照はprotocol_types.hで一度だけ宣言する。機器・VM・アプリには依存しない。Codeと上限は実装時に.protoからの共通生成へ接続する。

[src/uroa_rpc.cpp](src/uroa_rpc.cpp)はヘッダーの読込みのみ。本ライブラリーはまだplatformio.iniへ追加していない。宣言したクラスの使用には処理本体が必要で、現在はリンクできない。通信動作の確認も行っていない。
