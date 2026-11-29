/**
 * @file wire_upload.cpp
 * @brief .protoの接続表に従うコード・PC一覧・RPC登録の共通段階受信。追加コピー・CRC・再送は持たない。
 */
#include "wire_upload.h"
#include <Arduino.h>
#include <cstring>
#include <new>

namespace {
    /**
     * @brief .protoで指定した16/32ビット位置を非整列little endianで読む。
     * @param p widthバイト以上の領域。
     * @param width 生成した整数幅。2または4。
     * @return 位置または個数。
     */
    uint32_t readPosition(const uint8_t *p, uint8_t width) {
        uint32_t value = uint32_t(p[0]) | (uint32_t(p[1]) << 8);
        if (width == 4) {
            value |= (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
        }
        return value;
    }
}

/**
 * @copydoc WireUpload::accept
 */
uroa::wire::TransferCode::Value WireUpload::accept(const uroa::wire::UploadLayout &layout, uint8_t op,
    const uint8_t *data, size_t length, size_t maximum, uint8_t *storage) {
    using namespace uroa::wire::TransferCode;
    if (op == layout.begin) {
        if (length != layout.beginLength) {
            return Format;
        }
        const uint64_t size = uint64_t(readPosition(data + layout.sizeOffset, layout.sizeBytes)) * layout.unitBytes;
        if (size > maximum) {
            return Range;
        }
        std::unique_ptr<uint8_t[]> pending(size && !storage ? new (std::nothrow) uint8_t[size] : nullptr);
        if (size && !storage && !pending) {
            return Memory;
        }
        bytes = std::move(pending);
        storage_ = storage ? storage : bytes.get();
        total = size;
        received = 0;
        receiving = true;
        sealed = false;
    }
    else if (!receiving) {
        return Order;
    }
    else if (op == layout.data) {
        if (length <= layout.dataLength || (length - layout.dataLength) % layout.unitBytes) {
            return Format;
        }
        const size_t size = length - layout.dataLength;
        if (uint64_t(readPosition(data + layout.offsetOffset, layout.offsetBytes)) * layout.unitBytes != received ||
            size > total - received) {
            return Order;
        }
        std::memcpy(storage_ + received, data + layout.dataLength, size);
        received += size;
    }
    else if (op == layout.commit && length == layout.headerLength && received == total &&
        (layout.sizeOffset >= layout.headerLength ||
            readPosition(data + layout.sizeOffset, layout.sizeBytes) == total / layout.unitBytes)) {
        receiving = false;
        sealed = true;
    }
    else {
        return Order;
    }
    lastReceive = millis();
    return Ok;
}

/**
 * @copydoc WireUpload::expired
 */
bool WireUpload::expired(const uroa::wire::UploadLayout &layout) const {
    return receiving && uint32_t(millis() - lastReceive) > layout.receiveTimeoutMs;
}

/**
 * @copydoc WireUpload::cancel
 */
void WireUpload::cancel() {
    bytes.reset();
    storage_ = nullptr;
    receiving = false;
    sealed = false;
}
