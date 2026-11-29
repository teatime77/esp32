/**
 * @file rpc_types.h
 * @brief 両端で同じRpc・ByteSender・ByteReceiver・RpcDeadlineが使う公開型を宣言する。
 * @details uroa_rpc.hは配送、byte_sender.hとbyte_receiver.hはuint8列、rpc_deadline.hは共通期限を担当する。
 * Codeと上限は実装時にuroa/diagram/rpcから共通生成する。パケット配置やVM値はここに持たない。
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <memory>

/**
 * @brief transport側が定義する接続元の経路。
 */
enum class ControlSource : uint8_t;

/**
 * @brief transport側が定義する接続元と接続世代。
 */
struct ControlSession;

namespace uroa {
    /**
     * @brief Promiseの失敗とFutureのerrorに対応する共通分類。
     */
    enum class RpcCode : uint8_t {
        Ok = 0, ///< 成功。
        Cancelled = 1, ///< Stopまたは取消。
        DeadlineExceeded = 2, ///< 結果待ちまたは転送無進捗の期限切れ。
        Unavailable = 3, ///< 接続または実行先が利用不能。
        Unsupported = 4, ///< 未対応の操作・メソッド。
        InvalidArgument = 5, ///< 型・長さ・範囲が不正。
        Busy = 6, ///< 要求数・待ち列・保持容量の上限。
        Device = 7, ///< 機器の拒否またはブラウザVMの実行失敗。
        Internal = 8, ///< その他の内部失敗。
    };

    /**
     * @brief 生成元で一度だけ管理する完成形の共通値。
     */
    struct RpcLimits {
        static constexpr uint32_t ResultTimeoutMs = 10000; ///< 結果待ちの共通期限。単位はms。
        static constexpr uint32_t TransferIdleTimeoutMs = 5000; ///< 転送無進捗の共通期限。単位はms。
        static constexpr size_t PendingCalls = 32; ///< ブラウザ共通APIの同時呼出し上限。
        static constexpr size_t RemoteRequests = 8; ///< ESP32発の未完了要求上限。
        static constexpr size_t RemoteBindings = 32; ///< Python公開bindingの上限。
        static constexpr size_t Arguments = 32; ///< selfを除いた明示引数の上限。
        static constexpr size_t StringBytes = 1024; ///< 1文字列のUTF-8バイト数上限。
        static constexpr size_t RemoteBodyBytes = 8192; ///< Browserの引数本体または結果本体の上限。
        static constexpr size_t CodeImageBytes = 131072; ///< コードイメージの上限。付随するPC等を含めない。
        static constexpr size_t SnapshotBytes = 262144; ///< Snapshot全体のバイト数上限。
        static constexpr uint32_t PollMs = 100; ///< ブラウザがESP32発要求を読む共通間隔。単位はms。
    };

    /**
     * @brief 所有しないuint8列。有効期間は呼出し元が保証する。
     */
    struct RpcByteView {
        const uint8_t *data = nullptr; ///< 借用する領域。lengthが0ならnullptrも可。
        size_t length = 0; ///< 有効なバイト数。全体コピーはしない。
    };

    /**
     * @brief コピーせず所有を移すuint8列。
     */
    struct RpcOwnedBytes {
        std::unique_ptr<uint8_t[]> data; ///< 成功した受渡しで移譲する領域。元の所有者は以後使用しない。
        size_t length = 0; ///< 有効なバイト数。移譲後は0とする。
    };

    /**
     * @brief 非同期の結果返送まで値として保持できる要求識別。
     * @details 受信時に全フィールドを設定する。接続オブジェクトへの借用参照を持たず、
     * ブラウザ側と同じsource・generation・run・id・channelで旧要求を排除する。
     */
    struct RpcContext {
        ControlSource source; ///< 要求を受けた経路。
        uint32_t generation = 0; ///< 要求を受けた接続世代。
        uint32_t run = 0; ///< 実行nonce。固定サービスでは0。
        uint32_t id = 0; ///< 実行内で再利用しない要求ID。
        uint16_t channel = 0; ///< 生成経路表のローカルchannel。
    };

    /**
     * @brief 固定サービスまたはPython公開メソッドの参照。
     */
    struct RpcMethod {
        uint16_t service = 0; ///< 生成した固定サービス番号。
        uint16_t method = 0; ///< サービスまたは公開オブジェクト内のメソッド番号。
        uint16_t object = 0; ///< Browser公開オブジェクト番号。固定サービスでは0。
        bool expectsResult = false; ///< trueなら受付ACK後も実行結果を待つ。
    };

    /**
     * @brief requestの即時受付結果。実行完了やVM Futureではない。
     */
    struct RpcRequest {
        RpcCode code = RpcCode::Ok; ///< ローカル受付の結果。
        uint32_t id = 0; ///< 成功時の非0の要求ID。失敗時は0。
    };

    /**
     * @brief replyへ所有を移す実行結果。大きい本体も共通ByteSenderで送る。
     */
    struct RpcReply {
        RpcCode code = RpcCode::Ok; ///< 成功・失敗分類。
        RpcOwnedBytes payload; ///< 符号化済み本体。reply成功時だけ所有を移す。
        uint16_t deviceCode = 0; ///< 詳細が必要な元の機器番号。詳細がなければ0。
    };

    /**
     * @brief takeResultの出力先。機能側が結果と本体の所有を受け取る。
     */
    struct RpcCompletion {
        uint32_t run = 0; ///< 結果が属する実行nonce。
        uint32_t id = 0; ///< 対応する要求ID。
        RpcCode code = RpcCode::Ok; ///< 成功・失敗分類。
        RpcOwnedBytes payload; ///< 全件受信・検証済みの本体。
        uint16_t deviceCode = 0; ///< 詳細が必要な元の機器番号。詳細がなければ0。
    };

    /**
     * @brief subscribeの即時受付結果。
     */
    struct RpcSubscription {
        RpcCode code = RpcCode::Ok; ///< 購読登録の結果。
        uint32_t id = 0; ///< 成功時の非0のローカル購読ID。失敗時は0。
    };

    /**
     * @brief 制御ループから呼ぶ通知先。C++のcontextはTypeScriptのクロージャーに相当する。
     */
    struct RpcListener {
        void *context = nullptr; ///< 通知先の所有者。unsubscribeまで保持する。
        /**
         * @brief 現接続の検証済み通知を受ける。
         * @param context 通知先の所有者。
         * @param request 値コピーできる通知識別。
         * @param bytes 呼出し中だけ借用する通知本体。保存する場合は必要な分だけコピーする。
         */
        void (*receive)(void *context, const RpcContext &request, RpcByteView bytes) = nullptr;
    };
}
