/**
 * @file bytecode_debugger.h
 * @brief BLE／Wi-Fiデバッグ要求のキュー、命令フラグと停止Snapshotをloop()で管理する。
 */
#pragma once
#include <uroa_wire.generated.h>
#include <Arduino.h>
#include <atomic>
#include <memory>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "control_transport.h"
#include "control_rpc.generated.h"
#include "bytecode_receiver.h"
#include "bytecode_vm.h"

/**
 * @brief 通信仕様はuroa/diagram/ts/ble-wifi/debug-protocol.tsを正本とする。
 */
class BytecodeDebugger {
    public:
    /**
     * @brief 稼働中保持する参照を接続する。
     * @param receiver プログラム所有者。
     * @param vm VM。
     * @param transport 通信共通窓口。
     */
    BytecodeDebugger(BytecodeReceiver &receiver, BytecodeVM &vm, ControlTransport &transport);
    /**
     * @brief setup()で固定要求キューを確保する。
     */
    void begin();
    /**
     * @brief 通信タスクで要求をコピーする。
     * @param data 要求。
     * @param length 8〜20。
     * @param session 受信元と接続世代。
     */
    void enqueue(const uint8_t *data, size_t length, ControlSession session);
    /**
     * @brief loop()で接続・プログラム世代と要求を処理する。
     * @param enabled 現接続で処理可能か。
     * @param session 受信元と接続世代。
     */
    void process(bool enabled, ControlSession session);
    /**
     * @brief tick()後に状態を通知し、Pausedへの遷移では不変Snapshotを確保する。
     */
    void publishState();
    /**
     * @brief VMの開始・停止前に旧Snapshotを無効化する。命令フラグは同じプログラムに保持する。
     */
    void invalidateSnapshot();
    /**
     * @brief loop()で一括転送の検証済みPC列を設定する。
     * @return ステップ表の確保と設定に成功したらtrue。
     */
    bool installDeployment();

    private:
    friend struct uroa::wire::DebugServer; ///< 生成した静的振分けだけが内部の型付きハンドラーを呼ぶ。
    /**
     * @brief 専用ACKの結果番号。TypeScript側のdebugProtocol.errorsと共通。
     */
    using Code = uroa::wire::DebugCode::Value;

    /**
     * @brief 通信タスクから渡す固定長のコピー。
     */
    struct Request {
        ControlSession session{}; ///< 通信タスクが要求をコピーしたときの経路と接続世代。
        uint8_t length = 0; ///< bytes内の有効バイト数。enqueue()が8〜20バイトに制限する。
        uint8_t bytes[uroa::wire::DebugHeaderLayout::ByteLength +
            uroa::wire::DebugFrameLimits::Payload]{}; ///< 通信コールバックの入力からコピーした固定長の要求領域。
    };

    /**
     * @brief 要求番号を受理し、今回の返信対象を記録する。
     * @param header 生成した振分けが復号したヘッダー。
     * @return 未処理の番号ならtrue。重複・逆順は返信せず無視する。
     */
    bool begin(const uroa::wire::DebugHeader &header);
    /**
     * @brief 対象コードの存在と世代を確認し、失効時は返信する。
     * @param revision 要求したプログラム世代。
     * @return 現在コードならtrue。
     */
    bool currentProgram(uint32_t revision);
    /**
     * @brief 保持コードの長さを返信する。
     */
    void query();
    /**
     * @brief 未確定のPC転送だけを破棄し、返信する。
     */
    void clear();
    /**
     * @brief 同じ停止のSnapshotを選択し、Data公開後に位置・長さを返信する。
     * @param stopId 対象の停止ID。
     * @param offset Snapshot内のバイト位置。
     */
    void chunk(uint32_t stopId, uint32_t offset);
    /**
     * @brief 同じ停止から再開・ステップし、消費した停止IDを返信する。
     * @param action 宣言順のContinue/Over/In/Outに対応する0〜3。VMのDebugActionと共通。
     * @param stopId 対象の停止ID。
     */
    void execute(uint8_t action, uint32_t stopId);
    /**
     * @brief PCを共通受信器へ渡し、封印後に全件を検証・適用して返信する。
     * @param layout 生成した行PCまたはステップPCの接続表。
     * @param data 受信した固定コピー。
     * @param length 受信長。
     */
    void upload(const uroa::wire::UploadLayout &layout, const uint8_t *data, size_t length);
    /**
     * @brief 一覧を検証し、行ブレークポイントまたはステップ用停止点を全置換する。
     * @return 全検証成功時true。
     */
    bool applyBreakpoints();
    /**
     * @brief 現在の保持イメージから命令列を求める。
     * @param length 命令列長の出力。
     * @return 命令列。
     */
    uint8_t *code(uint32_t &length);
    /**
     * @brief 現在のイメージの命令先頭からbit7だけを除く。
     */
    void clearFlags();
    /**
     * @brief 段階転送を破棄する。確定済みフラグは維持する。
     */
    void cancelTransfer();
    /**
     * @brief 要求ACKを作る。
     * @param code 結果。
     * @param value 操作別値。
     * @param extra 操作別値。
     */
    void reply(Code code, uint32_t value = 0, uint32_t extra = 0);

    BytecodeReceiver &receiver_; ///< 稼働中借用する受信器。確定コード・プログラム世代を参照する。
    BytecodeVM &vm_; ///< loop()で停止点の設定・再開・Snapshot取得を行うVMの借用参照。
    ControlTransport &transport_; ///< 現接続の照合とデバッグ結果の配送を委譲する借用参照。
    QueueHandle_t requests_ = nullptr; ///< setup()が確保し、稼働中保持する。
    std::atomic<bool> overflow_{false}; ///< enqueue()が設定しprocess()が解除する。
    bool enabled_ = false; ///< process()が更新する、現接続でデバッグ要求を処理できる状態。
    ControlSession session_{}; ///< process()が採用した通信経路と接続世代。返信と失効判定に使う。
    uint32_t revision_ = 0; ///< 命令フラグと停止点を設定したプログラム世代。process()が照合する。
    uint16_t requestId_ = 0; ///< 現在の接続で最後に受理した要求ID。begin(header)が単調増加を検査する。
    uint8_t operation_ = 0; ///< 直前に受理したデバッグ操作番号。reply()がACKへ格納する。
    uint8_t event_[uroa::wire::DebugEventLayout::
            ByteLength]{}; ///< 最後に配送した20バイトの状態イベント。publishState()が重複を除く。
    uint32_t lastProgressMs_ = 0; ///< RunningのPC・命令数を最大1秒に1回公開する。
    WireUpload upload_; ///< loop()で操作するPC一覧の共通受信領域。
    bool pointsTransfer_ = false; ///< 行ブレークポイントとステップ停止点を区別する。
    uint32_t stopId_ = 0; ///< 接続をまたいでも再利用しない。周回時は取得を拒否する。
    bool snapshotAttempted_ = false; ///< 現在の一時停止についてSnapshot確保を一度試したか。再試行を抑止する。
    std::unique_ptr<uint8_t[]> snapshot_; ///< 一時停止時の不変Snapshotの所有領域。再開・Stop・接続変更で破棄する。
    uint32_t snapshotLength_ = 0; ///< snapshot_の有効バイト数。取得要求のoffset検査に使う。
    Code snapshotError_ = Code::Ok; ///< Snapshotの確保・直列化結果。invalidateSnapshot()でOkへ戻す。
};
