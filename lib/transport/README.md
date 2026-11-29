# UroaTransport

uroaのdiagram/ts/transportと左右対称なControlTransportの**宣言だけ**を置く。

- [uroa_transport.h](include/uroa_transport.h)：begin・tick・currentSession・isCurrent・canUse・maxPayload・send・watch・stop。
- [transport_types.h](include/transport_types.h)：接続識別、準備済みdriver、即時受付結果、受信・送信終了・状態変更の通知。
- [uroa_transport.cpp](src/uroa_transport.cpp)：includeのみ。関数本体はない。

protocolの共通型と生成経路表へ依存する。プロジェクトへの接続時は新しいprotocolと併せて登録する。外部ライブラリーの具体的なI/Oは既存のBLE／Wi-Fi driverが担当し、この宣言では参照だけを持つ。

sendはすぐ戻り、入力フレームはsent通知まで借用する。sentはローカルI/O・Read公開の終了で、相手のRPC受付・処理完了ではない。受信はRpc.enqueueへ渡し、要求待ち列・期限・部分転送をtransportへ重複させない。

機器選択・広告・Wi-Fi参加・HTTPサーバー開始は環境別driverに残す。通常の操作権と認証済みBLE設定窓口はcanUseで区別する。接続状態の正本はdriverが持ち、共通層で同じ状態を複製しない。

現行アプリの同名ControlTransportはまだ移していない。同時に新旧ヘッダーを取り込まない。実装・アプリへの接続・ビルド・通信確認は未実施。
