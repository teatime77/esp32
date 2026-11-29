/**
 * @file bytecode_debugger.cpp
 * @brief BLE／Wi-Fiデバッグの段階受信、opcode bit7の設定と停止時の値転送。
 * @details バイト単位の共通仕様はuroa/diagram/ts/ble-wifi/debug-protocol.tsを参照する。
 * lib/bleとlib/wifiはコピーだけ、main.cppはloop()の順序、bytecode_vm.cppは停止と値の直列化を担当する。
 * 行からPCへの変換はdiagramの生成器が担当する。
 * 要求・結果・Eventと転送の接続表はwire.protoから生成し、wire_upload.cppへ蓄積を委譲する。
 * PC・programRevision・停止IDは機能側で照合する。
 * Snapshotのチャンク上限は生成定義を使う。選択Dataを先に公開し、その位置・長さをResultへ返す。
 * Control/Result version=2、Event version=3。追加CRCと自動再送・直前要求コピーは持たない。
 */
#include <uroa_wire.generated.h>
#include "bytecode_debugger.h"
#include "bytecode_format.h"
#include <algorithm>
#include <cstring>
#include <new>

namespace {
    using namespace uroa::wire::DebugCode;
    using namespace uroa::wire::DebugOperation;

}

/**
 * @brief 稼働中の依存先を保持する。
 * @param receiver 受信器。
 * @param vm VM。
 * @param transport 通信共通窓口。
 */
BytecodeDebugger::BytecodeDebugger(BytecodeReceiver &receiver, BytecodeVM &vm, ControlTransport &transport)
    : receiver_(receiver), vm_(vm), transport_(transport) {
}

/**
 * @brief setup()で4件の固定コピー領域を確保する。
 */
void BytecodeDebugger::begin() {
    requests_ = xQueueCreate(4, sizeof(Request));
}

/**
 * @brief 通信タスクからコピーする。
 * @param data 入力。
 * @param length 長さ。
 * @param session 受信元と接続世代。
 */
void BytecodeDebugger::enqueue(const uint8_t *data, size_t length, ControlSession session) {
    if (!requests_ || !data || length < 8 || length > 20) {
        overflow_.store(true);
        return;
    }
    Request request;
    request.session = session;
    request.length = uint8_t(length);
    std::memcpy(request.bytes, data, length);
    if (xQueueSend(requests_, &request, 0) != pdTRUE) {
        overflow_.store(true);
    }
}

/**
 * @brief 段階受信だけを破棄する。
 */
void BytecodeDebugger::cancelTransfer() {
    upload_.cancel();
    pointsTransfer_ = false;
}

/**
 * @brief 検証済みの現イメージから命令列を取得する。
 * @param length 命令長。
 * @return 命令列。
 */
uint8_t *BytecodeDebugger::code(uint32_t &length) {
    BytecodeFormat::Image view;
    if (!BytecodeFormat::parseImage(receiver_.program.get(), receiver_.programLength, view)) {
        return nullptr;
    }
    length = view.codeLength;
    return receiver_.program.get() + (view.code - receiver_.program.get());
}

/**
 * @brief 同じイメージの命令先頭だけを元へ戻す。
 */
void BytecodeDebugger::clearFlags() {
    if (revision_ != receiver_.programRevision) {
        return;
    }
    uint32_t length = 0;
    uint8_t *bytes = code(length);
    for (uint32_t pc = 0; bytes && pc < length;) {
        const uint8_t opcode = bytes[pc] & BytecodeFormat::OpcodeMask;
        const uint32_t size = BytecodeFormat::instructionLength(opcode);
        if (size == 0 || size > length - pc) {
            return;
        }
        bytes[pc] = opcode;
        pc += size;
    }
}

/**
 * @brief Snapshotの寿命を終了させる。Stop後は古いデータを返さない。
 */
void BytecodeDebugger::invalidateSnapshot() {
    snapshot_.reset();
    snapshotLength_ = 0;
    snapshotAttempted_ = false;
    snapshotError_ = Ok;
}

/**
 * @brief 接続変更・期限・要求をloop()で処理する。
 * @param enabled 現接続で処理可能。
 * @param session 受信元と接続世代。
 * @details 切断・Wi-Fi切替では命令フラグとステップ用停止点を失効させる。
 */
void BytecodeDebugger::process(bool enabled, ControlSession session) {
    const bool changedSession = session.source != session_.source || session.generation != session_.generation;
    if (enabled != enabled_ || changedSession || revision_ != receiver_.programRevision) {
        clearFlags();
        vm_.clearDebugPoints();
        cancelTransfer();
        invalidateSnapshot();
        if (changedSession) {
            requestId_ = 0;
        }
        enabled_ = enabled;
        session_ = session;
        revision_ = receiver_.programRevision;
        std::memset(event_, 0, sizeof event_);
        if (changedSession) {
            operation_ = None;
            reply(Ok);
        }
    }
    if (overflow_.exchange(false)) {
        cancelTransfer();
        reply(Busy);
    }
    if (upload_.expired(uroa::wire::BreakpointsUpload)) {
        cancelTransfer();
        reply(Timeout);
    }
    Request request;
    for (size_t index = 0; requests_ && index < 4 && xQueueReceive(requests_, &request, 0) == pdTRUE; ++index) {
        if (enabled_ && request.session.source == session_.source &&
            request.session.generation == session_.generation) {
            handle(request);
        }
    }
}

/**
 * @brief 全PCの順序・命令境界を確認した後だけフラグを全置換する。
 * @return 成功時true。
 * @details
 * 対象コードはprogramRevisionで識別する。変更するのは検証済み命令先頭のbit7だけで、
 * プログラム世代は変えない。ステップ用の転送ではVMの独立した停止点表へ設定する。
 */
bool BytecodeDebugger::applyBreakpoints() {
    const uint32_t count = upload_.total / uroa::wire::PcLayout::ByteLength;
    // ESP32はlittle endian。new[]の領域はuint16_tにも整列し、生成codecのPC列をそのまま借用する。
    const auto *pcs = reinterpret_cast<const uint16_t *>(upload_.bytes.get());
    uint32_t length = 0;
    uint8_t *bytes = code(length);
    if (!bytes) {
        return false;
    }
    uint32_t selected = 0;
    for (uint32_t pc = 0; pc < length;) {
        const uint8_t opcode = bytes[pc] & BytecodeFormat::OpcodeMask;
        const uint32_t size = BytecodeFormat::instructionLength(opcode);
        if (size == 0 || size > length - pc || (selected < count && pcs[selected] < pc)) {
            return false;
        }
        if (selected < count && pcs[selected] == pc) {
            ++selected;
        }
        pc += size;
    }
    if (selected != count || !transport_.isCurrent(session_)) {
        return false;
    }
    if (pointsTransfer_) {
        return vm_.configureDebugPoints(pcs, count, bytes, length);
    }
    clearFlags();
    for (uint32_t index = 0; index < count; ++index) {
        bytes[pcs[index]] |= BytecodeFormat::BreakpointFlag;
    }
    return true;
}

/**
 * @brief 受信器が全件検証した行PCとステップPCを開始前に設定する。
 * @return 設定成功。
 */
bool BytecodeDebugger::installDeployment() {
    uint32_t length = 0;
    uint8_t *bytes = code(length);
    if (!bytes || !transport_.isCurrent(session_) ||
        !vm_.configureDebugPoints(receiver_.stepPoints, receiver_.stepCount, bytes, length)) {
        return false;
    }
    clearFlags();
    for (uint32_t index = 0; index < receiver_.breakpointCount; ++index) {
        bytes[receiver_.breakpoints[index]] |= BytecodeFormat::BreakpointFlag;
    }
    return true;
}

/**
 * @brief 要求ACKをReadへ公開する。
 * @details 版・予約領域は生成したmakeDebugResultで埋め、操作の結果値とVM状態だけを渡す。
 * @param code 結果。
 * @param value 操作別値。
 * @param extra 操作別値。
 */
void BytecodeDebugger::reply(Code code, uint32_t value, uint32_t extra) {
    const auto packet = uroa::wire::makeDebugResult(operation_, requestId_, static_cast<uint8_t>(code),
        static_cast<uint8_t>(vm_.state), receiver_.programRevision, value, extra);
    uint8_t result[uroa::wire::DebugResultLayout::ByteLength];
    uroa::wire::writeDebugResult(result, packet);
    transport_.publishDebugResult(result, sizeof result, session_);
}

/**
 * @brief 要求を順番に処理する。
 * @param request 現接続の固定コピー。
 * @details 再開・ステップ要求は停止IDと世代を検証し、VMへ委譲する。
 */
void BytecodeDebugger::handle(const Request &request) {
    const uint8_t *data = request.bytes;
    const auto header = uroa::wire::readDebugHeader(data);
    const uint16_t id = header.request;
    if (id == 0 || id <= requestId_) {
        return;
    }
    requestId_ = id;
    operation_ = header.op;
    if (header.version != uroa::wire::DebugHeaderLayout::versionDefault || operation_ < Begin || operation_ > Out) {
        reply(Format);
        return;
    }
    if (operation_ == Query) {
        if (request.length != uroa::wire::DebugHeaderLayout::ByteLength || header.revision != 0) {
            reply(Format);
        }
        else {
            reply(Ok, 0, receiver_.programLength);
        }
        return;
    }
    if (!receiver_.program || header.revision != receiver_.programRevision) {
        reply(Stale);
        return;
    }
    if (operation_ == Chunk) {
        if (request.length != uroa::wire::DebugChunkLayout::ByteLength) {
            reply(Format);
            return;
        }
        const auto chunk = uroa::wire::readDebugChunk(data);
        const uint32_t offset = chunk.offset;
        if (vm_.state != BytecodeVM::State::Paused || !snapshot_ || chunk.stopId != stopId_) {
            reply(Stale);
        }
        else if (offset >= snapshotLength_) {
            reply(Range);
        }
        else {
            const uint32_t size =
                std::min<uint32_t>(snapshotLength_ - offset, uroa::wire::SnapshotTransferLimits::ChunkBytes);
            transport_.publishDebugData(snapshot_.get() + offset, size, session_);
            reply(Ok, offset, size);
        }
        return;
    }
    if (operation_ == Clear) {
        if (request.length != uroa::wire::DebugHeaderLayout::ByteLength) {
            reply(Format);
            return;
        }
        cancelTransfer();
        reply(Ok);
        return;
    }
    if (operation_ >= Continue) {
        if (request.length != uroa::wire::DebugExecuteLayout::ByteLength) {
            reply(Format);
            return;
        }
        const uint32_t selectedStop = uroa::wire::readDebugExecute(data).stopId;
        if (upload_.receiving || vm_.state != BytecodeVM::State::Paused || !snapshot_ || selectedStop != stopId_) {
            reply(Stale);
            return;
        }
        const auto action = static_cast<BytecodeVM::DebugAction>(operation_ - Continue);
        if (!vm_.resumeDebug(action)) {
            reply(Invalid);
            return;
        }
        invalidateSnapshot();
        reply(Ok, selectedStop);
        // 同じ周回で再停止しても新しいstopIdを発行し、旧Snapshotと区別する。
        publishState();
        return;
    }
    if (vm_.state == BytecodeVM::State::Running) {
        reply(Busy);
        return;
    }
    const bool points = operation_ >= PointsBegin;
    const auto &layout = points ? uroa::wire::PointsUpload : uroa::wire::BreakpointsUpload;
    if (operation_ != layout.begin && pointsTransfer_ != points) {
        reply(Order);
        return;
    }
    const size_t maximum =
        (points ? uroa::wire::ProgramBundleLimits::Points : uroa::wire::ProgramBundleLimits::Breakpoints) *
        uroa::wire::PcLayout::ByteLength;
    const Code result = static_cast<Code>(upload_.accept(layout, operation_, data, request.length, maximum));
    if (result != Ok) {
        reply(result);
        return;
    }
    pointsTransfer_ = points;
    if (upload_.sealed) {
        const uint32_t accepted = upload_.total / uroa::wire::PcLayout::ByteLength;
        const bool applied = applyBreakpoints();
        cancelTransfer();
        reply(applied ? Ok : Invalid, applied ? accepted : 0);
    }
    else {
        reply(Ok, operation_ == layout.begin ? 0 : upload_.received / uroa::wire::PcLayout::ByteLength);
    }
}

/**
 * @brief 状態変化とRunningの進捗を通知する。Event v3の契約はWebのdebug-protocol.ts先頭を参照する。
 * @details
 * PausedはVMだけを止め、既存の出力・補間は維持する。既存Stop・切断・通信期限の停止は優先する。
 * 停止値は一度だけコピーして保持し、再開時はinvalidateSnapshot()で失効させる。
 */
void BytecodeDebugger::publishState() {
    if (!enabled_) {
        return;
    }
    const uint32_t now = millis();
    const auto previous = uroa::wire::readDebugEvent(event_);
    if (vm_.state == BytecodeVM::State::Running && previous.version == uroa::wire::DebugEventLayout::versionDefault &&
        previous.state == uint8_t(vm_.state) && previous.revision == receiver_.programRevision &&
        uint32_t(now - lastProgressMs_) < 1000) {
        return;
    }
    if (vm_.state != BytecodeVM::State::Paused) {
        invalidateSnapshot();
    }
    else if (!snapshotAttempted_) {
        snapshotAttempted_ = true;
        if (stopId_ == UINT32_MAX) {
            snapshotError_ = Range;
        }
        else {
            ++stopId_;
            snapshotLength_ = vm_.debugSnapshotLength();
            if (snapshotLength_ != 0) {
                snapshot_.reset(new (std::nothrow) uint8_t[snapshotLength_]);
            }
            if (snapshotLength_ == 0) {
                snapshotError_ = Invalid;
            }
            else if (!snapshot_) {
                snapshotLength_ = 0;
                snapshotError_ = Memory;
            }
            else if (!vm_.copyDebugSnapshot(snapshot_.get(), snapshotLength_)) {
                snapshot_.reset();
                snapshotLength_ = 0;
                snapshotError_ = Invalid;
            }
        }
    }
    const bool paused = vm_.state == BytecodeVM::State::Paused;
    const uroa::wire::DebugEvent packet{uroa::wire::DebugEventLayout::versionDefault, static_cast<uint8_t>(vm_.state),
        static_cast<uint8_t>(snapshotError_),
        static_cast<uint8_t>(vm_.state == BytecodeVM::State::Error ? uint8_t(vm_.error) : 0),
        paused                                      ? stopId_
            : vm_.state == BytecodeVM::State::Error ? vm_.errorPc
                                                    : 0,
        receiver_.programRevision, paused ? snapshotLength_ : vm_.instructions, paused ? 0 : vm_.pc};
    uint8_t event[uroa::wire::DebugEventLayout::ByteLength];
    uroa::wire::writeDebugEvent(event, packet);
    if (std::memcmp(event_, event, sizeof event_) != 0) {
        std::memcpy(event_, event, sizeof event_);
        lastProgressMs_ = now;
        transport_.publishDebugEvent(event_, sizeof event_, session_);
    }
}
