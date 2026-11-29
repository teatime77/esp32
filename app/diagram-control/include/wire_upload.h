/**
 * @file wire_upload.h
 * @brief 生成した接続表でコード・PC一覧を受信する共通領域。
 */
#pragma once
#include <memory>
#include <uroa_wire.generated.h>

/**
 * @brief BEGINで確保、DATAで連続コピー、COMMITで封印する。部分受信を機能へ公開しない。
 * @details ID・世代・形式の版・最大フレーム長は呼出元が検査する。
 * コード受信器はmutex内、PC一覧はloop()だけで操作する。VM検証・開始と返信は所有者が行う。
 * 無進捗期限は生成した接続表からexpired()で判断する。
 * 先頭の結果番号0〜4はTransferCodeとDebugCodeで共通。生成時にも一致を検査する。
 */
class WireUpload {
    public:
    std::unique_ptr<uint8_t[]> bytes; ///< 未確定内容。COMMIT後に所有者が検証・採用する。
    uint32_t total = 0; ///< 全体のバイト数。生成した単位から変換し上限内に制限する。
    uint32_t received = 0; ///< 連続してコピー済みのバイト数。
    uint32_t lastReceive = 0; ///< 最終受理時刻。expired()が無進捗期限を判断する。
    bool receiving = false; ///< BEGIN受理後、COMMIT前。
    bool sealed = false; ///< 全件受信・COMMIT済み。所有者がloop()で処理する。

    /**
     * @brief 生成した操作・領域・単位を使い、確保・範囲確認・コピー・封印する。
     * @param layout .protoから生成した接続表。
     * @param op 受信した操作番号。
     * @param data 共通ヘッダー以上を保証した入力。
     * @param length 入力長。
     * @param maximum 受信できるバイト数の上限。
     * @return 共通の成功・形式・順序・範囲・メモリ結果。
     */
    uroa::wire::TransferCode::Value accept(
        const uroa::wire::UploadLayout &layout, uint8_t op, const uint8_t *data, size_t length, size_t maximum);
    /**
     * @brief .protoの受信無進捗期限を超えたか判定する。失敗の通知と取消は所有者が行う。
     * @param layout 受信している転送の接続表。
     * @return 未確定の受信が期限を超えたらtrue。
     */
    bool expired(const uroa::wire::UploadLayout &layout) const;
    /**
     * @brief 領域と受信状態を破棄する。結果表示用のtotal/receivedは保持する。
     */
    void cancel();
};
