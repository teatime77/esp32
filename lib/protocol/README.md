# UroaProtocolCore

uroaのdiagram/ts/protocolと左右対称なProtocolの**宣言だけ**を置く。

- [uroa_protocol.h](include/uroa_protocol.h)：要求・結果・通知・段階転送・値のencode／decode、channel情報、優先STOP識別。
- [protocol_types.h](include/protocol_types.h)：共通Code、byte列、メソッド参照、出力領域、経路情報。
- [uroa_protocol.cpp](src/uroa_protocol.cpp)：includeのみ。関数本体はない。

型付きProtocolRequest／Result／Notification／Transfer／Valueの本体は今後.protoから生成する。現時点ではC++の前方宣言と、TypeScriptの未作成生成モジュールへの型参照に留める。通信データのフィールド・バイト位置は手で重複定義しない。

旧protocolの8ファイルは[protocol-legacy](../protocol-legacy/README.md)に内容を変えず保存した。現行アプリと旧生成器は退避先を参照する。新しいライブラリーはまだアプリへ接続していない。

Protocolは接続・認証・待ち列・期限を持たず、入力境界の形式検査と変換を担当する。Codeと公開型は実装時に共通生成へ接続する。現在の依存はC++標準ヘッダーだけで、処理・通信・ビルドの確認は行っていない。
