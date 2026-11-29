/**
 * @file uroa_rpc.h
 * @brief 両端で同じ公開APIを使うRPC共通基盤を宣言する。
 * @details rpc_types.hは公開型、ByteSender／ByteReceiverはuint8列、RpcDeadlineは共通期限を担当する。
 * transportはI/O、生成したprotocolはcodec・配送表、servicesは機器・VM・UIを担当する。
 * TypeScript側のrpc.tsと同じメソッド・処理契約を持ち、環境差はI/Oの接続へ分離する。実装は未追加。
 */
#pragma once
#include "rpc_types.h"

/**
 * @brief transportライブラリーへ移す接続と入出力の所有者。
 */
class ControlTransport;

namespace uroa {
    /**
     * @brief 生成した接続から返信・通知に使う共通RPC。
     */
    class Rpc;

    /**
     * @brief 生成した同期の配送入口。非同期の機能結果は後からRpc::replyで返す。
     */
    struct RpcBindings {
        void *context = nullptr; ///< 機能側の所有者。TypeScriptのクロージャーに相当し、Rpcの稼働中保持する。
        /**
         * @brief 受信を復号して機能へ渡し、受付だけ返す。
         * @param context 機能側の所有者。
         * @param rpc 受付ACK・結果・通知の返送先。
         * @param request 非同期返送まで値コピーできる要求識別。
         * @param bytes 同期呼出し中だけ借用する受信値。
         * @return 機能への受付結果。Worker受付と実行完了は別に扱う。
         */
        RpcCode (*dispatch)(void *context, Rpc &rpc, const RpcContext &request, RpcByteView bytes) = nullptr;
        /**
         * @brief 通常待ち列が満杯でも受け付ける優先STOPを識別する。
         * @param channel 認証・利用条件を確認した受信窓口。
         * @param bytes 同期呼出し中だけ借用する入力。
         * @return 許可された優先STOPならtrue。
         */
        bool (*urgentStop)(uint16_t channel, RpcByteView bytes) = nullptr;
    };

    /**
     * @brief 要求の発行・受付・返信・通知を両側で同じ形に揃える。
     * @details I/Oコールバックはenqueueだけを呼び、機能配送・通知・結果処理はtickから行う。
     * 一回のtickは有限量を処理し、応答待ちで制御ループを止めない。
     * 共通APIは最大32呼出し、Remote要求は最大8件。STOPは通常待ち列の満杯を迂回する。
     * 非公開の保持領域は実装追加時に定義する。現在はアプリへ接続しない。
     */
    class Rpc {
        public:
        /**
         * @brief I/Oを開始しない共通RPCを構築する。
         */
        Rpc();

        /**
         * @brief 通信停止後に所有している要求・領域を解放する。
         */
        ~Rpc();

        /**
         * @brief 接続と要求の所有者を複製しない。
         * @param other 複製元。
         */
        Rpc(const Rpc &other) = delete;

        /**
         * @brief 接続と要求の所有者を代入で複製しない。
         * @param other 複製元。
         * @return 代入先。代入は禁止する。
         */
        Rpc &operator=(const Rpc &other) = delete;

        /**
         * @brief 接続と生成したサービス配送を束縛する。
         * @param transport BLE／Wi-FiのI/O所有者。Rpcより長く保持する。
         * @param bindings 生成した配送と優先STOP識別。参照先も稼働中保持する。
         * @return 準備の受付結果。通信開始・完了を同期的に待たない。
         */
        RpcCode begin(ControlTransport &transport, const RpcBindings &bindings);

        /**
         * @brief I/Oコールバックから入力を所有領域へ一度受け付ける。
         * @param channel 生成経路表の受信先。
         * @param bytes 呼出し中だけ借用する入力。必要な量をコピーして保持する。
         * @param session 認証・操作権の確認済み接続元。識別を値として保持する。
         * @return 受付結果。機能本体を直接実行せず、満杯ならBusy。
         * @details この入口だけ通信タスクから呼べる。排他はRpcが一か所で所有する。
         * 大きい本体は受信器の最終領域へ蓄積し、全体の二重コピーを作らない。
         */
        RpcCode enqueue(uint16_t channel, RpcByteView bytes, const ControlSession &session);

        /**
         * @brief 優先STOP・配送・送受信・通知・共通期限を有限量だけ進める。
         * @param now millis()による現在時刻。単位はms。折返しは差分で扱う。
         */
        void tick(uint32_t now);

        /**
         * @brief 要求を一度登録してすぐ戻る。結果はtakeResultで取り出す。
         * @param method 固定サービスまたはPython公開メソッド。
         * @param payload 符号化済み本体。成功時だけ所有を移し、元を空にする。
         * @param run 登録・コードと対応する実行nonce。固定サービスでは0。
         * @return 即時受付結果と要求ID。失敗時は本体を変更しない。
         */
        RpcRequest request(const RpcMethod &method, RpcOwnedBytes &&payload, uint32_t run);

        /**
         * @brief 完了結果を一度取り出す。VM値への反映はservicesで行う。
         * @param completion 成功時に識別・結果・本体の所有を受け取る。結果がなければ変更しない。
         * @return 一件取り出したらtrue。
         */
        bool takeResult(RpcCompletion &completion);

        /**
         * @brief Worker等が受け付けたことを返す。実行結果とは区別する。
         * @param context 受け付けた要求の値コピー。
         * @return 受付確認の送信登録結果。Futureの結果待ちは解除しない。
         */
        RpcCode acknowledge(const RpcContext &context);

        /**
         * @brief 同じ要求へ実行結果を登録する。大きい本体もByteSenderを使う。
         * @param context 要求識別。古い接続・終了した実行は拒否する。
         * @param result 成功時だけ本体の所有を移し、result.payloadを空にする。
         * @return 返送の受付結果。転送完了をここで待たない。
         */
        RpcCode reply(const RpcContext &context, RpcReply &&result);

        /**
         * @brief 短い通知フレームまたはRead用データを公開する。
         * @param channel 生成した送信先。
         * @param bytes 呼出し中だけ借用し、最終フレームを公開先へコピーする。
         * @param session 接続元と世代。旧接続へは公開しない。
         * @return 公開の受付結果。大きい本体は共通ByteSenderへ渡す。
         */
        RpcCode publish(uint16_t channel, RpcByteView bytes, const ControlSession &session);

        /**
         * @brief 受信通知の購読を登録する。
         * @param channel 生成した受信先。
         * @param listener tickから呼ぶ通知先。参照先は解除まで保持する。
         * @return 登録結果とローカル購読ID。物理STREAMの共有はservicesが担当する。
         */
        RpcSubscription subscribe(uint16_t channel, const RpcListener &listener);

        /**
         * @brief ローカルの通知先を解除する。
         * @param subscriptionId subscribeで受け取った非0のID。
         * @return 解除結果。実行済みの副作用は巻き戻さない。
         */
        RpcCode unsubscribe(uint32_t subscriptionId);

        /**
         * @brief 実行の未完了要求・部分転送・新しい結果採用を終了する。
         * @param run 終了する実行nonce。
         * @param reason 失敗分類。通常のStopはCancelled。
         */
        void cancel(uint32_t run, RpcCode reason = RpcCode::Cancelled);

        /**
         * @brief 旧接続の待ち・転送・購読を失効させる。
         * @param session 切断・経路切替・操作権変更の対象。未完了要求はUnavailableになる。
         */
        void invalidate(const ControlSession &session);
    };
}
